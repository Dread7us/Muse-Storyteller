/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#define MUSE_NOTIFY_COUNT 8
#define MUSE_NOTIFY_TEXT 2048
#define MUSE_NOTIFY_FULL 8192
#define MUSE_NOTIFY_SEEN 32
typedef struct {
  char id[97], key[33], text[MUSE_NOTIFY_TEXT + 1];
  uint64_t hash;
  uint32_t received, serial, full_bytes;
  bool unread, announced, synced, shortened;
} muse_notification_item_t;
typedef struct {
  char id[97];
  uint64_t hash;
} muse_notification_seen_t;
typedef struct {
  uint32_t schema, sequence, overwritten;
  muse_notification_item_t items[MUSE_NOTIFY_COUNT];
  muse_notification_seen_t seen[MUSE_NOTIFY_SEEN];
  unsigned next_seen;
} muse_notifications_model_t;
static inline uint64_t muse_notify_hash(const char *text) {
  uint64_t h = UINT64_C(14695981039346656037);
  for (const unsigned char *p = (const unsigned char *)text; *p; p++)
    h = (h ^ *p) * UINT64_C(1099511628211);
  return h;
}
static inline size_t muse_notify_copy(char *out, size_t cap, const char *text) {
  size_t n = strlen(text);
  if (n >= cap) {
    n = cap - 1;
    while (n && ((unsigned char)text[n] & 0xc0) == 0x80)
      --n;
  }
  memcpy(out, text, n);
  out[n] = 0;
  return n;
}
static inline bool muse_notify_seen(const muse_notifications_model_t *m,
                                    const char *id, uint64_t hash) {
  for (unsigned i = 0; i < MUSE_NOTIFY_SEEN; i++)
    if (m->seen[i].hash == hash && !strcmp(m->seen[i].id, id))
      return true;
  return false;
}
static inline bool muse_notify_remember(muse_notifications_model_t *m,
                                        const char *id, uint64_t hash) {
  if (!id || !*id || strlen(id) >= 97 || muse_notify_seen(m, id, hash))
    return false;
  unsigned i = m->next_seen++ % MUSE_NOTIFY_SEEN;
  strcpy(m->seen[i].id, id);
  m->seen[i].hash = hash;
  return true;
}
static inline unsigned muse_notify_unread(const muse_notifications_model_t *m) {
  unsigned n = 0;
  for (unsigned i = 0; i < MUSE_NOTIFY_COUNT; i++)
    n += m->items[i].id[0] && m->items[i].unread;
  return n;
}
/* -1 invalid, -2 duplicate; otherwise the updated slot. Read slots are evicted
 * first. A bounded unread overflow is counted explicitly, never hidden. */
static inline int muse_notify_offer(muse_notifications_model_t *m,
                                    const char *id, const char *text,
                                    uint32_t when, bool quiet) {
  if (!id || !*id || strlen(id) >= 97 || !text || !*text ||
      strlen(text) > MUSE_NOTIFY_FULL)
    return -1;
  bool printable = false;
  for (const unsigned char *p = (const unsigned char *)text; *p; p++)
    if (*p > 32) {
      printable = true;
      break;
    }
  if (!printable)
    return -1;
  uint64_t hash = muse_notify_hash(text);
  if (muse_notify_seen(m, id, hash))
    return -2;
  unsigned at = MUSE_NOTIFY_COUNT;
  for (unsigned i = 0; i < MUSE_NOTIFY_COUNT; i++)
    if (!strcmp(m->items[i].id, id)) {
      at = i;
      break;
    }
  if (at == MUSE_NOTIFY_COUNT)
    for (unsigned i = 0; i < MUSE_NOTIFY_COUNT; i++)
      if (!m->items[i].id[0]) {
        at = i;
        break;
      }
  if (at == MUSE_NOTIFY_COUNT) {
    for (unsigned i = 0; i < MUSE_NOTIFY_COUNT; i++)
      if (!m->items[i].unread &&
          (at == MUSE_NOTIFY_COUNT || m->items[i].serial < m->items[at].serial))
        at = i;
    if (at == MUSE_NOTIFY_COUNT) {
      at = 0;
      for (unsigned i = 1; i < MUSE_NOTIFY_COUNT; i++)
        if (m->items[i].serial < m->items[at].serial)
          at = i;
      m->overwritten++;
    }
  }
  muse_notification_item_t *n = &m->items[at];
  memset(n, 0, sizeof(*n));
  strcpy(n->id, id);
  n->hash = hash;
  n->received = when;
  n->serial = ++m->sequence;
  n->unread = true;
  n->announced = quiet;
  n->full_bytes = (uint32_t)strlen(text);
  n->shortened =
      muse_notify_copy(n->text, sizeof(n->text), text) != n->full_bytes;
  muse_notify_remember(m, id, hash);
  return (int)at;
}
