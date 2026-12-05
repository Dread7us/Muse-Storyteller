/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
enum {MUSE_DIAG_BOOT=1,MUSE_DIAG_CONNECT=2,MUSE_DIAG_CONNECTION=3,MUSE_DIAG_DISCONNECT=4,MUSE_DIAG_RETRY=5,MUSE_DIAG_NETWORK=6,
 MUSE_DIAG_VOICE_BEGIN=10,MUSE_DIAG_FILE=11,MUSE_DIAG_RPC=12,MUSE_DIAG_SECTION=13,MUSE_DIAG_FALLBACK=14,MUSE_DIAG_RECOVERY=15,MUSE_DIAG_VOICE_END=16,
 MUSE_DIAG_MODULE=20,MUSE_DIAG_MODULE_TIMEOUT=21,MUSE_DIAG_WAKE=22,MUSE_DIAG_LIVE_END=23,MUSE_DIAG_TEST=31};
/* Numeric metadata only. No text, URLs, credentials, account IDs or transcripts. */
#if defined(ESP_PLATFORM) || defined(MUSE_DIAGNOSTICS_TEST_RUNTIME)
void muse_diagnostics_init(void);
void muse_diagnostics_poll(void);
uint32_t muse_diag_job(const char *opaque_job);
void muse_diag_record(unsigned event,uint32_t job,int code,int stage,int detail);
size_t muse_diagnostics_json(char *out,size_t cap);
void muse_diagnostics_flush(void);
#else
/* Host harnesses exercise the callers without a device NVS/RTOS service. */
static inline void muse_diagnostics_init(void){}
static inline void muse_diagnostics_poll(void){}
static inline uint32_t muse_diag_job(const char *key){(void)key;return 0;}
static inline void muse_diag_record(unsigned e,uint32_t j,int c,int s,int d){(void)e;(void)j;(void)c;(void)s;(void)d;}
static inline size_t muse_diagnostics_json(char *out,size_t cap){(void)out;(void)cap;return 0;}
static inline void muse_diagnostics_flush(void){}
#endif
#ifdef __cplusplus
}
#endif
