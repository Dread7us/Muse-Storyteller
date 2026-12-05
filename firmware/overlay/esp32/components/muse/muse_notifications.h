/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include "cJSON.h"
#include "muse_notifications_model.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
  uint32_t version, received, duplicates, rejected, write_errors, overwritten;
  unsigned count, unread;
  bool enabled, speak, catchup, online, durable, speaking, storage_pending;
  char status[112];
  muse_notification_item_t items[MUSE_NOTIFY_COUNT];
} muse_notifications_view_t;
void muse_notifications_init(void);
void muse_notifications_audio_tick(void);
void muse_notifications_poll(void); /* existing internal-stack heartbeat only */
bool muse_notifications_background(void);
void muse_notifications_connection(bool online, int http);
void muse_notifications_receive(const cJSON *line, bool foreground);
void muse_notifications_own_reply(const char *id, const char *text);
bool muse_notifications_push(const char *id, const char *text, bool quiet);
unsigned muse_notifications_unread(void);
void muse_notifications_copy(muse_notifications_view_t *out);
void muse_notifications_config(int setting,
                               bool on); /* 0 enabled, 1 speech, 2 catchup */
void muse_notifications_read(unsigned slot);
void muse_notifications_delete(unsigned slot);
void muse_notifications_clear_read(void);
bool muse_notifications_speak(unsigned slot);
bool muse_notifications_speaking(void);
void muse_notifications_stop(void);
void muse_notifications_stored(const char *key, bool ok);
void muse_notifications_full(const char *key, const char *text);
bool muse_notifications_detail(unsigned slot, char *out, size_t cap,
                               bool *complete);
bool muse_notifications_loading(unsigned slot);
size_t muse_notifications_json(char *out, size_t cap); /* counters only */
#ifdef __cplusplus
}
#endif
