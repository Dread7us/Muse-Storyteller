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
void muse_settings_ui_open_story(void);

#include <stdbool.h>
void muse_settings_ui_open_live(void);
void muse_settings_ui_open_updates(void);

#include "lvgl.h"

/*
 * The settings tile (swipe left from Muse): Wi-Fi, Hatch, Bluetooth, Sound,
 * Sleep and Power pages. Runs entirely in the LVGL task; hardware state is
 * polled from the owning modules.
 */

void muse_settings_ui_build(lv_obj_t *tile);
void muse_settings_ui_open_sound(void);
void muse_settings_ui_open_muse(void);
void muse_settings_ui_open_muse_wake(void);
void muse_settings_ui_open_offline(void);
bool muse_settings_ui_offline_active(void);
void muse_settings_ui_offline_ptt(bool down);
#if CONFIG_MUSE_MODULE_LLM && LV_USE_SNAPSHOT
void muse_settings_ui_bench_offline(int action);
#endif
#if CONFIG_MUSE_MODULE_LLM && LV_USE_SNAPSHOT
void muse_settings_ui_bench_wake(int action);
#endif
void muse_settings_ui_open_commands(void);
void muse_settings_ui_open_startup(void);
#if LV_USE_SNAPSHOT
void muse_settings_ui_bench_startup(bool on);
void muse_settings_ui_bench_text(int variant);
#endif
void muse_settings_ui_open_home(void);
void muse_settings_ui_open_weather(void);
void muse_settings_ui_open_recorder(void);
void muse_settings_ui_bench_recorder_reader(bool original);
void muse_settings_ui_bench_recorder_status(void);
void muse_settings_ui_bench_recorder_sleep(int change);
bool muse_settings_ui_recorder_keep_awake(void);
/* LVGL task only. False when already at the boundary. */
bool muse_settings_ui_navigation(int direction);

/* Call periodically from the LVGL task; `visible` = settings tile is showing. */
void muse_settings_ui_tick(bool visible);

/* True when a sub-page is open (the tileview must not steal horizontal swipes). */
bool muse_settings_ui_in_subpage(void);
#if LV_USE_SNAPSHOT
void muse_settings_ui_bench_weather_forecast(void);
void muse_settings_ui_bench_sound(void);
void muse_settings_ui_bench_volume(int pct,bool release);
void muse_settings_ui_bench_speed(void);
#endif

void muse_settings_ui_transport_visible(bool visible);

/* LVGL task only: release idle offline sibling pages before full-screen dictation. */
void muse_settings_ui_transcribe_handoff(void);
