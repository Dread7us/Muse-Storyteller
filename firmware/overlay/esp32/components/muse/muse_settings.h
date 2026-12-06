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
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

/*
 * User settings, persisted in NVS. Setters save immediately and then notify the
 * change listener (from the caller's task), which applies the setting to the
 * hardware. Brightness, auto-sleep and the speaker are polled where they're used.
 */

#define MUSE_SSID_MAX 32
#define MUSE_PASS_MAX 64
#define MUSE_HOST_MAX 63
#define MUSE_VM_MAX 63
#define MUSE_TOKEN_MAX 1023

#define MUSE_MIC_GAIN_MAX 36      /* dB; ES7210 PGA, applied in 3 dB steps */

typedef enum {
    MUSE_SETTING_VOLUME,
    MUSE_SETTING_SPEAKER,
    MUSE_SETTING_MIC_GAIN,
    MUSE_SETTING_BRIGHTNESS,
    MUSE_SETTING_SLEEP,
    MUSE_SETTING_WIFI,          /* on/off or credentials */
    MUSE_SETTING_BLE,
    MUSE_SETTING_HATCH,
} muse_setting_t;

typedef void (*muse_setting_cb_t)(muse_setting_t what);

esp_err_t muse_settings_init(void);
void muse_settings_set_listener(muse_setting_cb_t cb);

int muse_settings_offline_mode(void); /* 0 Muse, 1 local notes, 2 local AI */
void muse_settings_set_offline_mode(int mode);
bool muse_settings_transcribe_english(void); /* false: Auto + English translation */
void muse_settings_set_transcribe_english(bool on);
int muse_settings_story_art(void); /* 0 off, 1 local graphics, 2 Muse + local */
void muse_settings_set_story_art(int mode);
bool muse_settings_offline_read(void);
void muse_settings_set_offline_read(bool on);
bool muse_settings_startup_splash(void);
void muse_settings_set_startup_splash(bool on);
int muse_settings_voice_source(void); /* 0 local, 1 native Muse */
void muse_settings_set_voice_source(int source);
int muse_settings_muse_voice(void); /* verified list index */
void muse_settings_set_muse_voice(int voice);
int muse_settings_speech_speed(void); /* 0 slow, 1 normal, 2 fast */
void muse_settings_set_speech_speed(int speed);
int muse_settings_volume(void);         /* 0..100 */
bool muse_settings_speaker_on(void);    /* off: replies are shown, not played */
int muse_settings_mic_gain(void);       /* dB, 0..MUSE_MIC_GAIN_MAX */
int muse_settings_module_mic_level(void); /* Module LLM capture level, 0..100 */
bool muse_settings_speech_follow(void);
void muse_settings_set_speech_follow(bool on);
void muse_settings_set_module_mic_level(int pct);
int muse_settings_brightness(void);     /* 10..100 */
bool muse_settings_recorder_sleep_enforced(void);
void muse_settings_set_recorder_sleep_enforced(bool on);
int muse_settings_sleep_s(void);        /* 0 = never */
bool muse_settings_wifi_on(void);
bool muse_settings_ble_on(void);

void muse_settings_wifi(char ssid[MUSE_SSID_MAX + 1], char pass[MUSE_PASS_MAX + 1]);
void muse_settings_hatch_host(char out[MUSE_HOST_MAX + 1]);
void muse_settings_hatch_vm(char out[MUSE_VM_MAX + 1]);
void muse_settings_hatch_token(char out[MUSE_TOKEN_MAX + 1]);
size_t muse_settings_hatch_token_len(void);

void muse_settings_set_volume(int pct);
void muse_settings_set_speaker_on(bool on);
void muse_settings_set_mic_gain(int db);
void muse_settings_set_brightness(int pct);
void muse_settings_set_sleep_s(int secs);
void muse_settings_set_wifi_on(bool on);
void muse_settings_set_ble_on(bool on);
/* A network name is remembered first among the saved ones and joined now;
 * an empty ssid forgets every saved network. */
void muse_settings_set_wifi(const char *ssid, const char *pass);
void muse_settings_set_hatch_host(const char *host);
void muse_settings_set_hatch_vm(const char *vm);
/* append=true adds to the stored token (for chunked BLE writes). */
esp_err_t muse_settings_set_hatch_token(const char *token, bool append);
