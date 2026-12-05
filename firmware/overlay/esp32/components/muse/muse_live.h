/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "cJSON.h"
typedef struct {bool active,ready,listening,playing,ending,input_held,input_overflow,input_sending,input_talking,reply_done,settled;unsigned steps,heard,replies,error,input_frames,input_rejected,suppressed;char detail[96],caption[400];} muse_live_status_t;
void muse_live_start(void);
void muse_live_end(void);
void muse_live_interrupt(void);
void muse_live_send_turn(void);
void muse_live_action(void);
bool muse_live_active(void);
bool muse_live_can_start(void);
bool muse_live_test_mode(void);
void muse_live_status(muse_live_status_t *out);
/* Existing voice task owns the call and microphone samples. */
void muse_live_tick(void);
bool muse_live_reply(const cJSON *root,const char *session);
#if LV_USE_SNAPSHOT
/* Bench only: self-authored synthetic PCM; never reads saved recordings. */
bool muse_live_fixture(const char *encoded);
#endif
