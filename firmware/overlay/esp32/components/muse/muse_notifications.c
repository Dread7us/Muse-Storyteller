/* SPDX-License-Identifier: Apache-2.0 */
#include "muse_notifications.h"
#include "esp_attr.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "muse_chat.h"
#include "muse_conversation.h"
#include "muse_live.h"
#include "muse_mem.h"
#include "muse_memory.h"
#include "muse_module_llm.h"
#include "muse_settings.h"
#include "muse_state.h"
#include "muse_ui.h"
#include "muse_wifi.h"
#include "nvs.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

/* No flash write, network request or synchronous UART transaction in a
 * callback. app_run owns persistence. The voice task only polls speech
 * completion/queue. */
EXT_RAM_BSS_ATTR static muse_notifications_model_t model;
static SemaphoreHandle_t lock;
static nvs_handle_t store;
static bool durable, enabled = true, spoken = true, catchup, online;
static unsigned dirty, config_dirty, ledger_dirty;
static uint32_t version, received, duplicates, rejected, errors;
static int last_http;
static int64_t quiet_until, retry_at;
static int64_t speech_retry_at;
static unsigned speech_attempts[MUSE_NOTIFY_COUNT];
static char *full[MUSE_NOTIFY_COUNT];
static bool storing[MUSE_NOTIFY_COUNT], loading[MUSE_NOTIFY_COUNT];
static int64_t load_retry_at[MUSE_NOTIFY_COUNT];
static uint32_t speech_gen = 0x80000000u, playing;
static int speech_slot = -1, requested = -1;
static char speech_key[33];
typedef struct {
  uint32_t schema;
  muse_notification_item_t item;
  uint64_t checksum;
} saved_item_t;
typedef struct {
  uint32_t schema, sequence, overwritten, next;
  muse_notification_seen_t seen[MUSE_NOTIFY_SEEN];
  uint64_t checksum;
} saved_seen_t;
static uint64_t checksum(const void *data, size_t size) {
  uint64_t h = UINT64_C(14695981039346656037);
  const unsigned char *p = data;
  while (size--)
    h = (h ^ *p++) * UINT64_C(1099511628211);
  return h;
}
#define TAKE() xSemaphoreTake(lock, portMAX_DELAY)
#define GIVE() xSemaphoreGive(lock)
static void changed(unsigned slot) {
  dirty |= 1u << slot;
  version++;
}
static bool key_ok(const char *key) {
  if (!key || strlen(key) != 32)
    return false;
  for (unsigned i = 0; i < 32; i++)
    if (!((key[i] >= '0' && key[i] <= '9') || (key[i] >= 'a' && key[i] <= 'f')))
      return false;
  return true;
}
void muse_notifications_init(void) {
  if (lock)
    return;
  static StaticSemaphore_t storage;
  lock = xSemaphoreCreateMutexStatic(&storage);
  model.schema = 1;
  durable = nvs_open("muse_notify", NVS_READWRITE, &store) == ESP_OK;
  if (!durable)
    return;
  uint8_t flags;
  if (nvs_get_u8(store, "options", &flags) == ESP_OK) {
    enabled = flags & 1;
    spoken = flags & 2;
    catchup = flags & 4;
  }
  saved_item_t *s = heap_caps_calloc(1, sizeof(*s), MUSE_BIG_CAPS);
  if (s) {
    for (unsigned i = 0; i < MUSE_NOTIFY_COUNT; i++) {
      char name[8];
      snprintf(name, sizeof(name), "slot%u", i);
      size_t size = sizeof(*s);
      if (nvs_get_blob(store, name, s, &size) == ESP_OK && size == sizeof(*s) &&
          s->schema == 1 &&
          s->checksum == checksum(s, offsetof(saved_item_t, checksum)) &&
          memchr(s->item.id, 0, sizeof(s->item.id)) &&
          memchr(s->item.text, 0, sizeof(s->item.text)) &&
          (!s->item.id[0] || key_ok(s->item.key))) {
        model.items[i] = s->item;
        model.items[i].announced = true;
      }
    }
    free(s);
  }
  saved_seen_t *seen = heap_caps_calloc(1, sizeof(*seen), MUSE_BIG_CAPS);
  if (seen) {
    size_t size = sizeof(*seen);
    if (nvs_get_blob(store, "seen", seen, &size) == ESP_OK &&
        size == sizeof(*seen) && seen->schema == 1 &&
        seen->checksum == checksum(seen, offsetof(saved_seen_t, checksum))) {
      bool valid = true;
      for (unsigned i = 0; i < MUSE_NOTIFY_SEEN; i++)
        if (!memchr(seen->seen[i].id, 0, 97))
          valid = false;
      if (valid) {
        memcpy(model.seen, seen->seen, sizeof(model.seen));
        model.next_seen = seen->next;
        model.sequence = seen->sequence;
        model.overwritten = seen->overwritten;
      }
    }
    free(seen);
  }
  for (unsigned i = 0; i < MUSE_NOTIFY_COUNT; i++)
    if (model.items[i].id[0]) {
      if (model.sequence < model.items[i].serial)
        model.sequence = model.items[i].serial;
      muse_notify_remember(&model, model.items[i].id, model.items[i].hash);
    }
  version++;
}
bool muse_notifications_background(void) {
  if (!lock)
    return false;
  TAKE();
  bool on = enabled;
  GIVE();
  return on && !muse_settings_offline_mode() && muse_settings_wifi_on();
}
void muse_notifications_connection(bool connected, int http) {
  if (!lock)
    return;
  TAKE();
  online = connected;
  if (http)
    last_http = http;
  if (connected)
    quiet_until = esp_timer_get_time() + 2000000;
  version++;
  GIVE();
}
bool muse_notifications_push(const char *id, const char *text, bool quiet) {
  if (!lock)
    return false;
  TAKE();
  if (!enabled) {
    GIVE();
    return false;
  }
  bool silent = quiet || (!catchup && esp_timer_get_time() < quiet_until);
  int i = muse_notify_offer(&model, id, text, (uint32_t)time(NULL), silent);
  if (i >= 0) {
    free(full[i]);
    full[i] = heap_caps_malloc(strlen(text) + 1, MUSE_BIG_CAPS);
    if (full[i])
      strcpy(full[i], text);
    snprintf(model.items[i].key, 33, "%016llx%016llx",
             (unsigned long long)muse_notify_hash(id),
             (unsigned long long)model.items[i].hash);
    storing[i] = loading[i] = false;
    speech_attempts[i] = 0;
    changed(i);
    ledger_dirty++;
    received++;
  } else if (i == -2)
    duplicates++;
  else
    rejected++;
  GIVE();
  return i >= 0 || i == -2;
}
void muse_notifications_own_reply(const char *id, const char *text) {
  if (!lock || !text || !*text)
    return;
  TAKE();
  if (muse_notify_remember(&model, id, muse_notify_hash(text)))
    ledger_dirty++;
  GIVE();
}
/* Complete assistant messages only. Unknown schemas are ignored, not guessed.
 * Partial deltas are assembled in the connection task, never announced early.
 */
static const char *string(const cJSON *j, const char *key) {
  return cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(j, key));
}
typedef struct {
  char id[97];
  char text[MUSE_NOTIFY_FULL + 1];
  bool bad;
} pending_t;
EXT_RAM_BSS_ATTR static pending_t pending[3];
static const char *final_text(const cJSON *p, const char *id, char *out,
                              size_t cap) {
  const char *s = string(p, "display_text");
  if (s)
    return s;
  const cJSON *tr = cJSON_GetObjectItemCaseSensitive(p, "transcript");
  s = cJSON_GetStringValue(tr);
  if (s)
    return s;
  const cJSON *messages = cJSON_GetObjectItemCaseSensitive(tr, "messages"),
              *chosen = p, *m;
  cJSON_ArrayForEach(m, messages) {
    const char *role = string(m, "role"), *mid = string(m, "id");
    if (role && mid && !strcmp(role, "assistant") && !strcmp(mid, id))
      chosen = m;
  }
  const cJSON *content = cJSON_GetObjectItemCaseSensitive(chosen, "content");
  s = cJSON_GetStringValue(content);
  if (s)
    return s;
  size_t used = 0;
  out[0] = 0;
  cJSON_ArrayForEach(m, content) {
    const char *type = string(m, "type"), *part = string(m, "text");
    if (!type || strcmp(type, "text") || !part)
      continue;
    size_t n = strlen(part), sep = used ? 1 : 0;
    if (n + sep >= cap - used)
      return NULL;
    if (sep)
      out[used++] = '\n';
    memcpy(out + used, part, n + 1);
    used += n;
  }
  return used ? out : NULL;
}
void muse_notifications_receive(const cJSON *line, bool foreground) {
  if (foreground || !muse_notifications_background())
    return;
  const char *event = string(line, "event");
  const cJSON *p = cJSON_GetObjectItemCaseSensitive(line, "payload");
  if (!event || !cJSON_IsObject(p))
    return;
  bool start = !strcmp(event, "delta.message_start"),
       append = !strcmp(event, "delta.text_append"),
       done = !strcmp(event, "delta.message_done"),
       complete = !strcmp(event, "message.assistant");
  if (!start && !append && !done && !complete)
    return;
  const char *id = string(p, "message_id");
  if (!id)
    id = string(line, "message_id");
  if (!id)
    id = string(p, "id");
  if (!id || !*id || strlen(id) >= 97)
    return;
  pending_t *part = NULL;
  for (unsigned i = 0; i < 3; i++)
    if (!strcmp(pending[i].id, id)) {
      part = &pending[i];
      break;
    }
  if (start || (!part && append)) {
    if (!part)
      for (unsigned i = 0; i < 3; i++)
        if (!pending[i].id[0]) {
          part = &pending[i];
          break;
        }
    if (!part) {
      part = &pending[0];
      TAKE();
      rejected++;
      GIVE();
    }
    memset(part, 0, sizeof(*part));
    strcpy(part->id, id);
  }
  if (append && part && !part->bad) {
    const char *s = string(p, "text");
    if (s) {
      size_t n = strlen(part->text), add = strlen(s);
      if (n + add <= MUSE_NOTIFY_FULL)
        memcpy(part->text + n, s, add + 1);
      else
        part->bad = true;
    }
  }
  if (done || complete) {
    if (cJSON_IsFalse(
            cJSON_GetObjectItemCaseSensitive(p, "display_text_ready")))
      return;
    char *buffer = heap_caps_malloc(MUSE_NOTIFY_FULL + 1, MUSE_BIG_CAPS);
    if (!buffer)
      return;
    const char *s = final_text(p, id, buffer, MUSE_NOTIFY_FULL + 1);
    if (!s && part && !part->bad)
      s = part->text;
    if (s && *s)
      muse_notifications_push(id, s, false);
    if (part)
      memset(part, 0, sizeof(*part));
    free(buffer);
  }
}
unsigned muse_notifications_unread(void) {
  if (!lock)
    return 0;
  TAKE();
  unsigned n = muse_notify_unread(&model);
  GIVE();
  return n;
}
void muse_notifications_copy(muse_notifications_view_t *v) {
  if (!v)
    return;
  memset(v, 0, sizeof(*v));
  if (!lock)
    return;
  TAKE();
  v->version = version;
  v->received = received;
  v->duplicates = duplicates;
  v->rejected = rejected;
  v->write_errors = errors;
  v->overwritten = model.overwritten;
  v->enabled = enabled;
  v->speak = spoken;
  v->catchup = catchup;
  v->online = online;
  v->durable = durable;
  v->speaking = playing != 0;
  v->unread = muse_notify_unread(&model);
  memcpy(v->items, model.items, sizeof(v->items));
  for (unsigned i = 0; i < MUSE_NOTIFY_COUNT; i++)
    if (model.items[i].id[0]) {
      v->count++;
      if (!model.items[i].synced)
        v->storage_pending = true;
    }
  snprintf(v->status, sizeof(v->status), "%s",
           !enabled                       ? "Updates switched off"
           : muse_settings_offline_mode() ? "Paused in offline mode"
           : !muse_settings_wifi_on()     ? "Wi-Fi is off"
           : online                       ? "Listening for Muse updates"
           : last_http == 401 || last_http == 403
               ? "Open Muse settings to sign in"
               : "Reconnecting to Muse...");
  GIVE();
}
void muse_notifications_config(int setting, bool on) {
  if (!lock || setting < 0 || setting > 2)
    return;
  TAKE();
  if (setting == 0)
    enabled = on;
  else if (setting == 1)
    spoken = on;
  else
    catchup = on;
  config_dirty++;
  version++;
  GIVE();
}
void muse_notifications_read(unsigned i) {
  if (!lock || i >= MUSE_NOTIFY_COUNT)
    return;
  char key[33];
  TAKE();
  model.items[i].unread = false;
  model.items[i].announced = true;
  strcpy(key, model.items[i].key);
  changed(i);
  GIVE();
  if (key[0])
    muse_memory_notification_action("nread", key, NULL);
}
void muse_notifications_delete(unsigned i) {
  if (!lock || i >= MUSE_NOTIFY_COUNT)
    return;
  char key[33];
  TAKE();
  strcpy(key, model.items[i].key);
  memset(&model.items[i], 0, sizeof(model.items[i]));
  free(full[i]);
  full[i] = NULL;
  storing[i] = loading[i] = false;
  changed(i);
  GIVE();
  if (key[0])
    muse_memory_notification_action("ndel", key, NULL);
}
void muse_notifications_clear_read(void) {
  for (unsigned i = 0; i < MUSE_NOTIFY_COUNT; i++) {
    TAKE();
    bool erase = model.items[i].id[0] && !model.items[i].unread;
    GIVE();
    if (erase)
      muse_notifications_delete(i);
  }
}
bool muse_notifications_detail(unsigned i, char *out, size_t cap,
                               bool *complete) {
  if (!lock || i >= MUSE_NOTIFY_COUNT || !out || !cap)
    return false;
  char key[33] = {0};
  TAKE();
  bool found = model.items[i].id[0] != 0;
  if (complete)
    *complete = found && (!model.items[i].shortened || full[i]);
  muse_notify_copy(out, cap, full[i] ? full[i] : model.items[i].text);
  if (found && !full[i] && model.items[i].shortened && model.items[i].synced &&
      !loading[i] && esp_timer_get_time() >= load_retry_at[i]) {
    strcpy(key, model.items[i].key);
    loading[i] = true;
  }
  GIVE();
  if (key[0] && !muse_memory_notification_action("nget", key, NULL)) {
    TAKE();
    loading[i] = false;
    load_retry_at[i] = esp_timer_get_time() + 30000000;
    GIVE();
  }
  return found;
}
bool muse_notifications_loading(unsigned i) {
  if (!lock || i >= MUSE_NOTIFY_COUNT)
    return false;
  TAKE();
  bool yes = loading[i];
  GIVE();
  return yes;
}
void muse_notifications_stored(const char *key, bool ok) {
  if (!lock)
    return;
  TAKE();
  for (unsigned i = 0; i < MUSE_NOTIFY_COUNT; i++)
    if (!strcmp(model.items[i].key, key)) {
      storing[i] = false;
      if (ok) {
        model.items[i].synced = true;
        changed(i);
      } else
        retry_at = esp_timer_get_time() + 30000000;
    }
  GIVE();
}
void muse_notifications_full(const char *key, const char *text) {
  if (!lock)
    return;
  TAKE();
  for (unsigned i = 0; i < MUSE_NOTIFY_COUNT; i++)
    if (!strcmp(model.items[i].key, key)) {
      loading[i] = false;
      load_retry_at[i] = esp_timer_get_time() + 30000000;
      version++;
      if (text && strlen(text) == model.items[i].full_bytes &&
          muse_notify_hash(text) == model.items[i].hash) {
        char *copy = heap_caps_malloc(strlen(text) + 1, MUSE_BIG_CAPS);
        if (copy) {
          strcpy(copy, text);
          free(full[i]);
          full[i] = copy;
          load_retry_at[i] = 0;
          version++;
        }
      }
    }
  GIVE();
}
bool muse_notifications_speaking(void) {
  if (!lock)
    return false;
  TAKE();
  bool yes = playing != 0;
  GIVE();
  return yes;
}
void muse_notifications_stop(void) {
  if (!lock)
    return;
  TAKE();
  uint32_t gen = playing;
  requested = -1;
  GIVE();
  if (gen)
    muse_module_llm_cancel(gen);
}
bool muse_notifications_speak(unsigned i) {
  if (!lock || i >= MUSE_NOTIFY_COUNT)
    return false;
  TAKE();
  bool ok = model.items[i].id[0] && !playing &&
            (!model.items[i].shortened || full[i]);
  if (ok) {
    requested = (int)i;
    speech_attempts[i] = 0;
    speech_retry_at = 0;
  }
  GIVE();
  return ok;
}
/* Frequent, cheap voice-task poll; storage below stays on the internal app
 * stack. */
void muse_notifications_audio_tick(void) {
  if (!lock)
    return;
  TAKE();
  uint32_t gen = playing;
  GIVE();
  if (gen) {
    muse_module_llm_playback_t p = muse_module_llm_playback(gen);
    if (p == MUSE_MODULE_LLM_PLAYBACK_DONE ||
        p == MUSE_MODULE_LLM_PLAYBACK_CANCELLED ||
        p == MUSE_MODULE_LLM_PLAYBACK_FAILED ||
        p == MUSE_MODULE_LLM_PLAYBACK_NONE) {
      TAKE();
      if (speech_slot >= 0 &&
          !strcmp(model.items[speech_slot].key, speech_key)) {
        model.items[speech_slot].announced = true;
        if (p == MUSE_MODULE_LLM_PLAYBACK_DONE)
          model.items[speech_slot].unread = false;
        changed((unsigned)speech_slot);
      }
      playing = 0;
      speech_slot = -1;
      GIVE();
    }
    return;
  }
  if (muse_live_active() || muse_memory_recorder_active() ||
      muse_memory_local_busy() || muse_chat_playback_active() ||
      muse_chat_wait_state() != MUSE_CHAT_WAIT_NONE ||
      muse_settings_offline_mode() || !muse_settings_speaker_on() ||
      !muse_settings_volume())
    return;
  muse_module_llm_status_t voice;
  muse_module_llm_status(&voice);
  if (voice.state != MUSE_MODULE_LLM_READY)
    return;
  TAKE();
  int i = requested;
  requested = -1;
  if (i < 0 && enabled && spoken && esp_timer_get_time() >= speech_retry_at &&
      (muse_ui_face_active() || muse_state_asleep()))
    for (unsigned n = 0; n < MUSE_NOTIFY_COUNT; n++)
      if (model.items[n].id[0] && model.items[n].unread &&
          !model.items[n].announced &&
          (i < 0 || model.items[n].serial < model.items[i].serial))
        i = (int)n;
  if (i < 0) {
    GIVE();
    return;
  }
  if (model.items[i].shortened && !full[i]) {
    GIVE();
    return;
  }
  char *text = heap_caps_malloc(MUSE_NOTIFY_FULL + 1, MUSE_BIG_CAPS);
  if (!text) {
    GIVE();
    return;
  }
  muse_notify_copy(text, MUSE_NOTIFY_FULL + 1,
                   full[i] ? full[i] : model.items[i].text);
  gen = ++speech_gen;
  playing = gen;
  speech_slot = i;
  strcpy(speech_key, model.items[i].key);
  GIVE();
  if (muse_module_llm_speak(gen, text, (unsigned)muse_settings_volume()) ==
      ESP_OK) {
    uint32_t cid = muse_conversation_add_transient(false, text);
    muse_conversation_bind_speech(cid);
    muse_state_set_mode(MUSE_MODE_THINKING);
    muse_state_set_caption("MUSE UPDATE");
  } else {
    TAKE();
    playing = 0;
    speech_slot = -1;
    speech_retry_at = esp_timer_get_time() + 10000000;
    if (++speech_attempts[i] >= 3) {
      model.items[i].announced = true;
      changed((unsigned)i);
    }
    GIVE();
  }
  free(text);
}
void muse_notifications_poll(void) {
  if (!lock)
    return;
  muse_module_llm_status_t voice;
  muse_module_llm_status(&voice);
  if (muse_live_active() || muse_memory_recorder_active() ||
      muse_chat_playback_active() || voice.state != MUSE_MODULE_LLM_READY)
    return;
  /* One full body at a time; normal memory queue preserves voice priority. */
  for (unsigned i = 0; i < MUSE_NOTIFY_COUNT; i++) {
    TAKE();
    bool needs = model.items[i].id[0] && !model.items[i].synced &&
                 !storing[i] && esp_timer_get_time() >= retry_at;
    char key[33];
    char *text = NULL;
    if (needs) {
      strcpy(key, model.items[i].key);
      const char *body = full[i]                     ? full[i]
                         : !model.items[i].shortened ? model.items[i].text
                                                     : NULL;
      if (body) {
        text = strdup(body);
        if (text)
          storing[i] = true;
      }
    }
    GIVE();
    if (text) {
      bool ok = muse_memory_notification_action("nput", key, text);
      free(text);
      if (!ok)
        muse_notifications_stored(key, false);
      break;
    }
  }
  if (!durable)
    return;
  saved_item_t *s = heap_caps_calloc(1, sizeof(*s), MUSE_BIG_CAPS);
  if (!s)
    return;
  for (unsigned i = 0; i < MUSE_NOTIFY_COUNT; i++) {
    TAKE();
    bool needs = dirty & (1u << i);
    if (needs) {
      memset(s, 0, sizeof(*s));
      s->schema = 1;
      s->item = model.items[i];
    }
    GIVE();
    if (!needs)
      continue;
    s->checksum = checksum(s, offsetof(saved_item_t, checksum));
    char name[8];
    snprintf(name, sizeof(name), "slot%u", i);
    esp_err_t err;
    if (!s->item.id[0]) {
      err = nvs_erase_key(store, name);
      if (err == ESP_ERR_NVS_NOT_FOUND)
        err = ESP_OK;
    } else {
      /* Keep spare capacity for pairing/sign-in writes in other namespaces.
       * Replacing an existing slot needs no permanent growth. Never erase a
       * partition or another namespace to make room for an update. */
      nvs_stats_t stats;
      size_t old = 0;
      bool fresh =
          nvs_get_blob(store, name, NULL, &old) == ESP_ERR_NVS_NOT_FOUND;
      if (fresh && nvs_get_stats(NULL, &stats) == ESP_OK &&
          stats.free_entries < 256)
        err = ESP_ERR_NVS_NOT_ENOUGH_SPACE;
      else
        err = nvs_set_blob(store, name, s, sizeof(*s));
    }
    if (err == ESP_OK)
      err = nvs_commit(store);
    TAKE();
    if (err == ESP_OK) {
      if (!memcmp(&s->item, &model.items[i], sizeof(s->item)))
        dirty &= ~(1u << i);
    } else
      errors++;
    GIVE();
    if (err != ESP_OK)
      break;
  }
  free(s);
  TAKE();
  unsigned cfg = config_dirty;
  uint8_t flags = (enabled ? 1 : 0) | (spoken ? 2 : 0) | (catchup ? 4 : 0);
  GIVE();
  if (cfg) {
    esp_err_t err = nvs_set_u8(store, "options", flags);
    if (err == ESP_OK)
      err = nvs_commit(store);
    TAKE();
    if (err == ESP_OK && cfg == config_dirty)
      config_dirty = 0;
    else if (err != ESP_OK)
      errors++;
    GIVE();
  }
  saved_seen_t *seen = heap_caps_calloc(1, sizeof(*seen), MUSE_BIG_CAPS);
  if (!seen)
    return;
  TAKE();
  unsigned ledger = ledger_dirty;
  seen->schema = 1;
  seen->sequence = model.sequence;
  seen->overwritten = model.overwritten;
  seen->next = model.next_seen;
  memcpy(seen->seen, model.seen, sizeof(seen->seen));
  GIVE();
  if (ledger) {
    seen->checksum = checksum(seen, offsetof(saved_seen_t, checksum));
    esp_err_t err = nvs_set_blob(store, "seen", seen, sizeof(*seen));
    if (err == ESP_OK)
      err = nvs_commit(store);
    TAKE();
    if (err == ESP_OK && ledger == ledger_dirty)
      ledger_dirty = 0;
    else if (err != ESP_OK)
      errors++;
    GIVE();
  }
  free(seen);
}
size_t muse_notifications_json(char *out, size_t cap) {
  if (!out || cap < 256 || !lock)
    return 0;
  TAKE();
  unsigned count = 0, pending_count = 0;
  for (unsigned i = 0; i < MUSE_NOTIFY_COUNT; i++)
    if (model.items[i].id[0]) {
      count++;
      pending_count += !model.items[i].synced;
    }
  int n = snprintf(out, cap,
                   "{\"enabled\":%s,\"online\":%s,\"durable\":%s,\"count\":%u,"
                   "\"unread\":%u,\"received\":%lu,\"duplicates\":%lu,"
                   "\"rejected\":%lu,\"write_errors\":%lu,\"overwritten\":%lu,"
                   "\"pending\":%u,\"dirty\":%u,\"speaking\":%s,\"http\":%d}",
                   enabled ? "true" : "false", online ? "true" : "false",
                   durable ? "true" : "false", count,
                   muse_notify_unread(&model), (unsigned long)received,
                   (unsigned long)duplicates, (unsigned long)rejected,
                   (unsigned long)errors, (unsigned long)model.overwritten,
                   pending_count, dirty, playing ? "true" : "false", last_http);
  GIVE();
  return n > 0 ? (size_t)n : 0;
}
