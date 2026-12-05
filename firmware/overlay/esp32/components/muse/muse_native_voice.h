/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include "cJSON.h"
#ifdef __cplusplus
extern "C" {
#endif
bool muse_native_voice_reply(const cJSON *root,const char *session);
bool muse_native_voice_begin(const char *key,uint32_t generation,int voice,int speed);
/* Muse's documented message-addressed TTS, using the app's selected voice. */
bool muse_native_voice_begin_message(const char *message,const char *text,uint32_t generation);
/* 0 preparing; 1 script/cache ready; -1 unavailable; -2 another job stopping. */
int muse_native_voice_copy(uint32_t generation,char *text,size_t capacity,char key[25]);
bool muse_native_voice_rebind(uint32_t previous,uint32_t current);
void muse_native_voice_cancel(void);
void muse_native_voice_dismiss_failure(void);
bool muse_native_voice_has_pending_sections(void);
enum {
    MUSE_NATIVE_SECTION_WAITING=1, MUSE_NATIVE_SECTION_DOWNLOADING,
    MUSE_NATIVE_SECTION_CHECKING, MUSE_NATIVE_SECTION_RECHECKING,
    MUSE_NATIVE_SECTION_PIPER,
};
typedef struct {
    unsigned phase,received,total,elapsed_ms,error,recoveries;
    unsigned source_ready_ms,opening_ready_ms,words_total,opening_words,words_ready;
    unsigned sections_total,sections_ready,audio_ready_ms,detail;
    bool active;
    char job[25];
} muse_native_voice_status_t;
/* 1 waiting for Muse, 2 buffering, 3 verifying, 4 ready, 5 failed, 6 cancelled, 7 recovering. */
void muse_native_voice_status(muse_native_voice_status_t *out);
const char *muse_native_voice_error_title(void);
void muse_native_voice_answer_ready(uint32_t generation,bool pending);
#ifdef __cplusplus
}
#endif
