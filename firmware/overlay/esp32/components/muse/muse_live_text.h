/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include "muse_voice_call_core.h"
#ifdef __cplusplus
extern "C" {
#endif
bool muse_live_text_reset(void);
void muse_live_text_begin(bool user);
void muse_live_text_feed(bool user,bool final,bool delta,muse_vc_span_t raw);
void muse_live_text_finish(void);
void muse_live_text_diagnostic(unsigned *user,unsigned *reply,unsigned *partial);
#ifdef __cplusplus
}
#endif
