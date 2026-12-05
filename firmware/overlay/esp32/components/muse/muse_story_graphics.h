/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define MUSE_STORY_SCENES 4
typedef enum {MUSE_ART_FOREST,MUSE_ART_RIVER,MUSE_ART_MOUNTAIN,MUSE_ART_SEA,
 MUSE_ART_SPACE,MUSE_ART_CASTLE,MUSE_ART_CITY,MUSE_ART_LAB,MUSE_ART_ROOM,MUSE_ART_DESERT} muse_story_scene_t;
typedef struct {uint32_t seed,flags;uint8_t kind,night;} muse_story_scene;
typedef struct {char title[96];uint32_t bytes,cues[MUSE_STORY_SCENES];unsigned count;muse_story_scene scenes[MUSE_STORY_SCENES];} muse_story_plan;
bool muse_story_requested(const char *text);
void muse_story_plan_build(muse_story_plan *plan,const char *text);
unsigned muse_story_scene_at(const muse_story_plan *plan,size_t byte);
/* Host-endian RGB565. Bounded, allocation-free, with no network/model calls. */
void muse_story_render(uint16_t *pixels,unsigned width,unsigned height,const muse_story_scene *scene,unsigned index);
#ifdef __cplusplus
}
#endif
