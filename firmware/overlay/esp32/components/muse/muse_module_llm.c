#include "esp_attr.h"
/* SPDX-License-Identifier: Apache-2.0 */
#include "muse_module_llm.h"
#include "muse_memory.h"
#include "muse_native_voice.h"
#include "muse_diagnostics.h"
#include "muse_live.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "muse_module_llm_protocol.h"
#include "muse_playback_receipt.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "driver/uart.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_intr_alloc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "sdkconfig.h"

static const char *TAG = "muse_local_speech";
#define HELLO_RETRY_US (2 * 1000000LL)
#define FRAMING_RECOVERY_INTERVAL_US (30 * 1000000LL)
#define MODULE_WAIT_NOTICE_US (30 * 1000000LL)
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
static bool s_started, s_ready, s_recovering;
static bool s_monitor, s_monitor_changed;
static int s_mic_level = 100;
static int s_speech_speed=1;
static int s_live_volume=-1;
static bool s_control_dirty;
void muse_module_llm_set_speech_speed(int speed){portENTER_CRITICAL(&s_lock);s_speech_speed=speed<0?0:speed>2?2:speed;portEXIT_CRITICAL(&s_lock);}

void muse_module_llm_set_mic_level(int pct)
{
    portENTER_CRITICAL(&s_lock);
    s_mic_level = pct < 0 ? 0 : pct > 100 ? 100 : pct;
    portEXIT_CRITICAL(&s_lock);
}
static int64_t s_meter_at;
static QueueHandle_t s_commands;
static unsigned s_diag_op,s_diag_rx;static int64_t s_diag_at;
static SemaphoreHandle_t s_tx_mutex;
static char s_cloud_session[9];
static unsigned s_recovery_seq,s_recovery_request,s_recovery_done;
static bool s_recovery_ok;
static const char *uart_safe_json(const char *json,char **owned){
    *owned=NULL;size_t extra=0;bool quoted=false,escaped=false;
    for(const char *p=json;*p;p++){
        if(quoted){if(*p=='{'||*p=='}')extra++;
            if(escaped)escaped=false;else if(*p=='\\')escaped=true;else if(*p=='"')quoted=false;
        }else if(*p=='"')quoted=true;
    }
    if(!extra)return json;
    size_t n=strlen(json);char *safe=heap_caps_malloc(n+5*extra+1,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!safe)return NULL;
    char *out=safe;quoted=escaped=false;
    for(const char *p=json;*p;p++){
        if(quoted&&(*p=='{'||*p=='}')){memcpy(out,*p=='{'?"\\u007b":"\\u007d",6);out+=6;}
        else *out++=*p;
        if(quoted){if(escaped)escaped=false;else if(*p=='\\')escaped=true;else if(*p=='"')quoted=false;}
        else if(*p=='"')quoted=true;
    }
    *out=0;*owned=safe;return safe;
}
bool muse_module_llm_send_line(const char *json){
    if(!s_tx_mutex || !json)return false;
    char *owned=NULL;const char *safe=uart_safe_json(json,&owned);if(!safe)return false;
    json=safe;
    xSemaphoreTake(s_tx_mutex,portMAX_DELAY);size_t n=strlen(json);
    bool ok=true;
    // The Module's UART has no hardware flow control. Give its receive path
    // breathing room between bounded bursts of a large JSON request.
    for(size_t at=0;at<n && ok;){
        size_t count=n-at;if(count>128)count=128;
        ok=uart_write_bytes(CONFIG_MUSE_MODULE_LLM_UART_NUM,json+at,count)==(int)count;at+=count;
        if(ok){ok=uart_wait_tx_done(CONFIG_MUSE_MODULE_LLM_UART_NUM,pdMS_TO_TICKS(1000))==ESP_OK;vTaskDelay(1);}
    }
    if(ok)ok=uart_write_bytes(CONFIG_MUSE_MODULE_LLM_UART_NUM,"\n",1)==1;
    xSemaphoreGive(s_tx_mutex);free(owned);return ok;
}
bool muse_module_llm_send_live_line(const char *json){
    if(!s_tx_mutex||!json||strlen(json)>4599)return false;
    if(xSemaphoreTake(s_tx_mutex,pdMS_TO_TICKS(50))!=pdTRUE)return false;
    size_t n=strlen(json);bool ok=true;
    /* Keep all Live packets on the verified small-burst JSON path.
     * Compact independently decodable audio leaves real-time link headroom. */
    for(size_t at=0;at<n&&ok;){
        size_t count=n-at;if(count>128)count=128;
        ok=uart_write_bytes(CONFIG_MUSE_MODULE_LLM_UART_NUM,json+at,count)==(int)count;at+=count;
        if(ok){ok=uart_wait_tx_done(CONFIG_MUSE_MODULE_LLM_UART_NUM,pdMS_TO_TICKS(50))==ESP_OK;vTaskDelay(1);}
    }
    if(ok)ok=uart_write_bytes(CONFIG_MUSE_MODULE_LLM_UART_NUM,"\n",1)==1;
    xSemaphoreGive(s_tx_mutex);return ok;
}
void muse_module_llm_session(char out[9]){portENTER_CRITICAL(&s_lock);memcpy(out,s_cloud_session,9);portEXIT_CRITICAL(&s_lock);}
bool muse_module_llm_send_binary(const char *json,const uint8_t *data,size_t length){
    if(!s_tx_mutex||!json||strncmp(json,"{\"RAW\":",7)||strlen(json)>2048||!data||!length||length>8192)return false;
    xSemaphoreTake(s_tx_mutex,portMAX_DELAY);
    size_t header=strlen(json);bool ok=uart_write_bytes(CONFIG_MUSE_MODULE_LLM_UART_NUM,json,header)==(int)header;
    // RAW bodies bypass the vendor's per-character JSON extractor. Keep
    // bounded bursts for the receive thread, without base64 on the wire.
    for(size_t at=0;ok&&at<length;){size_t count=length-at;if(count>512)count=512;
        ok=uart_write_bytes(CONFIG_MUSE_MODULE_LLM_UART_NUM,data+at,count)==(int)count;at+=count;
        if(ok){ok=uart_wait_tx_done(CONFIG_MUSE_MODULE_LLM_UART_NUM,pdMS_TO_TICKS(1000))==ESP_OK;vTaskDelay(1);}
    }
    if(ok)ok=uart_write_bytes(CONFIG_MUSE_MODULE_LLM_UART_NUM,"\n",1)==1;
    xSemaphoreGive(s_tx_mutex);return ok;
}
static void recover_uart_framing(void){
    // A Core2 reset can interrupt either a JSON request or our bounded RAW
    // body. Drain at most one 8192-byte body, then terminate the vendor's
    // brace accumulator. Invalid old audio still fails its mandatory hash.
    // Also usable after bounded idle-link timeouts, before reclaiming a session.
    static const uint8_t zeros[512]={0};
    xSemaphoreTake(s_tx_mutex,portMAX_DELAY);
    // A truncated RAW *header* may enter body mode only when first closed;
    // the second pass drains that body too.
    for(unsigned pass=0;pass<2;pass++){
        for(unsigned i=0;i<16;i++){
            uart_write_bytes(CONFIG_MUSE_MODULE_LLM_UART_NUM,zeros,sizeof(zeros));
            uart_wait_tx_done(CONFIG_MUSE_MODULE_LLM_UART_NUM,pdMS_TO_TICKS(1000));vTaskDelay(1);
        }
        // A damaged binary header can expose MP3 bytes to the brace counter.
        // Clear accumulated nesting too, not only a two-level partial request.
        for(unsigned i=0;i<64;i++){
            uart_write_bytes(CONFIG_MUSE_MODULE_LLM_UART_NUM,"}\n",2);
            if(i%16==15){uart_wait_tx_done(CONFIG_MUSE_MODULE_LLM_UART_NUM,pdMS_TO_TICKS(1000));vTaskDelay(1);}
        }
    }
    xSemaphoreGive(s_tx_mutex);
}

static void recover_ascii_framing(void){
    // The vendor drops the rest of a read if closing a damaged frame throws.
    // Send whitespace separately so an unfinished buffer at depth zero can
    // clear before the next valid packet is sent.
    static const char close_frame[]="}}}}}}}}";
    xSemaphoreTake(s_tx_mutex,portMAX_DELAY);
    uart_write_bytes(CONFIG_MUSE_MODULE_LLM_UART_NUM,close_frame,sizeof(close_frame)-1);
    uart_wait_tx_done(CONFIG_MUSE_MODULE_LLM_UART_NUM,pdMS_TO_TICKS(1000));
    vTaskDelay(pdMS_TO_TICKS(20));
    uart_write_bytes(CONFIG_MUSE_MODULE_LLM_UART_NUM,"\n",1);
    uart_wait_tx_done(CONFIG_MUSE_MODULE_LLM_UART_NUM,pdMS_TO_TICKS(1000));
    vTaskDelay(pdMS_TO_TICKS(20));
    xSemaphoreGive(s_tx_mutex);
}
bool muse_module_llm_retry_live_line(const char *json){
    if(!json||strlen(json)>4599)return false;
    /* Only the explicit live controller calls this, while it owns the link.
     * Delimit a lost JSON frame; replay is idempotent on the Module. */
    recover_ascii_framing();return muse_module_llm_send_live_line(json);
}
bool muse_module_llm_retry_live_binary(const char *json,const uint8_t *data,size_t length){
    if(!json||strncmp(json,"{\"RAW\":",7)||strlen(json)>2048||!data||!length||length>8192)return false;
    /* An interrupted RAW body must be drained before its cached header/body
     * can be replayed. Its mandatory checks reject the recovery padding. */
    recover_uart_framing();return muse_module_llm_send_binary(json,data,length);
}

static uint32_t s_play_generation, s_cancel_generation, s_record_epoch;
static bool s_cancel_requested, s_cancel_valid;
static muse_module_llm_playback_t s_playback;
// Task-only text belongs in external RAM; preserve internal DMA headroom.
EXT_RAM_BSS_ATTR static char s_transcript[MUSE_LLM_TRANSCRIPT_MAX + 1];
static muse_module_llm_status_t s_status = {
    .state = MUSE_MODULE_LLM_DISCOVERING,
    .detail = "LOADING VOICE...",
};

typedef enum { CMD_LISTEN_BEGIN, CMD_LISTEN_END, CMD_SPEAK, CMD_CANCEL } command_kind_t;
typedef struct {
    command_kind_t kind;
    uint32_t chat_generation, record_epoch;
    char *text;
    unsigned volume,speech_speed;
    char external_key[25];
} command_t;
typedef enum { OP_NONE, OP_HELLO, OP_STATUS, OP_LISTEN_BEGIN, OP_LISTEN, OP_LISTEN_END, OP_SPEAK, OP_CANCEL } operation_t;
bool muse_module_llm_test_framing_stall(bool active_playback){
    muse_native_voice_status_t native;muse_native_voice_status(&native);
    portENTER_CRITICAL(&s_lock);
    bool allowed=s_ready&&!s_cancel_requested&&
        (active_playback?(s_diag_op==OP_SPEAK&&native.active):(s_diag_op==OP_NONE&&!native.active));
    portEXIT_CRITICAL(&s_lock);
    if(!allowed||muse_memory_recorder_active())return false;
    // Synthetic incomplete frame has no action or work target.
    return muse_module_llm_send_line("{\"request_id\":\"framing-test\",\"data\":{\"text\":\"unfinished");
}
typedef struct {
    muse_llm_framer_t framer;
    operation_t operation;
    uint32_t nonce, serial, generation, generation_counter, chat_generation, record_epoch;
    char request_id[48], session[9], probe_id[48];
    int64_t next_probe_at;
    unsigned missing_playback;
    int64_t deadline, retry_at, next_status_at, waiting_since, pause_since, control_at;
    int64_t next_framing_recovery, buffering_since;
    int64_t control_pending_since,control_recover_at;
    unsigned control_recoveries;
    unsigned speech_speed;
    char external_key[25];
    bool accepted, speaking, end_requested, cancel_failed, stop_unconfirmed, no_speech;
} runtime_t;

static const char *waiting_detail(runtime_t *r, int64_t now)
{
    return r->waiting_since && now - r->waiting_since >= MODULE_WAIT_NOTICE_US ?
        "WAITING FOR VOICE MODULE" : "STARTING VOICE MODULE...";
}

static void set_status(muse_module_llm_state_t state, const char *detail)
{
    portENTER_CRITICAL(&s_lock);
    muse_module_llm_state_t previous=s_status.state;
    s_status.state = state;
    strlcpy(s_status.detail, detail, sizeof(s_status.detail));
    portEXIT_CRITICAL(&s_lock);
    if(previous!=state&&(state==MUSE_MODULE_LLM_READY||state==MUSE_MODULE_LLM_DISCOVERING||state==MUSE_MODULE_LLM_UNAVAILABLE||state==MUSE_MODULE_LLM_ERROR))muse_diag_record(MUSE_DIAG_MODULE,0,state,previous,0);
}

static void set_playback(muse_module_llm_playback_t state)
{
    portENTER_CRITICAL(&s_lock);
    s_playback = state;
    if(state!=MUSE_MODULE_LLM_PLAYBACK_ACTIVE && state!=MUSE_MODULE_LLM_PLAYBACK_QUEUED){s_status.paused=false;s_status.pause_requested=false;s_control_dirty=false;}
    if (state != MUSE_MODULE_LLM_PLAYBACK_ACTIVE && s_status.word_active) {
        s_status.word_active = false;
        s_status.word_version++;
    }
    portEXIT_CRITICAL(&s_lock);
}

void muse_module_llm_status(muse_module_llm_status_t *out)
{
    if (!out) return;
    portENTER_CRITICAL(&s_lock);
    *out = s_status;
    if (esp_timer_get_time() - s_meter_at > 1000000LL) out->mic_active = false;
    portEXIT_CRITICAL(&s_lock);
}

void muse_module_llm_set_playback_volume(int volume)
{
    if(volume<0 || volume>100)return;
    portENTER_CRITICAL(&s_lock);if(volume!=s_live_volume){s_live_volume=volume;s_control_dirty=true;}portEXIT_CRITICAL(&s_lock);
}
void muse_module_llm_toggle_pause(void)
{
    portENTER_CRITICAL(&s_lock);
    if(s_playback==MUSE_MODULE_LLM_PLAYBACK_ACTIVE || s_playback==MUSE_MODULE_LLM_PLAYBACK_QUEUED){s_status.pause_requested=!s_status.pause_requested;s_control_dirty=true;}
    portEXIT_CRITICAL(&s_lock);
}

void muse_module_llm_set_monitor(bool on)
{
    portENTER_CRITICAL(&s_lock);
    if (s_monitor != on) s_monitor_changed = true;
    s_monitor = on;
    portEXIT_CRITICAL(&s_lock);
}

muse_module_llm_playback_t muse_module_llm_playback(uint32_t generation)
{
    portENTER_CRITICAL(&s_lock);
    muse_module_llm_playback_t state = generation == s_play_generation ? s_playback : MUSE_MODULE_LLM_PLAYBACK_NONE;
    portEXIT_CRITICAL(&s_lock);
    return state;
}

bool muse_module_llm_transcript(char *out, size_t cap)
{
    if (!out || !cap) return false;
    bool found = false;
    portENTER_CRITICAL(&s_lock);
    size_t length = strlen(s_transcript);
    if (length && cap > length) {
        memcpy(out, s_transcript, length + 1);
        s_transcript[0] = '\0';
        found = true;
    }
    portEXIT_CRITICAL(&s_lock);
    return found;
}

static bool send_command(runtime_t *r, const char *action, const char *text, unsigned volume)
{
    snprintf(r->request_id, sizeof(r->request_id), "muse-%08lx-%08lx", (unsigned long)r->nonce, (unsigned long)++r->serial);
    char *json = muse_llm_bridge_request(r->request_id, r->session, action, r->generation, text, volume);
    if (!json) return false;
    if (!strcmp(action, "status") || !strcmp(action, "listen_begin")) {
        cJSON *root = cJSON_Parse(json);
        cJSON_free(json);
        if (!root) return false;
        portENTER_CRITICAL(&s_lock); bool monitor = s_monitor; portEXIT_CRITICAL(&s_lock);
        cJSON_AddBoolToObject(cJSON_GetObjectItemCaseSensitive(root, "data"), "monitor", monitor);
        portENTER_CRITICAL(&s_lock); int mic_level = s_mic_level; portEXIT_CRITICAL(&s_lock);
        cJSON_AddNumberToObject(cJSON_GetObjectItemCaseSensitive(root, "data"), "mic_level", mic_level);
        json = cJSON_PrintUnformatted(root);
        cJSON_Delete(root);
        if (!json) return false;
    }
    if(!strcmp(action,"speak")){
        cJSON *root=cJSON_Parse(json);cJSON_free(json);if(!root)return false;
        static const char *names[]={"slow","normal","fast"};
        cJSON_AddStringToObject(cJSON_GetObjectItemCaseSensitive(root,"data"),"speed",names[r->speech_speed<=2?r->speech_speed:1]);
        if(r->external_key[0])cJSON_AddStringToObject(cJSON_GetObjectItemCaseSensitive(root,"data"),"external_key",r->external_key);
        json=cJSON_PrintUnformatted(root);cJSON_Delete(root);if(!json)return false;
    }
    bool sent = muse_module_llm_send_line(json);
    cJSON_free(json);
    return sent;
}

static void cancel_operation(runtime_t *r, bool failed);

static void playback_probe(runtime_t *r, int64_t now)
{
    if (r->operation != OP_SPEAK || now < r->next_probe_at) return;
    r->next_probe_at = now + 2000000LL;
    /* Keep the speech request identity intact for word/done/control events. */
    snprintf(r->probe_id, sizeof(r->probe_id), "probe-%08lx-%08lx",
             (unsigned long)r->nonce, (unsigned long)++r->serial);
    char *json = muse_llm_bridge_request(r->probe_id, r->session, "status", r->generation, NULL, 0);
    if (json) { muse_module_llm_send_line(json); cJSON_free(json); }
}

static bool playback_probe_reply(runtime_t *r, const muse_llm_reply_t *reply)
{
    muse_llm_bridge_event_t event;
    if (r->operation != OP_SPEAK || !r->probe_id[0] ||
        !muse_llm_bridge_event(reply, r->session, r->probe_id, r->generation, &event)) return false;
    if (event.kind == MUSE_LLM_EVENT_ERROR) {
        /* A restarted service may no longer know this boot/generation. Join
         * through the existing cancellation/re-discovery path, never mark an
         * unconfirmed speaker stop as successful completion. */
        set_playback(MUSE_MODULE_LLM_PLAYBACK_FAILED);
        cancel_operation(r, true);
        return true;
    }
    if (event.kind != MUSE_LLM_EVENT_READY) return true;
    const cJSON *d = reply->data;
    const cJSON *active = cJSON_GetObjectItemCaseSensitive(d,"playback_generation");
    const cJSON *finished = cJSON_GetObjectItemCaseSensitive(d,"playback_result_generation");
    const cJSON *result = cJSON_GetObjectItemCaseSensitive(d,"playback_result");
    int code = cJSON_IsString(result) ? (!strcmp(result->valuestring,"done") ? 1 :
        !strcmp(result->valuestring,"cancelled") ? 2 : !strcmp(result->valuestring,"error") ? 3 : 0) : 0;
    muse_receipt_t status = muse_playback_receipt(r->generation,
        cJSON_IsNumber(active) ? (uint32_t)active->valuedouble : 0,
        cJSON_IsNumber(finished) ? (uint32_t)finished->valuedouble : 0,
        cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(d,"playback_result_joined")), code,
        cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(d,"busy")), &r->missing_playback);
    if (status != MUSE_RECEIPT_WAIT) {
        set_playback(status == MUSE_RECEIPT_DONE ? MUSE_MODULE_LLM_PLAYBACK_DONE : MUSE_MODULE_LLM_PLAYBACK_FAILED);
        r->operation = OP_NONE; r->deadline = 0; r->pause_since = 0; r->buffering_since = 0;
        set_status(MUSE_MODULE_LLM_READY, status == MUSE_RECEIPT_DONE ? "HOLD TO TALK" : "PLAYBACK INTERRUPTED; TAP RESTART");
    }
    return true;
}

static void fail(runtime_t *r, const char *detail)
{
    if (r->operation == OP_SPEAK || r->operation == OP_CANCEL) set_playback(MUSE_MODULE_LLM_PLAYBACK_FAILED);
    r->operation = OP_NONE;
    r->deadline = 0;
    set_status(MUSE_MODULE_LLM_ERROR, detail);
}


static void end_listening(runtime_t *r)
{
    if (r->operation == OP_LISTEN_BEGIN) {
        r->end_requested = true;
        return;
    }
    if (r->operation != OP_LISTEN) return;
    r->operation = OP_LISTEN_END;
    r->deadline = esp_timer_get_time() + 15000000LL;
    set_status(MUSE_MODULE_LLM_FINALIZING, "FINISHING YOUR WORDS...");
    if (!send_command(r, "listen_end", NULL, 0)) cancel_operation(r, true);
}

static void playback_pause_update(runtime_t *r,bool paused,int64_t now)
{
    if(paused&&!r->pause_since)r->pause_since=now;
    if(!paused&&r->pause_since){r->deadline+=now-r->pause_since;r->pause_since=0;}
    portENTER_CRITICAL(&s_lock);s_status.paused=paused;portEXIT_CRITICAL(&s_lock);
    if(r->speaking){
        if(r->buffering_since)set_status(MUSE_MODULE_LLM_PREPARING,paused?"PAUSED":"BUFFERING NEXT SENTENCE...");
        else set_status(MUSE_MODULE_LLM_SPEAKING,paused?"PAUSED":"SPEAKING...");
    }
}

static void on_frame(const char *frame, size_t length, void *context)
{
    runtime_t *r = context;
    muse_llm_reply_t reply;
    if (!muse_llm_reply_parse(frame, length, &reply)) {
        if(muse_live_active()){
            printf("@live_reject {\"stage\":0,\"bytes\":%u,\"free\":%u,\"largest\":%u}\n",(unsigned)length,(unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),(unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM));fflush(stdout);
        }
        return;
    }
    if (muse_live_reply(reply.root,r->session)) {muse_llm_reply_free(&reply);return;}
    if (muse_native_voice_reply(reply.root,r->session)) { muse_llm_reply_free(&reply); return; }
    if (muse_memory_reply(reply.root, r->session)) { muse_llm_reply_free(&reply); return; }
    if (playback_probe_reply(r, &reply)) { muse_llm_reply_free(&reply); return; }
    muse_llm_bridge_event_t event;
    if (!muse_llm_bridge_event(&reply, r->session, r->request_id, r->generation, &event)) {
        muse_llm_reply_free(&reply);
        return;
    }
    const cJSON *db = cJSON_GetObjectItemCaseSensitive(reply.data, "mic_db");
    const cJSON *active = cJSON_GetObjectItemCaseSensitive(reply.data, "mic_active");
    if (cJSON_IsNumber(db) && isfinite(db->valuedouble) && db->valuedouble >= -100 && db->valuedouble <= 0) {
        portENTER_CRITICAL(&s_lock);
        s_status.mic_db = (float)db->valuedouble;
        s_status.mic_active = cJSON_IsTrue(active);
        s_meter_at = esp_timer_get_time();
        portEXIT_CRITICAL(&s_lock);
    }
    if (event.kind == MUSE_LLM_EVENT_LEVEL) {
        muse_llm_reply_free(&reply);
        return;
    }
    if(event.kind==MUSE_LLM_EVENT_PLAYBACK){
        const cJSON *paused=cJSON_GetObjectItemCaseSensitive(reply.data,"paused");
        if(r->operation==OP_SPEAK && cJSON_IsBool(paused)){
            playback_pause_update(r,cJSON_IsTrue(paused),esp_timer_get_time());
        }
        muse_llm_reply_free(&reply);return;
    }
    if (event.kind == MUSE_LLM_EVENT_WORD) {
        if (r->operation == OP_SPEAK && r->accepted && r->speaking) {
            portENTER_CRITICAL(&s_lock);
            s_status.word_start = event.word_start;
            s_status.word_end = event.word_end;
            s_status.word_active = true;
            s_status.word_version++;
            portEXIT_CRITICAL(&s_lock);
        }
        muse_llm_reply_free(&reply);
        return;
    }
    if (event.kind == MUSE_LLM_EVENT_ERROR && r->operation != OP_NONE) {
        /* An error is not a proof of speaker stop. Recover by joining, and
         * block new work until cancellation is confirmed. */
        ESP_LOGW(TAG, "local request failed: op=%u code=%d", (unsigned)r->operation, reply.error);
        portENTER_CRITICAL(&s_lock); s_status.last_error = reply.error; portEXIT_CRITICAL(&s_lock);
        if (r->operation == OP_CANCEL) {
            r->stop_unconfirmed = true;
            portENTER_CRITICAL(&s_lock); s_ready = false; portEXIT_CRITICAL(&s_lock);
            fail(r, "WAITING FOR VOICE MODULE...");
            set_status(MUSE_MODULE_LLM_DISCOVERING, "WAITING FOR VOICE MODULE...");
        } else if (r->operation == OP_HELLO || r->operation == OP_STATUS) {
            portENTER_CRITICAL(&s_lock); s_ready = false; portEXIT_CRITICAL(&s_lock);
            fail(r, "LOADING VOICE...");
            set_status(MUSE_MODULE_LLM_DISCOVERING, waiting_detail(r, esp_timer_get_time()));
            /* A reboot or a previous client may retire the old session. */
            if (reply.error == -21) {
                r->nonce = esp_random();
                snprintf(r->session, sizeof(r->session), "%08lx", (unsigned long)r->nonce);
            }
            r->retry_at = esp_timer_get_time() + HELLO_RETRY_US;
        } else {
            r->no_speech = (r->operation == OP_LISTEN || r->operation == OP_LISTEN_END) && reply.error == -12;
            set_playback(MUSE_MODULE_LLM_PLAYBACK_FAILED);
            cancel_operation(r, true);
        }
    } else if ((r->operation == OP_HELLO || r->operation == OP_STATUS) && event.kind == MUSE_LLM_EVENT_READY) {
        if (muse_llm_bridge_ready(&reply, CONFIG_MUSE_MODULE_LLM_ASR_MODEL, CONFIG_MUSE_MODULE_LLM_TTS_MODEL)) {
            portENTER_CRITICAL(&s_lock);
            s_ready = true;
            s_recovering = false;
            s_status.last_error = 0;
            s_status.asr_model_found = s_status.tts_model_found = true;
            strlcpy(s_status.version, "musevoice/1", sizeof(s_status.version));
            portEXIT_CRITICAL(&s_lock);
            r->operation = OP_NONE;
            r->stop_unconfirmed = false;
            r->waiting_since = 0;
            r->next_framing_recovery = 0;
            portENTER_CRITICAL(&s_lock); bool monitoring = s_monitor; portEXIT_CRITICAL(&s_lock);
            r->next_status_at = esp_timer_get_time() + (monitoring ? 200000LL : 3000000LL);
            r->deadline = 0;
            set_status(MUSE_MODULE_LLM_READY, "HOLD TO TALK");
            ESP_LOGI(TAG, "bridge ready: protocol=1");
        } else {
            portENTER_CRITICAL(&s_lock); s_ready = false; portEXIT_CRITICAL(&s_lock);
            fail(r, "LOCAL SPEECH SETUP DOES NOT MATCH");
            r->retry_at = esp_timer_get_time() + 5000000LL;
        }
    } else if (r->operation == OP_LISTEN_BEGIN && event.kind == MUSE_LLM_EVENT_LISTENING) {
        /* This event is sent after any older native playback was joined. */
        portENTER_CRITICAL(&s_lock);
        if (s_playback == MUSE_MODULE_LLM_PLAYBACK_CANCELLING)
            s_playback = MUSE_MODULE_LLM_PLAYBACK_CANCELLED;
        portEXIT_CRITICAL(&s_lock);
        r->operation = OP_LISTEN;
        r->deadline = esp_timer_get_time() + 90000000LL;
        set_status(MUSE_MODULE_LLM_LISTENING, "LISTENING...");
        if (r->end_requested) end_listening(r);
    } else if (r->operation == OP_LISTEN_END && event.kind == MUSE_LLM_EVENT_TRANSCRIPT) {
        portENTER_CRITICAL(&s_lock);
        if (r->record_epoch == s_record_epoch)
            strlcpy(s_transcript, event.text, sizeof(s_transcript));
        portEXIT_CRITICAL(&s_lock);
        r->operation = OP_NONE;
        r->deadline = 0;
        set_status(MUSE_MODULE_LLM_READY, "HOLD TO TALK");
    } else if (r->operation == OP_SPEAK) {
        if (event.kind == MUSE_LLM_EVENT_ACCEPTED && !r->accepted) {
            r->accepted = true;
        } else if (event.kind == MUSE_LLM_EVENT_SPEAKING && r->accepted) {
            if(r->buffering_since){r->deadline+=esp_timer_get_time()-r->buffering_since;r->buffering_since=0;}
            r->speaking = true;
            portENTER_CRITICAL(&s_lock);
            s_status.offline_line=cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(reply.data,"offline"));
            portEXIT_CRITICAL(&s_lock);
            set_playback(MUSE_MODULE_LLM_PLAYBACK_ACTIVE);
            set_status(MUSE_MODULE_LLM_SPEAKING, "SPEAKING...");
        } else if(event.kind==MUSE_LLM_EVENT_BUFFERING && r->accepted){
            if(!r->buffering_since)r->buffering_since=esp_timer_get_time();
            set_status(MUSE_MODULE_LLM_PREPARING,"BUFFERING NEXT SENTENCE...");
        } else if (event.kind == MUSE_LLM_EVENT_DONE && r->accepted && r->speaking) {
            /* Never an inference ACK or an estimated duration. */
            set_playback(MUSE_MODULE_LLM_PLAYBACK_DONE);
            r->operation = OP_NONE;
            r->deadline = 0;
            set_status(MUSE_MODULE_LLM_READY, "HOLD TO TALK");
        }
    } else if (r->operation == OP_CANCEL && event.kind == MUSE_LLM_EVENT_CANCELLED) {
        if (!r->cancel_failed) set_playback(MUSE_MODULE_LLM_PLAYBACK_CANCELLED);
        portENTER_CRITICAL(&s_lock); s_recovering = false; portEXIT_CRITICAL(&s_lock);
        r->operation = OP_NONE;
        r->deadline = 0;
        set_status(r->cancel_failed && !r->no_speech ? MUSE_MODULE_LLM_ERROR : MUSE_MODULE_LLM_READY,
                   r->no_speech ? "NO SPEECH HEARD; HOLD TO TALK" :
                   r->cancel_failed ? "LOCAL SPEECH FAILED; TRY AGAIN" : "HOLD TO TALK");
    }
    muse_llm_reply_free(&reply);
}

static void new_generation(runtime_t *r)
{
    portENTER_CRITICAL(&s_lock);
    s_status.word_active = false;
    s_status.word_version++;
    portEXIT_CRITICAL(&s_lock);
    /* Passive status/hello uses wire generation zero, never the turn counter.
     * Reusing a previous turn ID is rejected by the module's replay guard. */
    if (!++r->generation_counter) ++r->generation_counter;
    r->generation = r->generation_counter;
    portENTER_CRITICAL(&s_lock); s_status.issued_generations = r->generation_counter; portEXIT_CRITICAL(&s_lock);
    r->accepted = r->speaking = r->end_requested = r->cancel_failed = false;
    r->no_speech = false;
    r->buffering_since = 0;
}

static void cancel_operation(runtime_t *r, bool failed)
{
    r->buffering_since = 0;
    r->operation = OP_CANCEL;
    r->cancel_failed = failed;
    portENTER_CRITICAL(&s_lock); s_recovering = failed; portEXIT_CRITICAL(&s_lock);
    r->deadline = esp_timer_get_time() + 10000000LL;
    if (!failed) set_playback(MUSE_MODULE_LLM_PLAYBACK_CANCELLING);
    set_status(MUSE_MODULE_LLM_CANCELLING, "STOPPING LOCAL AUDIO...");
    if (!send_command(r, "cancel", NULL, 0)) {
        r->stop_unconfirmed = true;
        portENTER_CRITICAL(&s_lock); s_ready = false; portEXIT_CRITICAL(&s_lock);
        fail(r, "WAITING FOR VOICE MODULE...");
        set_status(MUSE_MODULE_LLM_DISCOVERING, "WAITING FOR VOICE MODULE...");
    }
}

static void handle(runtime_t *r, command_t *command)
{
    if (r->stop_unconfirmed || (r->operation == OP_CANCEL && r->cancel_failed)) {
        free(command->text);
        return;
    }
    /* A read-only heartbeat must never reject a newly queued voice request. */
    if (r->operation == OP_STATUS) {
        r->operation = OP_NONE;
        r->deadline = 0;
    }
    switch (command->kind) {
    case CMD_LISTEN_BEGIN:
        r->record_epoch = command->record_epoch;
        if (r->operation == OP_SPEAK || r->operation == OP_CANCEL)
            set_playback(MUSE_MODULE_LLM_PLAYBACK_CANCELLING);
        new_generation(r);
        r->operation = OP_LISTEN_BEGIN;
        r->deadline = esp_timer_get_time() + 90000000LL;
        portENTER_CRITICAL(&s_lock); s_transcript[0] = '\0'; portEXIT_CRITICAL(&s_lock);
        set_status(MUSE_MODULE_LLM_CANCELLING, "STARTING MICROPHONE...");
        if (!send_command(r, "listen_begin", NULL, 0)) cancel_operation(r, true);
        break;
    case CMD_LISTEN_END:
        end_listening(r);
        break;
    case CMD_SPEAK:
        portENTER_CRITICAL(&s_lock);
        bool cancelled = s_cancel_valid && s_cancel_generation == command->chat_generation;
        portEXIT_CRITICAL(&s_lock);
        if (cancelled) {
            set_playback(MUSE_MODULE_LLM_PLAYBACK_CANCELLED);
            break;
        }
        if (r->operation != OP_NONE) {
            set_playback(MUSE_MODULE_LLM_PLAYBACK_FAILED);
            break;
        }
        new_generation(r);
        r->operation = OP_SPEAK;
        r->next_probe_at=esp_timer_get_time()+2000000LL;r->missing_playback=0;r->probe_id[0]=0;
        r->pause_since=0;r->control_at=0;r->control_pending_since=0;r->control_recover_at=0;r->control_recoveries=0;
        r->chat_generation = command->chat_generation;
        r->speech_speed=command->speech_speed;strlcpy(r->external_key,command->external_key,sizeof(r->external_key));
        /* A failure ceiling, never a signal that the speaker finished. */
        r->deadline = esp_timer_get_time() + 12LL * 60 * 1000000;
        set_status(MUSE_MODULE_LLM_PREPARING, "PREPARING VOICE...");
        if (!send_command(r, "speak", command->text, command->volume)) {
            set_playback(MUSE_MODULE_LLM_PLAYBACK_FAILED);
            cancel_operation(r, true);
        }
        break;
    case CMD_CANCEL:
        if (r->operation == OP_SPEAK && r->chat_generation == command->chat_generation)
            cancel_operation(r, false);
        break;
    }
    free(command->text);
}

static bool resume_recovery_due(bool actual,bool requested,int64_t since,int64_t now,unsigned attempts,int64_t retry_at)
{
    return actual&&!requested&&since>0&&now-since>=2000000LL&&attempts<2&&now>=retry_at;
}

static void playback_controls(runtime_t *r,int64_t now)
{
if(r->operation==OP_SPEAK && r->accepted){
    portENTER_CRITICAL(&s_lock);bool dirty=s_control_dirty,paused=s_status.pause_requested,actual=s_status.paused;int volume=s_live_volume;portEXIT_CRITICAL(&s_lock);
    if(paused!=actual){if(!r->control_pending_since)r->control_pending_since=now;}
    else{r->control_pending_since=0;r->control_recoveries=0;}
    if(r->pause_since&&resume_recovery_due(actual,paused,r->control_pending_since,now,r->control_recoveries,r->control_recover_at)&&
       !muse_memory_recorder_active()&&uxQueueMessagesWaiting(s_commands)==0){
        // Only the operation owner resets ASCII framing; the TX mutex keeps
        // this between complete writes. No audio/session/cache is cancelled.
        recover_ascii_framing();r->control_recoveries++;r->control_recover_at=now+3000000LL;r->control_at=0;dirty=true;
        ESP_LOGW(TAG,"recovering paused voice controls (%u/2)",r->control_recoveries);
    }
    if(volume>=0 && (dirty || paused!=actual || (r->control_at && now-r->control_at>=3000000)) && now-r->control_at>=150000){
        cJSON *root=cJSON_CreateObject(),*d=root?cJSON_AddObjectToObject(root,"data"):NULL;
        if(d){char id[48];snprintf(id,sizeof(id),"ctl-%08lx-%08lx",(unsigned long)r->nonce,(unsigned long)++r->serial);
            cJSON_AddStringToObject(root,"request_id",id);cJSON_AddStringToObject(root,"work_id","musevoice");cJSON_AddStringToObject(root,"object","musevoice.v1");cJSON_AddStringToObject(root,"action","control");
            cJSON_AddStringToObject(d,"session",r->session);cJSON_AddNumberToObject(d,"generation",r->generation);cJSON_AddBoolToObject(d,"paused",paused);cJSON_AddNumberToObject(d,"volume",volume);
            char *json=cJSON_PrintUnformatted(root);if(json){bool ok=muse_module_llm_send_line(json);cJSON_free(json);
                if(ok){portENTER_CRITICAL(&s_lock);if(volume==s_live_volume && paused==s_status.pause_requested)s_control_dirty=false;portEXIT_CRITICAL(&s_lock);r->control_at=now;}}
        }cJSON_Delete(root);
    }
}
}

bool muse_module_llm_recover_transfer_link(void){
    if(muse_memory_recorder_active())return false;
    portENTER_CRITICAL(&s_lock);unsigned token=++s_recovery_seq;s_recovery_request=token;portEXIT_CRITICAL(&s_lock);
    int64_t deadline=esp_timer_get_time()+3000000LL;
    while(esp_timer_get_time()<deadline){
        portENTER_CRITICAL(&s_lock);bool done=s_recovery_done==token,ok=s_recovery_ok;portEXIT_CRITICAL(&s_lock);
        if(done)return ok;
        vTaskDelay(pdMS_TO_TICKS(2));
    }
    portENTER_CRITICAL(&s_lock);if(s_recovery_request==token)s_recovery_request=0;portEXIT_CRITICAL(&s_lock);return false;
}

static bool transfer_recovery_allowed(unsigned op,bool commands_pending,bool native_playback){
    return !commands_pending&&!muse_memory_recorder_active()&&
        (op==OP_NONE||op==OP_HELLO||op==OP_STATUS||(op==OP_SPEAK&&native_playback));
}

static void recover_discovery_framing(runtime_t *r, int64_t now)
{
    if (now < r->next_framing_recovery ||
        !transfer_recovery_allowed(OP_HELLO, uxQueueMessagesWaiting(s_commands) != 0, false)) {
        return;
    }
    muse_native_voice_status_t native;
    muse_native_voice_status(&native);
    if (native.active) {
        return;
    }
    // Boot chatter or an interrupted reply can leave a partial inbound line.
    uart_flush_input(CONFIG_MUSE_MODULE_LLM_UART_NUM);
    muse_llm_framer_init(&r->framer, r->framer.data, r->framer.cap);
    recover_uart_framing();
    // The Module may finish booting after any number of missed probes.
    r->next_framing_recovery = now + FRAMING_RECOVERY_INTERVAL_US;
    ESP_LOGW(TAG, "resynchronized idle voice link");
}

static void check_deadline(runtime_t *r, int64_t now)
{
    if(r->operation==OP_SPEAK && (r->pause_since||r->buffering_since))return;
    if (!r->deadline || now < r->deadline) return;
    muse_diag_record(MUSE_DIAG_MODULE_TIMEOUT,0,-206,r->operation,(int)((now-r->deadline)/1000));
    if (r->operation == OP_LISTEN) end_listening(r);
    else if (r->operation == OP_HELLO || r->operation == OP_STATUS) {
        bool hello_timeout=r->operation==OP_HELLO;
        portENTER_CRITICAL(&s_lock); s_ready = false; portEXIT_CRITICAL(&s_lock);
        fail(r, "LOADING VOICE...");
        set_status(MUSE_MODULE_LLM_DISCOVERING, waiting_detail(r, now));
        if (hello_timeout) {
            recover_discovery_framing(r, now);
        }
        r->retry_at = now + HELLO_RETRY_US;
    } else if (r->operation == OP_CANCEL) {
        r->stop_unconfirmed = true;
        portENTER_CRITICAL(&s_lock); s_ready = false; portEXIT_CRITICAL(&s_lock);
        fail(r, "WAITING FOR VOICE MODULE...");
        set_status(MUSE_MODULE_LLM_DISCOVERING, "WAITING FOR VOICE MODULE...");
    } else {
        set_playback(MUSE_MODULE_LLM_PLAYBACK_FAILED);
        cancel_operation(r, true);
    }
}

static void runtime_task(void *unused)
{
    (void)unused;
    runtime_t r = {.nonce = esp_random()};
    snprintf(r.session, sizeof(r.session), "%08lx", (unsigned long)r.nonce);
    char *frame = heap_caps_malloc(MUSE_LLM_FRAME_MAX + 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!frame) {
        set_status(MUSE_MODULE_LLM_UNAVAILABLE, "LOCAL SPEECH MEMORY UNAVAILABLE");
        vTaskDelete(NULL);
        return;
    }
    muse_llm_framer_init(&r.framer, frame, MUSE_LLM_FRAME_MAX + 1);
    for (;;) {
        int64_t now = esp_timer_get_time();
        portENTER_CRITICAL(&s_lock);s_diag_op=r.operation;s_diag_at=now;portEXIT_CRITICAL(&s_lock);
        portENTER_CRITICAL(&s_lock); bool ready = s_ready; portEXIT_CRITICAL(&s_lock);
        portENTER_CRITICAL(&s_lock);unsigned recovery=s_recovery_request;s_recovery_request=0;
        bool stopping=s_cancel_requested;portEXIT_CRITICAL(&s_lock);
        if(recovery){
            // Delimit only the outgoing JSON parser. Audio, word events and
            // the existing session can continue during this repair.
            bool permitted=transfer_recovery_allowed(r.operation,stopping||uxQueueMessagesWaiting(s_commands)>0,r.external_key[0]!=0);
            if(permitted){recover_ascii_framing();ESP_LOGW(TAG,"recovering voice transfer framing");}
            portENTER_CRITICAL(&s_lock);s_recovery_done=recovery;s_recovery_ok=permitted;portEXIT_CRITICAL(&s_lock);
        }
        portENTER_CRITICAL(&s_lock);
        bool monitor = s_monitor, monitor_changed = s_monitor_changed;
        s_monitor_changed = false;
        portEXIT_CRITICAL(&s_lock);
        if (monitor_changed) r.next_status_at = now;
        /* Hello joins old audio before it acknowledges readiness. It is safe
         * to retry after a module reboot even when the old stop was lost. */
        if (!ready && r.operation == OP_NONE && now >= r.retry_at) {
            if (!r.waiting_since) r.waiting_since = now;
            r.operation = OP_HELLO;
            r.generation = 0;
            r.deadline = now + 10000000LL;
            set_status(MUSE_MODULE_LLM_DISCOVERING, waiting_detail(&r, now));
            if (!send_command(&r, "hello", NULL, 0)) {
                fail(&r, waiting_detail(&r, now));
                set_status(MUSE_MODULE_LLM_DISCOVERING, waiting_detail(&r, now));
                r.retry_at = now + HELLO_RETRY_US;
            }
        }
        muse_native_voice_status_t native;muse_native_voice_status(&native);
        playback_probe(&r, now);
        if (ready && !native.active && !muse_live_active() && r.operation == OP_NONE && now >= r.next_status_at &&
            uxQueueMessagesWaiting(s_commands) == 0) {
            r.operation = OP_STATUS;
            r.generation = 0;
            r.deadline = now + 3000000LL;
            r.next_status_at = now + (monitor ? 200000LL : 3000000LL);
            if (!send_command(&r, "status", NULL, 0)) {
                portENTER_CRITICAL(&s_lock); s_ready = false; portEXIT_CRITICAL(&s_lock);
                fail(&r, "WAITING FOR VOICE MODULE...");
            }
        }
        portENTER_CRITICAL(&s_lock);
        bool cancel = s_cancel_requested;
        uint32_t cancel_generation = s_cancel_generation;
        s_cancel_requested = false;
        portEXIT_CRITICAL(&s_lock);
        if (cancel && r.operation == OP_SPEAK && r.chat_generation == cancel_generation)
            cancel_operation(&r, false);
        playback_controls(&r,now);
        command_t command;
        while (xQueueReceive(s_commands, &command, 0) == pdTRUE) handle(&r, &command);
        unsigned char bytes[512];
        // Short acknowledgements must not wait 20 ms for a 512-byte read to
        // fill. Retain the quieter idle wait when no audio work is active.
        int n = uart_read_bytes(CONFIG_MUSE_MODULE_LLM_UART_NUM, bytes, sizeof(bytes),
                               pdMS_TO_TICKS(native.active || muse_live_active() || r.operation==OP_SPEAK ? 2 : 20));
        portENTER_CRITICAL(&s_lock);memcpy(s_cloud_session,r.session,9);portEXIT_CRITICAL(&s_lock);
        if(n>0){portENTER_CRITICAL(&s_lock);s_diag_rx+=n;portEXIT_CRITICAL(&s_lock);}
        if (n > 0) muse_llm_framer_feed(&r.framer, bytes, (size_t)n, on_frame, &r);
        now = esp_timer_get_time();
        check_deadline(&r, now);
        // Native packet ACKs and user controls have priority over periodic
        // meter/status and archive/usage traffic during the finite download.
        muse_memory_tick(r.session, ready && !native.active && !muse_live_active() && (r.operation == OP_NONE || (r.operation == OP_SPEAK && !r.speaking)) && uxQueueMessagesWaiting(s_commands) == 0);
    }
}

static bool ready(void)
{
    portENTER_CRITICAL(&s_lock); bool value = s_ready && !s_recovering; portEXIT_CRITICAL(&s_lock);
    return value;
}

static esp_err_t post(command_t *command)
{
    if (!s_commands || !ready()) return ESP_ERR_INVALID_STATE;
    return xQueueSend(s_commands, command, 0) == pdTRUE ? ESP_OK : ESP_ERR_TIMEOUT;
}

esp_err_t muse_module_llm_start(void)
{
    if(!s_tx_mutex){static StaticSemaphore_t storage;s_tx_mutex=xSemaphoreCreateMutexStatic(&storage);}
    if (s_started) return ESP_OK;
    if (!muse_llm_model_name_valid(CONFIG_MUSE_MODULE_LLM_ASR_MODEL) ||
        !muse_llm_model_name_valid(CONFIG_MUSE_MODULE_LLM_TTS_MODEL)) {
        set_status(MUSE_MODULE_LLM_NEEDS_MODELS, "LOCAL SPEECH MODELS NEED SETUP");
        return ESP_ERR_INVALID_ARG;
    }
    uart_config_t config = {.baud_rate = CONFIG_MUSE_MODULE_LLM_BAUD_RATE,
        .data_bits = UART_DATA_8_BITS, .parity = UART_PARITY_DISABLE, .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE, .source_clk = UART_SCLK_DEFAULT};
    esp_err_t err = uart_param_config(CONFIG_MUSE_MODULE_LLM_UART_NUM, &config);
    if (err != ESP_OK) return err;
    err = uart_set_pin(CONFIG_MUSE_MODULE_LLM_UART_NUM, CONFIG_MUSE_MODULE_LLM_TX_GPIO,
        CONFIG_MUSE_MODULE_LLM_RX_GPIO, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    if (err != ESP_OK) return err;
    err = uart_driver_install(CONFIG_MUSE_MODULE_LLM_UART_NUM, 8192, 0, 0, NULL,
                              ESP_INTR_FLAG_LEVEL2);
    if (err != ESP_OK) return err;
    // Drain well before the 128-byte FIFO fills. Keep the driver allocation
    // policy unchanged so the encrypted network retains its DMA reserve.
    err=uart_set_rx_full_threshold(CONFIG_MUSE_MODULE_LLM_UART_NUM,16);
    if(err==ESP_OK)err=uart_set_rx_timeout(CONFIG_MUSE_MODULE_LLM_UART_NUM,2);
    if(err!=ESP_OK){uart_driver_delete(CONFIG_MUSE_MODULE_LLM_UART_NUM);return err;}
    ESP_LOGI(TAG,"UART RX threshold=16, timeout=2; priority-2 receive interrupt");
    s_commands = xQueueCreate(8, sizeof(command_t));
    if (!s_commands || xTaskCreate(runtime_task, "muse_local_uart", 6144, NULL, 4, NULL) != pdPASS) {
        if (s_commands) vQueueDelete(s_commands);
        s_commands = NULL;
        uart_driver_delete(CONFIG_MUSE_MODULE_LLM_UART_NUM);
        return ESP_ERR_NO_MEM;
    }
    s_started = true;
    return ESP_OK;
}

esp_err_t muse_module_llm_listen_begin(void)
{
    if(muse_memory_recorder_active())return ESP_ERR_INVALID_STATE;
    portENTER_CRITICAL(&s_lock);
    uint32_t epoch = ++s_record_epoch;
    s_transcript[0] = '\0';
    portEXIT_CRITICAL(&s_lock);
    command_t command = {.kind = CMD_LISTEN_BEGIN, .record_epoch = epoch};
    return post(&command);
}

esp_err_t muse_module_llm_listen_end(void)
{
    command_t command = {.kind = CMD_LISTEN_END};
    return post(&command);
}

static esp_err_t speak_internal(uint32_t generation, const char *text, unsigned volume,const char *key)
{
    if (!muse_llm_text_valid(text, MUSE_LLM_TEXT_MAX) || volume > 100) return ESP_ERR_INVALID_ARG;
    if(muse_memory_recorder_active())return ESP_ERR_TIMEOUT;
    if (!ready()) return ESP_ERR_INVALID_STATE;
    char *copy = strdup(text);
    if (!copy) return ESP_ERR_NO_MEM;
    portENTER_CRITICAL(&s_lock);
    bool busy = s_playback == MUSE_MODULE_LLM_PLAYBACK_QUEUED || s_playback == MUSE_MODULE_LLM_PLAYBACK_ACTIVE ||
        s_playback == MUSE_MODULE_LLM_PLAYBACK_CANCELLING;
    if (!busy) {
        s_play_generation = generation;
        s_playback = MUSE_MODULE_LLM_PLAYBACK_QUEUED;
        s_status.paused=false;s_status.pause_requested=false;s_live_volume=(int)volume;s_control_dirty=false;
    }
    portEXIT_CRITICAL(&s_lock);
    if (busy) { free(copy); return ESP_ERR_TIMEOUT; }
    portENTER_CRITICAL(&s_lock);unsigned speech_speed=s_speech_speed;portEXIT_CRITICAL(&s_lock);
    command_t command = {.speech_speed=speech_speed,.kind = CMD_SPEAK, .chat_generation = generation, .text = copy, .volume = volume};
    if(key)strlcpy(command.external_key,key,sizeof(command.external_key));
    esp_err_t result = post(&command);
    if (result != ESP_OK) { free(copy); set_playback(MUSE_MODULE_LLM_PLAYBACK_FAILED); }
    return result;
}

void muse_module_llm_cancel(uint32_t generation)
{
    /* Cancellation has a dedicated mailbox, so a full command queue cannot
     * drop it. Its generation also invalidates an unsent queued speak. */
    portENTER_CRITICAL(&s_lock);
    if (s_play_generation == generation &&
        (s_playback == MUSE_MODULE_LLM_PLAYBACK_QUEUED || s_playback == MUSE_MODULE_LLM_PLAYBACK_ACTIVE ||
         s_playback == MUSE_MODULE_LLM_PLAYBACK_CANCELLING)) {
        s_cancel_generation = generation;
        s_cancel_valid = s_cancel_requested = true;
        s_playback = MUSE_MODULE_LLM_PLAYBACK_CANCELLING;
    }
    portEXIT_CRITICAL(&s_lock);
}

esp_err_t muse_module_llm_speak(uint32_t gen,const char *text,unsigned volume){return speak_internal(gen,text,volume,NULL);}
esp_err_t muse_module_llm_speak_external(uint32_t gen,const char *text,unsigned volume,const char *key){if(!key||strlen(key)!=24)return ESP_ERR_INVALID_ARG;return speak_internal(gen,text,volume,key);}

void muse_module_llm_diagnostic(unsigned *baud,unsigned *op,unsigned *age,unsigned *rx){uint32_t rate=0;uart_get_baudrate(CONFIG_MUSE_MODULE_LLM_UART_NUM,&rate);*baud=rate;portENTER_CRITICAL(&s_lock);*op=s_diag_op;*age=(unsigned)((esp_timer_get_time()-s_diag_at)/1000);*rx=s_diag_rx;portEXIT_CRITICAL(&s_lock);}
