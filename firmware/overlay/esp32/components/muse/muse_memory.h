/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "cJSON.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct { char id[33],title[96]; bool saved; } muse_memory_item_t;
typedef struct {
    uint32_t version,content_version;
    char status[96],chat[33];
    bool library,more,busy,resumed,bold_start,code_start;
    unsigned page,pages,library_offset,count;
    uint8_t style_start;
    uint32_t action_version;
    char action[12],action_chat[33],suggestion[96],title_token[25];
    unsigned title_variant,title_choices;
    muse_memory_item_t items[5];
} muse_memory_view_t;
typedef struct {bool supported,active,audio,older,newer,decoding,capture_live;unsigned queued,polish_done,polish_total,polish_rejected;bool polishing,has_polished;char polish_state[16],copy_kind[12];uint32_t page_version;char purpose[16],language[24];unsigned seconds,lines,audio_mb,page,pages;uint32_t version;char state[16],note[96],id[33],text[1025];} muse_recorder_view_t;
void muse_memory_recorder_copy(muse_recorder_view_t *out);
typedef struct {bool supported,busy,older,newer,story;unsigned page,pages;uint32_t version;char state[16],note[96],id[33],key[25],title[97],text[1025],answer[2049];} muse_local_view_t;
void muse_memory_local_copy(muse_local_view_t *out);
bool muse_memory_local_busy(void);
bool muse_memory_local_action(const char *op,const char *text,const char *recording,unsigned page);

#define MUSE_SD_ROWS 4
typedef struct {char name[73],token[17];bool folder;} muse_sd_item_t;
typedef struct {
    uint32_t version;
    bool mounted,writable,formattable,more,busy;
    unsigned count,page,total_mb,free_mb,done,total;
    char state[14],note[117],path[105],token[17],confirm[117],detail[472],moving[73];
    muse_sd_item_t items[MUSE_SD_ROWS];
} muse_sd_view_t;
void muse_memory_sd_copy(muse_sd_view_t *out);
bool muse_memory_sd_action(const char *action,const char *token,const char *name);
bool muse_memory_recorder_active(void);
bool muse_memory_recorder_action(const char *op,unsigned page,unsigned level);
void muse_memory_init(void);
typedef struct {
    bool valid,learned,pending,refresh_supported,refresh_pending;
    char refresh_note[96],last_sync[32],refresh_state[12];
    unsigned used,observed,age;
    bool accuracy_valid;
    unsigned accuracy_count,accuracy_mae;
    int accuracy_miss;
    uint32_t received_ms;
    int64_t reset_at;
    int reset_after_s;
    char reset[20],checked[24];
} muse_usage_view_t;
bool muse_memory_usage_copy(muse_usage_view_t *out);
bool muse_memory_usage_check(void);
void muse_memory_usage_poll(void);
bool muse_memory_switching(void);
void muse_memory_record(bool user,const char *text);
bool muse_memory_notification_action(const char *op,const char *key,const char *text);
bool muse_memory_action(const char *op,const char *chat,unsigned page);
bool muse_memory_rename(const char *chat,const char *token);
bool muse_memory_copy(muse_memory_view_t *out,char *text,size_t cap);
/* Only the UART owner calls wire functions. They never touch voice request IDs. */
void muse_memory_tick(const char *session,bool idle);
bool muse_memory_reply(const cJSON *root,const char *session);
/* Chat worker only; bounded wait, never the UI or audio task. Caller frees. */
char *muse_memory_prompt(const char *question);
#ifdef __cplusplus
}
#endif
