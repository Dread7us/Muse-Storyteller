/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define MUSE_STORY_WIDTH 320
#define MUSE_STORY_HEIGHT 180
typedef struct {
 uint16_t *pixels; /* Ownership passes to the display task; host-endian RGB565. */
 uint32_t generation;
 unsigned scene,count;
 bool native;
 char title[96],note[48];
} muse_story_frame;
/* Does not wait for artwork. An empty job selects entirely local graphics. */
void muse_story_begin(const char *job,bool requested);
void muse_story_text(const char *text);
void muse_story_seek(size_t byte);
void muse_story_next(void);
void muse_story_clear(void);
bool muse_story_take_frame(muse_story_frame *out);
void muse_story_diagnostic(unsigned *generation,unsigned *scene,unsigned *ready,unsigned *phase);
#ifdef __cplusplus
}
#endif
