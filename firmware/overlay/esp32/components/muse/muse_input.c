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

#include "muse_input.h"

#include <stdint.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/task.h"
#include "sdkconfig.h"
#if CONFIG_LV_USE_SNAPSHOT && CONFIG_MUSE_MODULE_LLM
#include "esp_debug_helpers.h"
#endif
#if CONFIG_PM_ENABLE
#include "esp_pm.h"
#include "esp_sleep.h"
#endif

#include "muse_battery.h"
#include "muse_ble.h"
#include "muse_board.h"
#include "muse_chat.h"
#include "muse_conversation.h"
#include "muse_console.h"
#include "muse_link.h"
#include "muse_mem.h"
#include "muse_menu.h"
#include "muse_settings.h"
#include "muse_settings_ui.h"
#if CONFIG_MUSE_MODULE_LLM
#include "muse_module_llm.h"
#include "muse_diagnostics.h"
#include "muse_notifications.h"
#include "muse_story.h"
#include "muse_live.h"
#include "muse_live_text.h"
#include "muse_native_voice.h"
#include "muse_memory.h"
#include "muse_status_model.h"
#include "esp_timer.h"
#endif
#include "muse_state.h"
#include "muse_ui.h"
#include "muse_voice.h"
#include "muse_wifi.h"
#include "muse_weather.h"
#if CONFIG_MUSE_VIDEO
#include "muse_video.h"
#endif
#if CONFIG_MUSE_WATCHER_CAMERA
#include "boards/watcher_camera.h"
#endif

static atomic_uint s_touch_talk_events;

void muse_input_touch_talk(bool pressed)
{
    atomic_fetch_or(&s_touch_talk_events, pressed ? MUSE_BTN_TALK_PRESS : MUSE_BTN_TALK_RELEASE);
}

static const char *TAG = "muse_input";

#define POLL_MS 10
#define REST_POLL_MS 50        /* screen off and paused: still quick to wake */
#define REST_WAIT_MS 1000      /* paused, buttons that interrupt: the rest waits this long */
#define NAP_WAIT_MS 10000      /* ... and Wi-Fi napping */
#define POWER_MS 2000          /* refresh battery */
#define REST_POWER_MS 10000    /* ... while paused */
#define WIFI_NAP_MS (2 * 60 * 1000)   /* low power this long: Wi-Fi off until it ends */
#define DOUBLE_TICKS 35        /* 350 ms: a second aux press within this toggles phone setup */

#define GOODBYE_MS 1500        /* let the goodbye animation play */
#define HINT_TICKS 60          /* 0.6 s: warn that holding powers off */
#define LONG_TICKS 150         /* 1.5 s: power off */
#define SLEEP_CHECK_MS 100

#define SERIAL_RX 1024         /* the driver drops what doesn't fit, so a console line must */
#define SERIAL_LINE 1024
#define CHAT_MAX (192 * 1024)  /* a typed message, assembled from "chat+=" lines */

static QueueHandle_t s_queue;
static bool (*s_console_hook)(const char *line);
static TaskHandle_t s_input;
static bool s_talk_down;
static bool s_cpu_low;      /* display stopped and the CPU allowed to sleep */
static volatile bool s_power_off_requested;
static bool s_cpu_pd;       /* muse_input_power_init() holds the CPU's retention memory */
#if CONFIG_PM_ENABLE
static esp_pm_lock_handle_t s_awake;   /* with s_cpu_pd: held whenever !s_cpu_low */
static bool s_awake_held;
#endif
static volatile bool s_nap_now;   /* ">nap": asleep, as if on battery, nap without waiting WIFI_NAP_MS */

static void post(muse_ptt_t type, bool wake)
{
    muse_input_event_t ev = { .type = type, .wake = wake };
    ESP_LOGI(TAG, "PTT %s%s", type == MUSE_PTT_DOWN ? "down" : "up", wake ? " (waking)" : "");
    xQueueSend(s_queue, &ev, 0);
}

static bool update_power(void);

static void power_off(void)
{
#if CONFIG_MUSE_MODULE_LLM
    if(muse_memory_recorder_active()){muse_memory_recorder_action("recstop",0,0);muse_ui_recorder_wake();return;}
#endif
    if (!muse_board->power_off) {
        return;   /* a physical switch powers it off */
    }
    ESP_LOGI(TAG, "shutting down");
    muse_state_set_asleep(false);
    update_power();
    muse_state_set_progress(0);
    muse_state_set_level(0);
    muse_state_set_mode(MUSE_MODE_OFF);
    muse_state_set_caption("GOODBYE!");
    vTaskDelay(pdMS_TO_TICKS(GOODBYE_MS));
#if CONFIG_PM_ENABLE
    /* Automatic light sleep leaves the timer armed, and a deep sleep would
     * wake on it at once (with s_cpu_pd light sleep stays configured). */
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_TIMER);
#endif
    esp_err_t err = muse_board->power_off();
    /* Only reached if the board couldn't power off. */
    vTaskDelay(pdMS_TO_TICKS(500));
    ESP_LOGE(TAG, "power-off failed (%s)", esp_err_to_name(err));
    muse_state_set_mode(MUSE_MODE_IDLE);
    muse_state_set_caption("COULDN'T POWER OFF");
}

static void set_asleep(bool asleep, const char *why)
{
    if (asleep != muse_state_asleep()) {
        ESP_LOGI(TAG, "%s (%s)", asleep ? "sleeping" : "waking", why);
        muse_state_set_asleep(asleep);
        if (s_input) {
            xTaskNotifyGive(s_input);   /* out of wait_buttons() */
        }
        if (!asleep && !muse_wifi_connected()) {
            muse_wifi_apply();   /* the screen says reconnecting: don't sit out the backoff */
        }
    }
}

static void toggle_phone_setup(void)
{
    bool on = !muse_settings_ble_on();
    ESP_LOGI(TAG, "phone setup %s", on ? "on" : "off");
    muse_settings_set_ble_on(on);
    muse_ble_status_t b;
    muse_ble_status(&b);
    if (on && b.name[0]) {
        muse_state_set_caption("PHONE SETUP: %s", b.name);
    } else {
        muse_state_set_caption("PHONE SETUP %s", on ? "ON" : "OFF");
    }
}

/*
 * Aux button: short press sleeps, a 1.5 s hold powers off, any press wakes.
 * Two quick presses toggle BLE phone setup, so the sleep waits a moment to
 * see whether a second press follows.
 */
static void aux_button(bool pressed, bool edge)
{
    static int held;
    static bool swallow;
    static bool hinted;
    static int sleep_in;    /* ticks until a pending single press sleeps */
    static char saved_caption[64];

    if (sleep_in && --sleep_in == 0) {
        set_asleep(true, muse_board->aux_button);
    }
    if (edge && pressed) {
        held = 0;
        hinted = false;
        swallow = muse_state_asleep();
        if (swallow) {
            set_asleep(false, muse_board->aux_button);
        } else if (sleep_in) {
            sleep_in = 0;
            swallow = true;
            toggle_phone_setup();
        }
        return;
    }
    if (pressed && !swallow) {
        if (!muse_board->power_off) {
            return;   /* no hold to power off: a press only sleeps */
        }
        held++;
        if (held == HINT_TICKS) {
            uint32_t v = UINT32_MAX;
            muse_state_caption(saved_caption, sizeof(saved_caption), &v);
            muse_state_set_caption("HOLD TO POWER OFF");
            hinted = true;
        } else if (held == LONG_TICKS) {
            swallow = true;
            power_off();
        }
        return;
    }
    if (edge && !pressed && !swallow) {
        if (hinted) {
            muse_state_set_caption("%s", saved_caption);   /* let go early: cancel */
        } else {
            sleep_in = DOUBLE_TICKS;
        }
    }
}

/* No touch: the aux button opens the menu and steps down it; any press wakes. */
static void menu_button(bool pressed, bool edge)
{
    if (!edge || !pressed) {
        return;
    }
    if (muse_state_asleep()) {
        set_asleep(false, muse_board->aux_button);
    } else if (!s_talk_down) {
        muse_state_poke();
        muse_menu_key(MUSE_MENU_DOWN);
    }
}

static void aux_key(bool pressed, bool edge)
{
    if (muse_board->touch) {
        aux_button(pressed, edge);
    } else {
        menu_button(pressed, edge);
    }
}

/* Talk button: push-to-talk, or Select while the menu is open. Asleep, the
 * press wakes and is posted as a waking one: muse_voice records only if it's
 * still held once awake. */
static void talk_button(unsigned ev)
{
    bool talk_down = s_talk_down;
    static bool swallow;
#if CONFIG_MUSE_WATCHER_CAMERA
    static TickType_t last_release;
    if ((ev & MUSE_BTN_TALK_PRESS) && !muse_state_asleep()
        && !muse_menu_is_open() && last_release
        && xTaskGetTickCount() - last_release <= pdMS_TO_TICKS(350)) {
        ESP_LOGI(TAG, "wheel double-click: camera preview/shutter");
        last_release = 0;
        watcher_camera_preview_toggle();
        swallow = true;
        return;
    }
#endif

    /* A quick tap can latch press and release in the same poll, and a release
     * can land just before the next press; keep them ordered. */
    bool released = ev & MUSE_BTN_TALK_RELEASE;
#if CONFIG_MUSE_WATCHER_CAMERA
    bool saw_release = released;
#endif
    if ((talk_down || swallow) && released) {
        if (talk_down) {
            post(MUSE_PTT_UP, false);
        }
        talk_down = swallow = false;
        released = false;
    }
    if (!talk_down && !swallow && (ev & MUSE_BTN_TALK_PRESS)) {
        if (muse_link_talk_press()) {
            /* Confirmed a Muse app pairing (Link's setup button). */
            muse_state_poke();
            swallow = true;
        } else if (muse_state_asleep()) {
            set_asleep(false, muse_board->talk_button);
            post(MUSE_PTT_DOWN, true);
            talk_down = true;
        } else if (muse_menu_is_open()) {
            muse_state_poke();
            if (!muse_board->keyboard) muse_menu_key(MUSE_MENU_SELECT);
            swallow = true;
        } else {
            post(MUSE_PTT_DOWN, false);
            talk_down = true;
        }
    }
    if ((talk_down || swallow) && released) {
        if (talk_down) {
            post(MUSE_PTT_UP, false);
        }
        talk_down = swallow = false;
    }
#if CONFIG_MUSE_WATCHER_CAMERA
    if (saw_release && !swallow) {
        last_release = xTaskGetTickCount();
    }
#endif
    s_talk_down = talk_down;
}

/* Keyboard menus don't repurpose Space/GO as Select. Navigation wakes the
 * screen without accidentally changing a setting; Enter can confirm pairing. */
static void keyboard_buttons(unsigned ev)
{
    const unsigned mask = MUSE_BTN_UP | MUSE_BTN_DOWN | MUSE_BTN_LEFT |
                          MUSE_BTN_RIGHT | MUSE_BTN_ENTER | MUSE_BTN_ESCAPE;
    if (!(ev & mask) || s_talk_down) return;
    if ((ev & MUSE_BTN_ENTER) && muse_link_talk_press()) {
        muse_state_poke();
        return;
    }
    if (muse_state_asleep()) {
        set_asleep(false, "keyboard");
        return;
    }
    muse_state_poke();
    if (ev & MUSE_BTN_ESCAPE) muse_menu_key(MUSE_MENU_BACK);
    else if (ev & MUSE_BTN_UP) muse_menu_key(MUSE_MENU_UP);
    else if (ev & MUSE_BTN_DOWN) muse_menu_key(MUSE_MENU_DOWN);
    else if (ev & MUSE_BTN_LEFT) muse_menu_key(MUSE_MENU_LEFT);
    else if (ev & MUSE_BTN_RIGHT) muse_menu_key(MUSE_MENU_RIGHT);
    else if (ev & MUSE_BTN_ENTER) muse_menu_key(MUSE_MENU_SELECT);
}

/* A pairing prompt wakes the screen and keeps it on; otherwise idle sleeps. */
static void check_sleep(void)
{
#if CONFIG_MUSE_MODULE_LLM
    if(muse_memory_recorder_active()){set_asleep(false,"recorder protected");muse_state_poke();return;}
    if(muse_settings_ui_recorder_keep_awake()){muse_state_poke();return;}
#endif
    muse_ble_status_t ble;
    muse_ble_status(&ble);
    bool prompt = ble.passkey || muse_link_state() == MUSE_LINK_CONFIRM;
    if (prompt) {
        set_asleep(false, "pairing");
        return;
    }
    int after = muse_settings_sleep_s();
    float mode_t;
    if (after && !muse_state_asleep() && muse_state_mode(&mode_t) == MUSE_MODE_IDLE
        && muse_state_idle_secs() > after) {
        set_asleep(true, "auto-sleep");
    }
}

static void set_cpu_low(bool low)
{
#if CONFIG_PM_ENABLE
    esp_pm_config_t pm = {
        .max_freq_mhz = CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ,
        .min_freq_mhz = low ? CONFIG_XTAL_FREQ : CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ,
        .light_sleep_enable = low,
    };
    if (s_cpu_pd) {
        /* Light sleep stays configured: turning it off would free the
         * retention memory. The lock keeps the chip out of it instead, taken
         * before the full clock and let go only after the low one. */
        pm.light_sleep_enable = true;
        if (!low && !s_awake_held) {
            esp_pm_lock_acquire(s_awake);
            s_awake_held = true;
        }
    }
    esp_err_t err = esp_pm_configure(&pm);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "power management: %s", esp_err_to_name(err));
    }
    if (s_cpu_pd && low && s_awake_held && err == ESP_OK) {
        esp_pm_lock_release(s_awake);
        s_awake_held = false;
    }
#else
    (void)low;
#endif
}

void muse_input_power_init(void)
{
#if CONFIG_PM_ENABLE && CONFIG_PM_POWER_DOWN_CPU_IN_LIGHT_SLEEP
    esp_err_t err = esp_sleep_cpu_retention_init();
    if (err == ESP_OK) {
        err = esp_pm_lock_create(ESP_PM_NO_LIGHT_SLEEP, 0, "muse_awake", &s_awake);
    }
    if (err == ESP_OK) {
        esp_pm_lock_acquire(s_awake);
        s_awake_held = true;
        const esp_pm_config_t pm = {
            .max_freq_mhz = CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ,
            .min_freq_mhz = CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ,
            .light_sleep_enable = true,
        };
        err = esp_pm_configure(&pm);
    }
    s_cpu_pd = err == ESP_OK;
    if (!s_cpu_pd) {
        if (s_awake) {
            if (s_awake_held) {
                esp_pm_lock_release(s_awake);
                s_awake_held = false;
            }
            esp_pm_lock_delete(s_awake);
            s_awake = NULL;
        }
        esp_sleep_cpu_retention_deinit();
        ESP_LOGW(TAG, "CPU stays powered in light sleep: no retention memory (%s)", esp_err_to_name(err));
    } else {
        ESP_LOGI(TAG, "CPU powers down in light sleep: retention memory held");
    }
#endif
    muse_battery_note_cpu_pd(s_cpu_pd);
}

bool muse_input_cpu_pd(void)
{
    return s_cpu_pd;
}

/*
 * On battery with the screen dark and voice resting: stop the display and let
 * the CPU drop to the crystal clock and light-sleep between polls, or until a
 * button interrupts (wait_buttons). Returns true while the display is stopped.
 * With a USB host attached (">nap" on the bench) the CPU stays at full speed:
 * at the crystal clock a long line of serial output can stall the USB console
 * until the host reopens the port.
 */
static bool update_power(void)
{
    static bool paused;
    bool pause = muse_board->display_pause && muse_state_on_battery() && muse_state_asleep()
                 && muse_ui_dark() && muse_voice_resting();
    bool want_low = pause && !muse_console_host();
    if (pause == paused && want_low == s_cpu_low) {
        return paused;
    }
    if (pause && !paused) {
        muse_board->display_pause(true);
    }
    if (want_low != s_cpu_low) {
        set_cpu_low(want_low);
    }
    if (!pause && paused) {
        muse_board->display_pause(false);
    }
    paused = pause;
    s_cpu_low = want_low;
    ESP_LOGI(TAG, "%s", s_cpu_low ? "low power: display paused"
                        : paused  ? "display paused (USB host: CPU at full speed)"
                                  : "full power");
    return paused;
}

/*
 * Low power for WIFI_NAP_MS: Wi-Fi off, since keeping it associated costs
 * more than the rest of the chip. It rejoins when the screen wakes or USB
 * power arrives; meanwhile nothing reaches the device over the network.
 * Not while a voice note recorded offline waits to go (for a while). Returns
 * true while napping.
 */
static bool update_wifi_nap(TickType_t now, bool paused)
{
    static TickType_t low_since;
    static bool napping;
    if (!s_cpu_low) {
        low_since = now;
    }
    if (!muse_state_asleep() && s_nap_now) {
        s_nap_now = false;
        muse_state_set_as_if_battery(false);
    }
    bool nap = paused && !muse_voice_notes_waiting()
               && (s_nap_now || (s_cpu_low && now - low_since >= pdMS_TO_TICKS(WIFI_NAP_MS)));
#if CONFIG_MUSE_MODULE_LLM
    nap = nap && muse_chat_wait_state() == MUSE_CHAT_WAIT_NONE && !muse_notifications_background();
#endif
    if (nap != napping) {
        napping = nap;
        ESP_LOGI(TAG, "Wi-Fi %s", nap ? "napping" : "waking");
        muse_wifi_nap(nap);
    }
    return napping;
}

/* Independent POWER never goes through PTT, AUX's menu or its setup double
 * click. LONG is supplied by the board only after a validated hold. */
static bool s_power_down, s_power_swallow;

static void power_release(void)
{
    if (!s_power_down) return;
    s_power_down = false;
    if (!s_power_swallow) set_asleep(true, muse_board->power_button);
    s_power_swallow = false;
}

static void dedicated_buttons(unsigned ev)
{
    bool release = (ev & MUSE_BTN_POWER_RELEASE) != 0;
    /* Preserve release-before-new-press ordering for latched boards. */
    if (s_power_down && release) {
        power_release();
        release = false;
    }
    if (!s_power_down && (ev & MUSE_BTN_POWER_PRESS)) {
        s_power_down = true;
        s_power_swallow = muse_state_asleep();
        muse_state_poke();
        if (s_power_swallow) set_asleep(false, muse_board->power_button);
    }
    if (s_power_down && !s_power_swallow && (ev & MUSE_BTN_POWER_LONG)) {
        s_power_swallow = true;   /* no sleep on release after shutdown/failure */
        if (s_talk_down) talk_button(MUSE_BTN_TALK_RELEASE);
        power_off();
    }
    if (release) power_release();
    if (ev & MUSE_BTN_SPEAKER_PRESS) {
        muse_state_poke();
        if (muse_state_asleep()) {
            set_asleep(false, muse_board->speaker_button);   /* wake-only press */
        } else if (muse_state_mode(NULL) != MUSE_MODE_OFF) {
            bool on = !muse_settings_speaker_on();
            muse_settings_set_speaker_on(on);
            if (muse_state_mode(NULL) == MUSE_MODE_IDLE) {
                muse_state_set_caption(on ? "SPEAKER ON" : "SPEAKER OFF");
            }
        }
    }
}

static void input_task(void *arg)
{
    (void)arg;
    bool aux_down = false;
    bool paused = false;
    TickType_t checked = xTaskGetTickCount() - pdMS_TO_TICKS(SLEEP_CHECK_MS);
    TickType_t powered = xTaskGetTickCount() - pdMS_TO_TICKS(POWER_MS);

    for (;;) {
        unsigned ev = muse_board->poll_buttons() | atomic_exchange(&s_touch_talk_events, 0);
#if CONFIG_MUSE_MODULE_LLM
        if(muse_memory_recorder_active()&&!muse_settings_ui_offline_active()){
            unsigned wake=MUSE_BTN_TALK_PRESS|MUSE_BTN_NAV_BACK|MUSE_BTN_NAV_FORWARD|MUSE_BTN_AUX_PRESS;
            if(ev&wake){set_asleep(false,"recorder controls");muse_ui_recorder_wake();}
            ev&=~(wake|MUSE_BTN_TALK_RELEASE|MUSE_BTN_AUX_RELEASE);
        }
#endif
#if CONFIG_MUSE_VIDEO
        /* Any press leaves the video view (its release then does nothing). */
        const unsigned presses = MUSE_BTN_TALK_PRESS | MUSE_BTN_AUX_PRESS | MUSE_BTN_POWER_PRESS |
                                 MUSE_BTN_SPEAKER_PRESS | MUSE_BTN_UP | MUSE_BTN_DOWN | MUSE_BTN_LEFT |
                                 MUSE_BTN_RIGHT | MUSE_BTN_ENTER | MUSE_BTN_ESCAPE;
        if ((ev & presses) && muse_video_is_open()) {
            muse_video_close();
            ev &= ~(presses | MUSE_BTN_POWER_LONG);
        }
#endif
        if (ev & (MUSE_BTN_TALK_PRESS | MUSE_BTN_TALK_RELEASE)) {
            ESP_LOGI(TAG, "talk key:%s%s", ev & MUSE_BTN_TALK_PRESS ? " press" : "",
                     ev & MUSE_BTN_TALK_RELEASE ? " release" : "");
            talk_button(ev);
        }
        if((ev&(MUSE_BTN_NAV_BACK|MUSE_BTN_NAV_FORWARD)) && !s_talk_down){
            muse_state_poke();
            if(muse_state_asleep())set_asleep(false,"navigation");
            else muse_ui_navigation(ev&MUSE_BTN_NAV_BACK?-1:1);
        }
        keyboard_buttons(ev);
        dedicated_buttons(ev);
        /* A latched key (the 1.75's PMU) can report press and release in the
         * same poll, and a release can land just before the next press; keep
         * them ordered, as talk_button does. */
        bool aux_press = ev & MUSE_BTN_AUX_PRESS;
        bool aux_release = ev & MUSE_BTN_AUX_RELEASE;
        bool aux_edge = false;
        if (aux_down && aux_release) {
            aux_down = false;
            aux_release = false;
            aux_edge = true;
            aux_key(false, true);
        }
        if (!aux_down && aux_press) {
            aux_down = aux_edge = true;
            aux_key(true, true);
            if (aux_release) {
                aux_down = false;
                aux_key(false, true);
            }
        }
        if (!aux_edge) {
            aux_key(aux_down, false);
        }

        if (s_power_off_requested) {
            s_power_off_requested = false;
            power_off();
        }

        TickType_t now = xTaskGetTickCount();
        if (now - checked >= pdMS_TO_TICKS(SLEEP_CHECK_MS)) {
            checked = now;
            check_sleep();
        }

        if (now - powered >= pdMS_TO_TICKS(paused ? REST_POWER_MS : POWER_MS)) {
            powered = now;
            muse_power_t p = { .battery_pct = -1 };
            if (muse_board->read_power && muse_board->read_power(&p) == ESP_OK) {
                muse_state_set_power(&p);
                muse_battery_note_power(&p, muse_state_on_battery());
            }
        }

        paused = update_power();
        bool napping = update_wifi_nap(now, paused);
        muse_battery_note_state(muse_state_asleep(), s_cpu_low);
        /* Paused, anything but a button (a pairing prompt, an image) is
         * noticed within REST_WAIT_MS. Napping, nothing comes over the
         * network; USB power arriving is noticed within NAP_WAIT_MS. */
        if (paused && muse_board->wait_buttons) {
            muse_board->wait_buttons(napping ? NAP_WAIT_MS : REST_WAIT_MS);
        } else {
            vTaskDelay(pdMS_TO_TICKS(paused ? REST_POLL_MS : POLL_MS));
        }
    }
}

/* Reads the rest of a line into buf; false if it was too long (the rest is dropped). */
static bool read_line(char *buf, size_t cap)
{
    size_t len = 0;
    bool whole = true;
    uint8_t c;
    while (muse_console_getc(&c) && c != '\n') {
        if (c == '\r') {
            continue;
        }
        if (len < cap - 1) {
            buf[len++] = (char)c;
        } else {
            whole = false;
        }
    }
    buf[len] = '\0';
    return whole;
}

#if CONFIG_MUSE_HATCH
#define CHAT_OVER_SERIAL "true"

/*
 * "chat+=TEXT" adds a piece of a message and "chat=TEXT" adds the last piece
 * and sends it (TEXT escaped: \n \r \t \\). Every line is acknowledged, and the
 * host waits for that before the next: the driver drops what it has no room for.
 */
static char *s_chat;        /* the message so far */
static size_t s_chat_len;

static void chat_line(char *piece, bool last, bool whole)
{
    size_t n = muse_hatch_unescape(piece);
    if (!s_chat) {
        s_chat = heap_caps_malloc(CHAT_MAX, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        s_chat_len = 0;
    }
    const char *err = !whole ? "LINE TOO LONG" : !s_chat ? "OUT OF MEMORY" : s_chat_len + n >= CHAT_MAX ? "TOO LONG" : NULL;
    if (err) {
        free(s_chat);
        s_chat = NULL;
        muse_hatch_console("error", err, NULL);
        return;
    }
    memcpy(s_chat + s_chat_len, piece, n);
    s_chat_len += n;
    s_chat[s_chat_len] = '\0';
    muse_hatch_console("ack", NULL, "\"bytes\":%u", (unsigned)s_chat_len);
    if (last) {
        muse_hatch_text_turn(s_chat);   /* frees it */
        s_chat = NULL;
    }
}

/* Drops a half-sent message and ends a typed turn. */
static void chat_cancel(void)
{
    free(s_chat);
    s_chat = NULL;
    muse_hatch_text_cancel();
}
#else
#define CHAT_OVER_SERIAL "false"   /* no PSRAM: replies come over Link, and only short ones */
#endif

/*
 * Bench: puts the face in a mode ("face=thinking") until the voice path or
 * another "face=" moves it on. "face=happy" goes back to idle with the happy
 * hop, as a finished turn does.
 */
static void set_face(const char *name)
{
    static const char *const modes[MUSE_MODE_COUNT] = {
        [MUSE_MODE_BOOT] = "boot",
        [MUSE_MODE_IDLE] = "idle",
        [MUSE_MODE_LISTENING] = "listening",
        [MUSE_MODE_THINKING] = "thinking",
        [MUSE_MODE_SPEAKING] = "speaking",
        [MUSE_MODE_ERROR] = "error",
        [MUSE_MODE_OFF] = "off",
    };
    muse_state_poke();
    bool happy = !strcmp(name, "happy");
    if (happy) {
        name = "idle";   /* where a finished turn hops to */
    }
    for (int m = 0; m < MUSE_MODE_COUNT; m++) {
        if (!strcmp(name, modes[m])) {
            muse_state_set_mode(MUSE_MODE_IDLE);   /* only idle leaves "off" */
            muse_state_set_mode((muse_mode_t)m);
            if (happy) {
                muse_state_make_happy();
            }
            return;
        }
    }
    printf("@face.error unknown face \"%s\": boot idle listening thinking speaking error off happy\n", name);
    fflush(stdout);
}

/*
 * Console-only commands; false for setup commands. Their buffers are taken
 * per command: without PSRAM, static ones would hold internal RAM for good.
 */
static bool console_command(char *line, bool whole)
{
    if (whole && s_console_hook && s_console_hook(line)) {
        return true;
    }
#if CONFIG_MUSE_VIDEO
    /* The Phone camera item, for a bench without fingers: "video" opens the
     * view (asking the phone for a stream), "video=0" closes it. */
    if (!strcmp(line, "video") || !strcmp(line, "video=0")) {
        muse_state_poke();
        if (line[5]) {
            muse_video_close();
        } else {
            muse_video_open();
        }
        printf("@video %s\n", muse_video_is_open() ? "open" : "closed");
        fflush(stdout);
        return true;
    }
#endif
    if (!strcmp(line, "status")) {
        size_t cap = 1024;   /* long SSID, host and VM names escaped: past 512 */
        char *json = heap_caps_malloc(cap, MUSE_BIG_CAPS);
        if (json) {
            muse_ble_status_json(json, cap);
            printf("@status {\"board\":\"%s\",\"chat\":%s,\"device\":%s}\n", muse_board->name,
                   CHAT_OVER_SERIAL, json);
            fflush(stdout);
            free(json);
        }
        return true;
    }
#if CONFIG_MUSE_MODULE_LLM
    if (!strcmp(line, "usage.status")) {
        muse_usage_view_t u={0};bool valid=muse_memory_usage_copy(&u);
        int remaining=valid?muse_status_reset_seconds(u.reset_after_s,u.received_ms,(uint32_t)(esp_timer_get_time()/1000)):-1;
        printf("@usage {\"valid\":%s,\"used\":%u,\"observed\":%u,\"age\":%u,\"learned\":%s,\"pending\":%s,\"reset\":\"%s\",\"reset_at\":%lld,\"reset_in\":%d,\"checked\":\"%s\",\"refresh\":\"%s\",\"note\":\"%s\",\"last_sync\":\"%s\"}\n",valid?"true":"false",u.used,u.observed,u.age,u.learned?"true":"false",u.pending?"true":"false",u.reset,(long long)u.reset_at,remaining,u.checked,u.refresh_state,u.refresh_note,u.last_sync);fflush(stdout);return true;
    }
    if (!strcmp(line, "memory.status")) {
        muse_memory_view_t v={0};char *text=heap_caps_calloc(1,8192,MUSE_BIG_CAPS);
        if(text){
            v.version=UINT32_MAX;muse_memory_copy(&v,text,8192);uint32_t hash=2166136261u;
            for(const unsigned char *p=(unsigned char *)text;*p;p++)hash=(hash^*p)*16777619u;
            printf("@memory {\"version\":%lu,\"content_version\":%lu,\"library\":%s,\"page\":%u,\"pages\":%u,\"count\":%u,\"bytes\":%u,\"fnv32\":%lu,\"status\":\"%s\"}\n",(unsigned long)v.version,(unsigned long)v.content_version,v.library?"true":"false",v.page,v.pages,v.count,(unsigned)strlen(text),(unsigned long)hash,v.status);free(text);fflush(stdout);
            printf("@library_action {\"version\":%lu,\"action\":\"%s\",\"chat\":\"%s\",\"has_title_token\":%s}\n",(unsigned long)v.action_version,v.action,v.action_chat,v.title_token[0]?"true":"false");fflush(stdout);
        }return true;
    }
#if LV_USE_SNAPSHOT
    if (!strcmp(line,"memory.library")){muse_memory_action("list",NULL,0);return true;}
    if (!strncmp(line,"memory.page=",12)){
        char id[33]={0};unsigned page=0;
        if(sscanf(line+12,"%32[0-9a-f],%u",id,&page)==2 && strlen(id)==32)muse_memory_action("page",id,page);
        return true;
    }
    if (!strncmp(line,"memory.resume=",14)){
        const char *id=line+14;if(strlen(id)==32 && strspn(id,"0123456789abcdef")==32)muse_memory_action("resume",id,0);return true;
    }
    if (!strcmp(line,"memory.context_test")){
        char *prompt=muse_memory_prompt("Where is the blue lantern?");
        printf("@memory_context {\"available\":%s,\"fixture_recalled\":%s,\"bytes\":%u}\n",prompt?"true":"false",prompt && strstr(prompt,"blue lantern is beside the garden gate")?"true":"false",prompt?(unsigned)strlen(prompt):0);free(prompt);fflush(stdout);return true;
    }
#endif
    if (!strcmp(line,"weather.status")) {
        muse_weather_view_t w;muse_weather_copy(&w);
        printf("@weather {\"valid\":%s,\"busy\":%s,\"temperature_f\":%.1f,\"wind_mph\":%.1f,\"age_seconds\":%lu,\"time\":\"%s\",\"note\":\"%s\"}\n",w.valid?"true":"false",w.busy?"true":"false",w.temperature,w.wind,(unsigned long)w.age_seconds,w.time,w.note);fflush(stdout);return true;
    }
    if(!strcmp(line,"device.readerstate")){uint32_t version=0;unsigned count=0;size_t bytes=0;muse_conversation_diagnostic(&version,&count,&bytes);printf("@conversation_model {\"version\":%lu,\"count\":%u,\"bytes\":%u}\n",(unsigned long)version,count,(unsigned)bytes);fflush(stdout);return true;}
    if(!strcmp(line,"device.uart_recovery_test")||!strcmp(line,"device.uart_recovery_test=active")){
        printf("@uart_recovery_test {\"queued\":%s}\n",muse_module_llm_test_framing_stall(strchr(line,'=')!=NULL)?"true":"false");fflush(stdout);return true;
    }
    if(!strcmp(line,"device.cleartest")){muse_chat_clear_bench();return true;}
    if(!strncmp(line,"device.nativefixture=",21)){muse_chat_native_fixture_key(line+21);return true;}
    if(!strncmp(line,"device.ariafixture=",19)){printf("@aria_fixture {\"queued\":%s}\n",muse_chat_native_fixture_voice_key(line+19,1)?"true":"false");fflush(stdout);return true;}
    if(!strcmp(line,"device.nativefixture")){printf("@native_fixture {\"queued\":%s}\n",muse_chat_native_fixture()?"true":"false");fflush(stdout);return true;}
    if(!strncmp(line,"device.voice_source=",20)){int value=-1,voice=-1;if(sscanf(line+20,"%d,%d",&value,&voice)==2 && value>=0 && value<=1 && voice>=0 && voice<=2){muse_settings_set_voice_source(value);muse_settings_set_muse_voice(voice);}printf("@voice_source {\"source\":%d,\"voice\":%d,\"volume\":%d}\n",muse_settings_voice_source(),muse_settings_muse_voice(),muse_settings_volume());fflush(stdout);return true;}
    if(!strncmp(line,"device.recognized=",18)){printf("@recognized_test {\"queued\":%s}\n",muse_chat_recognized_turn(line+18)?"true":"false");fflush(stdout);return true;}
    if(!strcmp(line,"device.playbacktest")){printf("@playback_test {\"queued\":%s}\n",muse_chat_bench_playback()?"true":"false");fflush(stdout);return true;}
    if(!strncmp(line,"device.connectiontest=",22)){char *end=NULL;unsigned long n=strtoul(line+22,&end,10);printf("@connection_test {\"queued\":%s}\n",end!=line+22 && !*end && n<=12 && muse_chat_bench_retry((unsigned)n)?"true":"false");fflush(stdout);return true;}
    if(!strncmp(line,"device.command=",15)){printf("@device_command {\"queued\":%s}\n",muse_chat_device_command(line+15)?"true":"false");fflush(stdout);return true;}
    if(!strncmp(line,"device.nativefile=",18)){char *end=NULL;unsigned long n=strtoul(line+18,&end,10);if(end&&!*end&&n<=1024*1024)muse_chat_native_file((uint32_t)n);return true;}
    if(!strncmp(line,"device.nativerange=",19)){char id[128]={0};unsigned offset=0;bool queued=sscanf(line+19,"%127[^,],%u",id,&offset)==2&&muse_chat_native_range(id,offset);printf("@native_range {\"queued\":%s}\n",queued?"true":"false");fflush(stdout);return true;}
    if (!strcmp(line,"device.nativeprobe")){printf("@native {\"queued\":%s}\n",muse_chat_native_probe()?"true":"false");fflush(stdout);return true;}
    if(!strcmp(line,"story.status")){
        unsigned generation,scene,ready,phase;muse_story_diagnostic(&generation,&scene,&ready,&phase);
        printf("@story {\"generation\":%u,\"scene\":%u,\"ready\":%u,\"phase\":%u,\"mode\":%d}\n",generation,scene,ready,phase,muse_settings_story_art());fflush(stdout);return true;
    }
    if(!strcmp(line,"live.status")){muse_live_status_t s;muse_live_status(&s);unsigned u,r,p;muse_live_text_diagnostic(&u,&r,&p);printf("@live {\"active\":%s,\"ready\":%s,\"listening\":%s,\"playing\":%s,\"steps\":%u,\"heard\":%u,\"replies\":%u,\"error\":%u,\"user_chars\":%u,\"reply_chars\":%u,\"user_partials\":%u,\"input_frames\":%u,\"input_rejected\":%u,\"input_held\":%s,\"input_overflow\":%s,\"input_sending\":%s,\"input_talking\":%s,\"suppressed\":%u,\"reply_done\":%s,\"settled\":%s}\n",s.active?"true":"false",s.ready?"true":"false",s.listening?"true":"false",s.playing?"true":"false",s.steps,s.heard,s.replies,s.error,u,r,p,s.input_frames,s.input_rejected,s.input_held?"true":"false",s.input_overflow?"true":"false",s.input_sending?"true":"false",s.input_talking?"true":"false",s.suppressed,s.reply_done?"true":"false",s.settled?"true":"false");fflush(stdout);return true;}
    if(!strcmp(line,"live.start")){muse_live_start();return true;}
    if(!strcmp(line,"live.end")){muse_live_end();return true;}
    if(!strcmp(line,"live.interrupt")){muse_live_interrupt();return true;}
    if(!strcmp(line,"live.send")){muse_live_send_turn();return true;}
    if(!strncmp(line,"live.fixture=",13)){printf("@live_fixture {\"ok\":%s}\n",muse_live_fixture(line+13)?"true":"false");fflush(stdout);return true;}
    if(!strcmp(line,"story.next")){muse_story_next();return true;}
    if(!strcmp(line,"story.clear")){muse_story_clear();return true;}
    if(!strcmp(line,"story.test")){
        muse_story_begin("a17c20261124b00c00000002",true);
        muse_story_text("# The Blue Lantern\n\nA girl carried a blue lantern beside a moonlit river. Jade trees sheltered the water and a small bridge led toward the hills.\n\nBeyond the bridge a castle stood beneath the stars. Its kind keeper opened the library and showed her a map.\n\nAt dawn they climbed a mountain together. The lantern lit the path through the snow toward a peaceful village.\n\nHome at last, she set the blue lantern in the window. A little boat passed on the river beneath the sunrise.");return true;
    }
    if(!strcmp(line,"diagnostics.status")){
        char *json=heap_caps_calloc(1,20000,MUSE_BIG_CAPS);
        if(json){muse_diagnostics_json(json,20000);printf("@diagnostics %s\n",json);free(json);fflush(stdout);}return true;
    }
    if(!strcmp(line,"updates.status")){char out[768];muse_notifications_json(out,sizeof(out));printf("@updates %s\n",out);fflush(stdout);return true;}
    if(!strcmp(line,"updates.clear_test")){
        muse_notifications_view_t *v=heap_caps_calloc(1,sizeof(*v),MUSE_BIG_CAPS);
        if(v){muse_notifications_copy(v);for(unsigned i=0;i<MUSE_NOTIFY_COUNT;i++)if(!strcmp(v->items[i].id,"public-update-fixture-0140")||!strcmp(v->items[i].id,"public-native-update-0140")||!strcmp(v->items[i].id,"public-reminder-0140")||!strcmp(v->items[i].id,"public-long-update-0141")||!strcmp(v->items[i].text,"Your blue lantern reminder is due.\n\nIt fired at 5:01 p.m. and the gadget acknowledged it."))muse_notifications_delete(i);free(v);}return true;
    }
    if(!strcmp(line,"updates.full_test")){
        muse_notifications_view_t *v=heap_caps_calloc(1,sizeof(*v),MUSE_BIG_CAPS);char *text=heap_caps_malloc(8193,MUSE_BIG_CAPS);
        if(v&&text){muse_notifications_copy(v);for(unsigned i=0;i<MUSE_NOTIFY_COUNT;i++)if(!strcmp(v->items[i].id,"public-long-update-0141")){bool complete=false;muse_notifications_detail(i,text,8193,&complete);printf("@updates_detail {\"complete\":%s,\"bytes\":%u,\"tail_present\":%s}\n",complete?"true":"false",(unsigned)strlen(text),strstr(text,"The final sentence is present.")?"true":"false");fflush(stdout);}}
        free(v);free(text);return true;
    }
    if(!strcmp(line,"updates.long_test")){
        char *text=heap_caps_calloc(1,8193,MUSE_BIG_CAPS);
        if(text){while(strlen(text)<7900)strlcat(text,"The blue lantern lights a quiet path beside the river. ",8193);strlcat(text,"The final sentence is present.",8193);muse_notifications_push("public-long-update-0141",text,true);free(text);}return true;
    }
    if(!strcmp(line,"updates.test")){muse_notifications_push("public-update-fixture-0140","Notification test. The blue lantern is on the table.",true);return true;}
    if(!strcmp(line,"diagnostics.flush")){muse_diagnostics_flush();return true;}
    if(!strcmp(line,"diagnostics.test")){muse_diag_record(MUSE_DIAG_TEST,0,-503,12,42);muse_diagnostics_flush();return true;}
    if (!strcmp(line, "voice.status")) {
        muse_module_llm_status_t state;
        muse_module_llm_status(&state);
        unsigned baud,op,age,rx;muse_module_llm_diagnostic(&baud,&op,&age,&rx);printf("@uart {\"baud\":%u,\"op\":%u,\"age_ms\":%u,\"rx\":%u}\n",baud,op,age,rx);
        muse_native_voice_status_t native;muse_native_voice_status(&native);printf("@native_voice {\"phase\":%u,\"received\":%u,\"total\":%u,\"elapsed_ms\":%u,\"error\":%u,\"recoveries\":%u,\"sections_ready\":%u,\"sections_total\":%u,\"section_detail\":%u,\"active\":%s,\"job\":\"%s\"}\n",native.phase,native.received,native.total,native.elapsed_ms,native.error,native.recoveries,native.sections_ready,native.sections_total,native.detail,native.active?"true":"false",native.job);
        printf("@voice {\"state\":%d,\"mic_active\":%s,\"mic_db\":%.1f,\"issued_generations\":%lu,\"last_error\":%d,\"frame_ms\":%d,\"offline_line\":%s}\n",
               state.state, state.mic_active ? "true" : "false", (double)state.mic_db,
               (unsigned long)state.issued_generations, state.last_error, muse_board->frame_ms,
               state.state==MUSE_MODULE_LLM_SPEAKING&&state.offline_line?"true":"false");
        muse_ui_reader_diag_t ui;muse_ui_reader_diagnostic(&ui);
        printf("@display {\"event\":%lu,\"age_ms\":%lu}\n",(unsigned long)ui.display_event,(unsigned long)ui.display_event_age_ms);
        printf("@reader {\"frames\":%lu,\"phase\":%lu,\"age_ms\":%lu,\"chars\":%lu,\"fallbacks\":%lu,\"word_version\":%lu,\"word_start\":%u,\"word_end\":%u}\n",(unsigned long)ui.frames,(unsigned long)ui.phase,(unsigned long)ui.age_ms,(unsigned long)ui.chars,(unsigned long)ui.layout_fallbacks,(unsigned long)state.word_version,state.word_start,state.word_end);
        fflush(stdout);
        return true;
    }
#endif
    bool reset = !strcmp(line, "power.reset");
    if (reset || !strcmp(line, "power")) {
        if (reset) {
            muse_battery_reset();
        }
        const char *saved = muse_battery_saved_json();
        if (saved) {
            printf("@power.saved %s\n", saved);
        }
        size_t cap = 2048;   /* two dozen power locks */
        char *json = heap_caps_malloc(cap, MUSE_BIG_CAPS);
        if (json) {
            muse_battery_json(json, cap);
            printf("@power %s\n", json);
            free(json);
        }
        fflush(stdout);
        return true;
    }
    if (!strcmp(line, "nap")) {
        muse_state_set_as_if_battery(true);
        set_asleep(true, "serial");
        s_nap_now = true;
        return true;
    }
#if LV_USE_SNAPSHOT
    if(!strcmp(line,"ui=speed")){muse_ui_bench_speed();return true;}
    if (!strcmp(line, "ui=commands")) {
        muse_ui_bench_playback(29);
        return true;
    }
    if (!strcmp(line, "ui=sound")) {
        muse_ui_bench_sound();
        return true;
    }
#if CONFIG_MUSE_MODULE_LLM
    if(!strcmp(line,"ui.status_demo=off")){muse_ui_bench_status(-2,0,0,-1);return true;}
    if(!strncmp(line,"ui.status_demo=",15)){
        int pct,charging,rssi,quota;
        if(sscanf(line+15,"%d,%d,%d,%d",&pct,&charging,&rssi,&quota)==4 && pct>=-1 && pct<=100 && (charging==0 || charging==1) && rssi>=-127 && rssi<=0 && quota>=-1 && quota<=100)muse_ui_bench_status(pct,charging,rssi,quota);
        return true;
    }
    if(!strcmp(line,"ui.trace")){
        muse_module_llm_status_t voice;muse_module_llm_status(&voice);muse_ui_reader_diag_t ui;muse_ui_reader_diagnostic(&ui);
        if(voice.state==MUSE_MODULE_LLM_READY && ui.age_ms>10000){esp_backtrace_print_all_tasks(10);fflush(stdout);}
        return true;
    }
    if(!strncmp(line,"ui.playback=",12)){int action=atoi(line+12);muse_ui_bench_playback(action);return true;}
    if(!strncmp(line,"ui.library_test=",16)){
        char id[33]={0};unsigned action=0;
        if(sscanf(line+16,"%32[0-9a-f],%u",id,&action)==2 && strlen(id)==32)muse_ui_bench_library_test(id,(int)action);
        return true;
    }
    if(!strcmp(line,"ui.reader=stress")){muse_ui_bench_page(false);muse_ui_bench_reader_stress();return true;}
    if (!strncmp(line, "ui.conversation=", 16)) {
        const char *value = line + 16;
        int mode = !strcmp(value, "demo") ? 1 : !strcmp(value, "bottom") ? 2 : !strcmp(value, "compact") ? 3 : !strcmp(value, "strip") ? 4 : !strcmp(value, "highlight") ? 5 : 0;
        muse_ui_bench_page(false);
        muse_ui_bench_conversation(mode);
        return true;
    }
#endif
    if (!strcmp(line, "ui.demo=1") || !strcmp(line, "ui.demo=0")) {
        muse_ui_bench_demo(!strcmp(line, "ui.demo=1"));
        return true;
    }
    if (!strcmp(line, "ui=settings") || !strcmp(line, "ui=face")) {
        muse_ui_bench_page(!strcmp(line, "ui=settings"));
        return true;
    }
#endif
    if (!strncmp(line, "face=", 5)) {
        set_face(line + 5);
        return true;
    }
    if (strncmp(line, "chat", 4) != 0) {
        return false;
    }
#if CONFIG_MUSE_HATCH
    if (!strcmp(line, "chat.cancel")) {
        chat_cancel();
        return true;
    }
    if(!strncmp(line,"chat.native=",12)){
        bool queued=whole&&s_chat&&muse_chat_native_message_fixture(line+12,s_chat);
        free(s_chat);s_chat=NULL;s_chat_len=0;
        printf("@native_replay {\"queued\":%s}\n",queued?"true":"false");fflush(stdout);return true;
    }
    bool last = !strncmp(line, "chat=", 5);
    if (last || !strncmp(line, "chat+=", 6)) {
        chat_line(line + (last ? 5 : 6), last, whole);
        return true;
    }
    return false;
#else
    (void)whole;
    muse_hatch_console("error", "THIS BOARD CAN'T CHAT OVER SERIAL", NULL);
    return true;
#endif
}

/*
 * Bench testing over the USB cable: 'd' / 'u' act as the talk button going
 * down / up, so the voice path can be driven without a finger on the button;
 * 'm' plays a built-in MP3 through the reply decoder; 'a' / 's' press the
 * menu's Down / Select; 'p' sends a screenshot; 'z' / 'w' sleep and wake.
 * A line starting with '>' is a setup command, the same "key=value" text as
 * the BLE CMD characteristic, or one of the console's own: "status" prints
 * the device's state, "power" the battery meter (muse_battery.h) and
 * "power.reset" starts it over, "nap" sleeps and leaves Wi-Fi at once (as
 * two minutes asleep on battery would; 'w' rejoins), "face=" shows a face
 * (see set_face), and "chat=" sends a typed message to Hatch (see chat_line
 * and tools/muse/chat.py).
 */
static void serial_task(void *arg)
{
    if (muse_console_install(SERIAL_RX) != ESP_OK) {
        vTaskDelete(NULL);
    }
    for (;;) {
        uint8_t c;
        if (!muse_console_getc(&c)) {
            continue;
        }
        if (c == 'm') {
            muse_voice_request_mp3test();
        } else if (c == 'a' || c == 's') {
            muse_state_poke();
            muse_menu_key(c == 'a' ? MUSE_MENU_DOWN : MUSE_MENU_SELECT);
        } else if (c == 'p') {
            muse_ui_request_snapshot();
        } else if (c == 'z' || c == 'w') {
            set_asleep(c == 'z', "serial");
        } else if (c == '>') {
            char *line = heap_caps_malloc(SERIAL_LINE, MUSE_BIG_CAPS);
            char none[1];   /* no room: the line is read and dropped */
            bool whole = read_line(line ? line : none, line ? SERIAL_LINE : sizeof(none));
            if (line && !console_command(line, whole)) {
                muse_ble_command(line);
            }
            free(line);
        } else if (c == 'd' || c == 'u') {
            muse_state_poke();
            post(c == 'd' ? MUSE_PTT_DOWN : MUSE_PTT_UP, false);
        }
    }
}

void muse_input_set_console_hook(bool (*hook)(const char *line))
{
    s_console_hook = hook;
}

esp_err_t muse_input_start(QueueHandle_t queue)
{
    s_queue = queue;
    if (xTaskCreate(input_task, "muse_input", 4096, NULL, 6, &s_input) != pdPASS) {
        return ESP_FAIL;
    }
    /* Bench-test and setup console; the input still works if it can't start. */
    xTaskCreate(serial_task, "muse_serial", 3584, NULL, 5, NULL);
    return ESP_OK;
}

void muse_input_request_power_off(void)
{
    s_power_off_requested = true;
}
