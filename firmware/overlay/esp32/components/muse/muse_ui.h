/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#pragma once

#include <stdbool.h>
#define MUSE_TRANSPORT_RESERVED_PX 35
#include <stdint.h>

#include "esp_err.h"
#include "sdkconfig.h"

/*
 * Bring up the display and build the UI: the avatar on the first tile,
 * settings one swipe to the left. Also owns screen sleep and brightness.
 */
esp_err_t muse_ui_start(void);

/* From any task: the screen has gone dark for sleep (and not yet woken). */
bool muse_ui_dark(void);

/* From any task: the face tile is the currently visible tile. */
bool muse_ui_face_active(void);

/* The functions below run in the LVGL task (or with the display lock held). */

/* Slide back to the face (e.g. when a talk starts). */
void muse_ui_show_face(void);
void muse_ui_start_live(void);
/* Display-task-only: bind a local reader image; detaches itself on deletion. */
void muse_ui_story_bind(void *image);
void muse_ui_story_local_next(void);
void muse_ui_show_story(void);
/* Queue a Back (-1) or Forward (+1) edge; safe from the input task. */
void muse_ui_navigation(int direction);
void muse_ui_recorder_wake(void);
void muse_ui_recorder_screen_off(void);
/* Settings sub-pages turn off the tile swipe so they can use horizontal gestures. */
void muse_ui_set_swipe_enabled(bool enabled);
/* Temporarily applies a brightness while a slider is dragged. */
void muse_ui_preview_brightness(int pct);

/*
 * display.draw_url, from any task. An image covers the face until a tap, a
 * talk, the menu or muse_ui_image_hide(). Pixels are RGB565, high byte first.
 * The size is false without PSRAM for the image or before the UI is up.
 */
bool muse_ui_image_size(int *w, int *h);
/* What the panel shows of those pixels: 16 (colour), or 2 on a four-gray e-paper. */
int muse_ui_image_bits(void);
/* The image is complete: a four-gray e-paper dithers it to its grays. */
void muse_ui_image_done(void);
bool muse_ui_image_draw(int x, int y, int w, int h, const uint16_t *pixels);
void muse_ui_image_hide(void);
/* Watcher camera mode: shows an on-screen shutter hint over the live image. */
void muse_ui_camera_hint(bool visible);

/* Bench testing, from any task: streams the screen over USB serial. */
void muse_ui_request_snapshot(void);
#if CONFIG_LV_USE_SNAPSHOT
/* Bench-only, from any task: select the touch tile without pretending a/s
 * are touch-menu navigation. No effect on non-touch boards. */
void muse_ui_bench_page(bool settings);
void muse_ui_bench_sound(void);
void muse_ui_bench_speed(void);
#if CONFIG_MUSE_MODULE_LLM
void muse_ui_bench_conversation(int mode);
void muse_ui_bench_reader_stress(void);
void muse_ui_bench_status(int pct,int charging,int rssi,int quota);
void muse_ui_bench_library_test(const char *chat,int action);
void muse_ui_bench_playback(int action);
#endif
/* Display-only demo name for privacy-safe screenshots; no provisioning changes. */
void muse_ui_bench_demo(bool enabled);
#endif

#if CONFIG_MUSE_MODULE_LLM
void muse_ui_preview_volume(int pct);
/* Display task: offline full-screen reader; PTT edges may arrive from input. */
void muse_ui_open_transcribe(void);
void muse_ui_transcribe_ptt(bool down);
typedef struct {uint32_t frames,phase,age_ms,chars,layout_fallbacks,display_event,display_event_age_ms;} muse_ui_reader_diag_t;
void muse_ui_reader_diagnostic(muse_ui_reader_diag_t *out);
/* A verified account source may publish a short-lived usage snapshot.
 * No credentials, networking or estimates belong in the UI. -1 = unknown reset. */
void muse_ui_usage_update(int remaining_pct,int reset_after_s,unsigned valid_for_ms);
#endif
