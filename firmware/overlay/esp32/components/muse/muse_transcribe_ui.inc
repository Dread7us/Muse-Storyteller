/* SPDX-License-Identifier: Apache-2.0
 * Full-screen offline dictation, reusing the conversation renderer and player.
 * Display-task widgets; microphone edges are transferred through an atomic box.
 */
static lv_obj_t *s_transcribe_root, *s_transcribe_status, *s_transcribe_bar,
    *s_transcribe_tools;
static bool s_transcribe_raw;
static unsigned s_transcribe_read_view;
static lv_obj_t *s_transcribe_polish_button, *s_transcribe_polish_cancel;
static bool s_transcribe_blank, s_transcribe_new_pending, s_transcribe_starting;
static char s_transcribe_before_id[33];
static lv_obj_t *s_transcribe_meter;
static lv_obj_t *s_transcribe_record, *s_transcribe_save, *s_transcribe_play;
static atomic_uint s_transcribe_keys;
static bool s_transcribe_exit, s_transcribe_reading, s_transcribe_auto,
    s_transcribe_original;
static bool s_transcribe_audio, s_transcribe_wait_page,
    s_transcribe_play_pending;
static uint32_t s_transcribe_generation = 0xd0000000, s_transcribe_page_version;
static unsigned s_transcribe_saved_size, s_transcribe_next_page;
static int64_t s_transcribe_poll;
static muse_recorder_view_t *s_transcribe_view;
static char s_transcribe_notice[96];
#include "muse_transcribe_cue.h"
static lv_obj_t *s_transcribe_cue_box, *s_transcribe_cue_title;
static lv_obj_t *s_transcribe_cue_icon, *s_transcribe_cue_symbol,
    *s_transcribe_cue_mic;
static lv_obj_t *s_transcribe_wave[12], *s_transcribe_input_label;
static unsigned s_transcribe_levels[12];
static void transcribe_action(int action);
static void transcribe_cue_clicked(lv_event_t *e);
static muse_transcribe_cue_t s_transcribe_cue_state;
static uint32_t s_transcribe_rec_seen, s_transcribe_rec_at, s_transcribe_cue_at;
static bool s_transcribe_fresh, s_transcribe_finish_requested;

static lv_obj_t *transcribe_shape(lv_obj_t *parent, int x, int y, int w, int h,
                                  int radius) {
  lv_obj_t *o = lv_obj_create(parent);
  lv_obj_remove_style_all(o);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  lv_obj_set_style_radius(o, radius, 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
  return o;
}

static void transcribe_cue_build(void) {
  s_transcribe_cue_box =
      transcribe_shape(s_transcribe_root, 6, 33, s_w - 12, 48, 11);
  lv_obj_set_style_border_width(s_transcribe_cue_box, 1, 0);
  lv_obj_add_flag(s_transcribe_cue_box, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(s_transcribe_cue_box, transcribe_cue_clicked, LV_EVENT_CLICKED, NULL);
  lv_obj_set_style_border_width(s_transcribe_cue_box, 2, LV_STATE_PRESSED);
  s_transcribe_cue_icon =
      transcribe_shape(s_transcribe_cue_box, 6, 5, 38, 38, 19);
  s_transcribe_cue_mic = lv_obj_create(s_transcribe_cue_icon);
  lv_obj_remove_style_all(s_transcribe_cue_mic);
  lv_obj_set_size(s_transcribe_cue_mic, 38, 38);
  lv_obj_remove_flag(s_transcribe_cue_mic,
                     LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
  transcribe_shape(s_transcribe_cue_mic, 15, 5, 8, 15, 4);
  lv_obj_t *arch = transcribe_shape(s_transcribe_cue_mic, 10, 11, 18, 16, 9);
  lv_obj_set_style_bg_opa(arch, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(arch, 2, 0);
  lv_obj_set_style_border_side(
      arch, LV_BORDER_SIDE_LEFT | LV_BORDER_SIDE_RIGHT | LV_BORDER_SIDE_BOTTOM,
      0);
  transcribe_shape(s_transcribe_cue_mic, 18, 27, 2, 5, 0);
  transcribe_shape(s_transcribe_cue_mic, 13, 32, 12, 2, 1);
  s_transcribe_cue_symbol =
      make_label(s_transcribe_cue_icon, &lv_font_montserrat_16, 0xffffff);
  lv_obj_center(s_transcribe_cue_symbol);
  s_transcribe_cue_title =
      make_label(s_transcribe_cue_box, &lv_font_montserrat_16, 0xf5edff);
  lv_obj_set_pos(s_transcribe_cue_title, 52, 5);
  lv_obj_set_width(s_transcribe_cue_title, s_w - 126);
  lv_obj_remove_flag(s_transcribe_cue_title, LV_OBJ_FLAG_CLICKABLE);
  lv_label_set_long_mode(s_transcribe_cue_title, LV_LABEL_LONG_MODE_CLIP);
  s_transcribe_status =
      make_label(s_transcribe_cue_box, &lv_font_montserrat_14, 0xd3c8e8);
  lv_obj_set_pos(s_transcribe_status, 52, 27);
  lv_obj_set_width(s_transcribe_status, s_w - 132);
  lv_obj_remove_flag(s_transcribe_status, LV_OBJ_FLAG_CLICKABLE);
  lv_label_set_long_mode(s_transcribe_status, LV_LABEL_LONG_MODE_DOTS);
  for (unsigned i = 0; i < 12; i++) {
    s_transcribe_wave[i] = transcribe_shape(s_transcribe_cue_box,
                                            s_w - 71 + (int)i * 4, 14, 2, 3, 1);
    s_transcribe_levels[i] = 0;
  }
  s_transcribe_input_label = make_label(s_transcribe_cue_box, &lv_font_montserrat_14, 0xd3c8e8);
  lv_obj_set_pos(s_transcribe_input_label, s_w - 76, 29);
  lv_obj_set_width(s_transcribe_input_label, 58);
  lv_obj_set_style_text_align(s_transcribe_input_label, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_remove_flag(s_transcribe_input_label, LV_OBJ_FLAG_CLICKABLE);
  s_transcribe_meter = lv_bar_create(s_transcribe_cue_box);
  lv_obj_remove_style_all(s_transcribe_meter);
  lv_obj_set_pos(s_transcribe_meter, 52, 44);
  lv_obj_set_size(s_transcribe_meter, s_w - 77, 2);
  lv_bar_set_range(s_transcribe_meter, 0, 100);
  lv_obj_set_style_bg_color(s_transcribe_meter, lv_color_hex(0x4a345b), 0);
  lv_obj_set_style_bg_opa(s_transcribe_meter, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(s_transcribe_meter, lv_color_hex(0xb994ff),
                            LV_PART_INDICATOR);
  lv_obj_set_style_bg_opa(s_transcribe_meter, LV_OPA_COVER, LV_PART_INDICATOR);
  s_transcribe_rec_seen = UINT32_MAX;
  s_transcribe_rec_at = 0;
  s_transcribe_cue_at = 0;
  s_transcribe_finish_requested = false;
}

static void transcribe_cue_update(const muse_recorder_view_t *v,
                                  const muse_module_llm_status_t *st,
                                  const char *note) {
  uint32_t now = lv_tick_get();
  if (v->version != s_transcribe_rec_seen) {
    s_transcribe_rec_seen = v->version;
    s_transcribe_rec_at = now;
  }
  s_transcribe_fresh =
      s_transcribe_rec_at && (uint32_t)(now - s_transcribe_rec_at) < 4000;
  if (!v->active && !s_transcribe_starting)
    s_transcribe_finish_requested = false;
  muse_transcribe_cue_input_t in = {
      .wifi = muse_wifi_connected(),
      .module_ready = st->state == MUSE_MODULE_LLM_READY,
      .recording = v->active,
      .starting =
          s_transcribe_starting || (v->active && !strcmp(v->state, "starting")),
      .saving = s_transcribe_finish_requested ||
                (v->active && !strcmp(v->state, "saving")),
      .reading = s_transcribe_reading || s_transcribe_play_pending,
      .paused = st->paused || st->pause_requested,
      .preparing = s_transcribe_play_pending ||
                   st->state == MUSE_MODULE_LLM_PREPARING ||
                   st->state == MUSE_MODULE_LLM_CANCELLING,
      .polishing = v->polishing,
      .error = !s_transcribe_blank &&
               (!strcmp(v->state, "error") ||
                !strcmp(v->state, "interrupted") || s_transcribe_notice[0]),
      .has_text = !s_transcribe_blank && v->text[0],
      .capture_live = v->capture_live,
      .fresh = s_transcribe_fresh};
  muse_transcribe_cue_t cue = muse_transcribe_cue(in);
  if (cue == s_transcribe_cue_state &&
      (uint32_t)(now - s_transcribe_cue_at) < 120)
    return;
  bool changed = cue != s_transcribe_cue_state;
  s_transcribe_cue_state = cue;
  s_transcribe_cue_at = now;
  uint32_t accent = 0xc3a0ff, bg = 0x251a37;
  const char *title = "READY TO RECORD", *icon = LV_SYMBOL_OK;
  char detail[96];
  strlcpy(detail, "Tap here to record", sizeof(detail));
  switch (cue) {
  case MUSE_CUE_LISTENING:
    accent = 0x69f0c2;
    bg = 0x10302c;
    title = "SPEAK NOW";
    if (v->decoding || v->queued)
      snprintf(detail, sizeof(detail), "Tap here to save / %u pending",
               v->queued + (v->decoding ? 1 : 0));
    else
      snprintf(detail, sizeof(detail), "Tap here to save / %u:%02u",
               v->seconds / 60, v->seconds % 60);
    break;
  case MUSE_CUE_STARTING:
    title = "WAIT / STARTING MIC";
    icon = LV_SYMBOL_REFRESH;
    accent = 0xffd07b;
    bg = 0x302519;
    strlcpy(detail, "Please wait before speaking", sizeof(detail));
    break;
  case MUSE_CUE_MIC_CHECK:
    title = "WAIT / MIC CHECK";
    icon = LV_SYMBOL_REFRESH;
    accent = 0xffd07b;
    bg = 0x302519;
    strlcpy(detail, "Pause speaking / checking mic", sizeof(detail));
    break;
  case MUSE_CUE_SAVING:
    title = "SAVING LAST WORDS";
    icon = LV_SYMBOL_SAVE;
    accent = 0xffd07b;
    bg = 0x302519;
    strlcpy(detail, "Please pause / finishing your text", sizeof(detail));
    break;
  case MUSE_CUE_PREPARING:
    title = "PREPARING READBACK";
    icon = LV_SYMBOL_REFRESH;
    strlcpy(detail, "Not recording / loading voice", sizeof(detail));
    break;
  case MUSE_CUE_SPEAKING:
    title = "READING ALOUD";
    icon = LV_SYMBOL_VOLUME_MAX;
    snprintf(detail, sizeof(detail), "Not recording / Piper / %u of %u",
             v->page + 1, v->pages);
    break;
  case MUSE_CUE_PAUSED:
    title = "PLAYBACK PAUSED";
    icon = LV_SYMBOL_PAUSE;
    strlcpy(detail, "Not recording / tap Resume", sizeof(detail));
    break;
  case MUSE_CUE_POLISHING:
    title = "POLISHING TEXT";
    icon = LV_SYMBOL_LIST;
    snprintf(detail, sizeof(detail), "AI / %u of %u sections complete",
             v->polish_done, v->polish_total);
    break;
  case MUSE_CUE_SAVED:
    title = "SAVED / READY";
    icon = LV_SYMBOL_SAVE;
    strlcpy(detail,
            !strcmp(v->copy_kind, "polished")
                ? "AI copy ready / Read to hear it"
                : "Read to listen / New to start",
            sizeof(detail));
    break;
  case MUSE_CUE_MODULE:
    title = "CHECK MODULE LLM";
    icon = LV_SYMBOL_CLOSE;
    accent = 0xffa2ba;
    bg = 0x351e2b;
    strlcpy(detail, "Check Module power / please wait", sizeof(detail));
    break;
  case MUSE_CUE_WIFI:
    title = "ENTERING OFFLINE";
    icon = LV_SYMBOL_REFRESH;
    accent = 0xffd07b;
    bg = 0x302519;
    strlcpy(detail, "Pausing Wi-Fi / please wait", sizeof(detail));
    break;
  case MUSE_CUE_ERROR:
    title = "CHECK TRANSCRIPT";
    icon = LV_SYMBOL_CLOSE;
    accent = 0xffa2ba;
    bg = 0x351e2b;
    strlcpy(detail, note, sizeof(detail));
    break;
  default:
    break;
  }
  if (strcmp(lv_label_get_text(s_transcribe_cue_title), title))
    lv_label_set_text(s_transcribe_cue_title, title);
  if (strcmp(lv_label_get_text(s_transcribe_status), detail))
    lv_label_set_text(s_transcribe_status, detail);
  lv_obj_set_style_bg_color(s_transcribe_cue_box, lv_color_hex(bg), 0);
  lv_obj_set_style_border_color(s_transcribe_cue_box, lv_color_hex(accent), 0);
  lv_obj_set_style_text_color(s_transcribe_cue_title, lv_color_hex(accent), 0);
  lv_obj_set_style_bg_color(s_transcribe_cue_icon, lv_color_hex(bg + 0x080808),
                            0);
  bool mic = cue == MUSE_CUE_LISTENING || cue == MUSE_CUE_READY;
  lv_obj_set_flag(s_transcribe_cue_mic, LV_OBJ_FLAG_HIDDEN, !mic);
  lv_obj_set_flag(s_transcribe_cue_symbol, LV_OBJ_FLAG_HIDDEN, mic);
  if (!mic) {
    lv_label_set_text(s_transcribe_cue_symbol, icon);
    lv_obj_center(s_transcribe_cue_symbol);
    lv_obj_set_style_text_color(s_transcribe_cue_symbol, lv_color_hex(accent),
                                0);
  }
  for (unsigned i = 0; i < lv_obj_get_child_count(s_transcribe_cue_mic); i++) {
    lv_obj_t *part = lv_obj_get_child(s_transcribe_cue_mic, i);
    lv_obj_set_style_bg_color(part, lv_color_hex(accent), 0);
    lv_obj_set_style_border_color(part, lv_color_hex(accent), 0);
  }
  bool input = cue == MUSE_CUE_LISTENING;
  unsigned level = muse_transcribe_input_level(input, st->mic_db);
  if (!input || changed) memset(s_transcribe_levels, 0, sizeof(s_transcribe_levels));
  memmove(s_transcribe_levels, s_transcribe_levels + 1, 11 * sizeof(unsigned));
  s_transcribe_levels[11] = level;
  uint32_t sound_color = level >= 95 ? 0xffa077 : level < 25 ? 0x9cc3bc : 0x69f0c2;
  for (unsigned i = 0; i < 12; i++) {
    int height = input ? 3 + (int)(s_transcribe_levels[i] * 21 / 100) : 3;
    lv_obj_set_height(s_transcribe_wave[i], height);
    lv_obj_set_y(s_transcribe_wave[i], 16 - height / 2);
    lv_obj_set_style_bg_color(s_transcribe_wave[i], lv_color_hex(sound_color), 0);
    lv_obj_set_style_bg_opa(s_transcribe_wave[i], input ? LV_OPA_COVER : LV_OPA_30, 0);
  }
  const char *input_label = !input ? "Mic off" : level >= 95 ? "Loud" : level < 25 ? "Quiet" : "Good";
  if (strcmp(lv_label_get_text(s_transcribe_input_label), input_label))
    lv_label_set_text(s_transcribe_input_label, input_label);
  lv_obj_set_style_text_color(s_transcribe_input_label, lv_color_hex(input ? sound_color : 0xc6b9dc), 0);
  lv_obj_set_state(s_transcribe_cue_box, LV_STATE_DISABLED, !muse_transcribe_cue_action(cue));
  lv_obj_set_flag(s_transcribe_meter, LV_OBJ_FLAG_HIDDEN,
                  cue != MUSE_CUE_POLISHING || !v->polish_total);
  if (v->polish_total)
    lv_bar_set_value(
        s_transcribe_meter,
        (int)(100 * LV_MIN(v->polish_done, v->polish_total) / v->polish_total),
        LV_ANIM_OFF);
}
static void transcribe_cue_clicked(lv_event_t *e) {
  (void)e;
  unsigned action = muse_transcribe_cue_action(s_transcribe_cue_state);
  if (action) transcribe_action((int)action);
}
static void transcribe_header_tap(void) {
  if (s_transcribe_screen && s_transcribe_cue_box &&
      !lv_obj_has_state(s_transcribe_cue_box, LV_STATE_DISABLED))
    lv_obj_send_event(s_transcribe_cue_box, LV_EVENT_CLICKED, NULL);
}
static unsigned transcribe_view(void) {
  return s_transcribe_original ? 1 : s_transcribe_raw ? 2 : 0;
}

void muse_ui_transcribe_ptt(bool down) {
  atomic_fetch_or(&s_transcribe_keys, down ? 1u : 2u);
}

void muse_ui_open_transcribe(void) {
  if (s_transcribe_screen || s_transcribe_pending)
    return;
  if (muse_settings_offline_mode() != 3) {
    muse_module_llm_status_t voice;
    muse_module_llm_status(&voice);
    muse_wake_access_status_t wake;
    muse_link_wake_status(&wake);
    muse_chat_retry_status_t retry;
    muse_chat_retry_status(&retry);
    if (muse_live_active() || muse_chat_playback_active() || retry.active ||
        wake.busy || wake.needs_code || wake.needs_factor ||
        muse_memory_recorder_active() || muse_memory_local_busy() ||
        voice.state != MUSE_MODULE_LLM_READY)
      return;
    muse_mode_t mode = muse_state_mode(NULL);
    if (mode == MUSE_MODE_LISTENING || mode == MUSE_MODE_THINKING ||
        mode == MUSE_MODE_SPEAKING)
      return;
  }
  s_transcribe_pending = true;
}

static void transcribe_size(void) {
  if (!s_conversation)
    return;
  int h = s_h - 120, w = s_w - 8;
  lv_obj_set_pos(s_conversation, 4, 86);
  lv_obj_set_size(s_conversation, w, h);
  lv_obj_set_pos(s_conversation_body, 8, 30);
  lv_obj_set_size(s_conversation_body, w - 16, h - 36);
  lv_obj_set_width(s_conversation_label, w - 28);
  conversation_header_layout(false);
  lv_obj_add_flag(s_archive_footer, LV_OBJ_FLAG_HIDDEN);
  lv_obj_set_style_bg_opa(s_conversation, LV_OPA_90, 0);
  s_reader_decor_dirty = true;
  s_reader_layout_dirty = true;
  s_reader_layout_valid = false;
  s_conversation_word_seen = UINT32_MAX;
}

static void transcribe_event(lv_event_t *e) {
  transcribe_action((int)(intptr_t)lv_event_get_user_data(e));
}

static lv_obj_t *transcribe_button(lv_obj_t *parent, const char *text,
                                   int action, int x, int y, int width) {
  lv_obj_t *b = lv_button_create(parent);
  lv_obj_set_pos(b, x, y);
  lv_obj_set_size(b, width, 29);
  lv_obj_set_style_radius(b, 7, 0);
  lv_obj_set_style_pad_all(b, 0, 0);
  lv_obj_set_style_bg_color(b, lv_color_hex(0x4d3065), 0);
  lv_obj_set_style_border_width(b, 1, 0);
  lv_obj_set_style_border_color(b, lv_color_hex(0x9f7bcf), 0);
  lv_obj_set_style_opa(b, LV_OPA_50, LV_STATE_DISABLED);
  lv_obj_t *l = make_label(b, &lv_font_montserrat_14, 0xeee5ff);
  lv_label_set_text(l, text);
  lv_obj_center(l);
  lv_obj_add_event_cb(b, transcribe_event, LV_EVENT_CLICKED,
                      (void *)(intptr_t)action);
  return b;
}

static void transcribe_tools_close(void) {
  if (s_transcribe_tools) {
    lv_obj_delete(s_transcribe_tools);
    s_transcribe_tools = NULL;
  }
}

static void transcribe_show_tools(void) {
  transcribe_tools_close();
  s_transcribe_tools = lv_obj_create(s_transcribe_root);
  lv_obj_set_pos(s_transcribe_tools, 4, 25);
  lv_obj_set_size(s_transcribe_tools, s_w - 8, s_h - 29);
  lv_obj_set_style_bg_color(s_transcribe_tools, lv_color_hex(0x160e23), 0);
  lv_obj_set_style_pad_all(s_transcribe_tools, 7, 0);
  lv_obj_set_flex_flow(s_transcribe_tools, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(s_transcribe_tools, 6, 0);
  const char *titles[] = {"Back to transcript",
                          muse_settings_transcribe_english() ? "Language: English only"
                                                             : "Language: Auto + translate",
                          "Polish saved text / Local AI",
                          "Cancel AI cleanup",
                          "Formatted / AI copy",
                          "Original words",
                          "Raw English",
                          "Previous page",
                          "Next page",
                          "Older saved recording",
                          "Newer saved recording",
                          s_transcribe_audio ? "Save audio: On"
                                             : "Save audio: Off",
                          "Return to Muse"};
  const int actions[] = {4, 19, 15, 18, 17, 5, 16, 9, 10, 11, 12, 13, 0};
  for (unsigned i = 0; i < sizeof(actions)/sizeof(actions[0]); i++) {
    lv_obj_t *b = transcribe_button(s_transcribe_tools, titles[i], actions[i],
                                    0, 0, s_w - 38);
    lv_obj_set_flex_grow(b, 0);
    lv_obj_set_height(b, 32);
    if (actions[i] == 15)
      s_transcribe_polish_button = b;
    if (actions[i] == 18) {
      s_transcribe_polish_cancel = b;
      lv_obj_set_flag(b, LV_OBJ_FLAG_HIDDEN, !s_transcribe_view->polishing);
    }
    if (actions[i] != 4 && actions[i] != 0)
      lv_obj_set_state(b, LV_STATE_DISABLED,
                       s_transcribe_view->active || s_transcribe_reading ||
                           s_transcribe_wait_page ||
                           (actions[i] == 15 &&
                            (s_transcribe_view->polishing ||
                             strcmp(s_transcribe_view->purpose, "transcribe") ||
                             !s_transcribe_view->lines)));
  }
}

static void transcribe_page(unsigned page, bool play) {
  if (muse_memory_recorder_action(
          "recpage", page, play ? s_transcribe_read_view : transcribe_view())) {
    s_transcribe_wait_page = true;
    s_transcribe_next_page = page;
    s_transcribe_page_version = s_transcribe_view->page_version;
    s_transcribe_play_pending = play;
    s_transcribe_poll = esp_timer_get_time() + 1500000;
  } else
    strlcpy(s_transcribe_notice, "Module busy. Tap again shortly.",
            sizeof(s_transcribe_notice));
}

static void transcribe_clear_view(void) {
  s_transcribe_blank = true;
  s_transcribe_new_pending = false;
  s_transcribe_starting = false;
  s_transcribe_auto = false;
  s_transcribe_raw = false;
  s_transcribe_read_view = 0;
  s_transcribe_wait_page = false;
  s_transcribe_play_pending = false;
  s_transcribe_notice[0] = 0;
  s_conversation_text[0] = 0;
  s_conversation_follow = true;
  reader_select_start(LV_LABEL_TEXT_SELECTION_OFF);
  reader_select_end(LV_LABEL_TEXT_SELECTION_OFF);
  conversation_render("");
}

static void transcribe_action(int action) {
  if (!s_transcribe_screen || !s_transcribe_view)
    return;
  muse_state_poke();
  muse_recorder_view_t *v = s_transcribe_view;
  s_transcribe_notice[0] = 0;
  if (action == 14) {
    muse_memory_recorder_action("recpcancel", 0, 0);
    s_transcribe_new_pending = true;
    s_transcribe_auto = false;
    s_transcribe_play_pending = false;
    if (v->active)
      muse_memory_recorder_action("recstop", 0, 0);
    if (s_transcribe_reading)
      muse_module_llm_cancel(s_transcribe_generation);
    transcribe_tools_close();
    if (!v->active && !s_transcribe_reading)
      transcribe_clear_view();
    return;
  }
  if (action == 0) {
    s_transcribe_exit = true;
    s_transcribe_auto = false;
    s_transcribe_play_pending = false;
    if (v->active)
      muse_memory_recorder_action("recstop", 0, 0);
    if (s_transcribe_reading)
      muse_module_llm_cancel(s_transcribe_generation);
    transcribe_tools_close();
  } else if (action == 1 && !v->active && !s_transcribe_starting && !s_transcribe_reading &&
             !muse_wifi_connected()) {
    s_transcribe_original = false;
    s_transcribe_auto = false;
    s_transcribe_wait_page = false;
    s_transcribe_starting = true;
    s_transcribe_blank = true;
    strlcpy(s_transcribe_before_id, v->id, sizeof(s_transcribe_before_id));
    s_conversation_text[0] = 0;
    if (!muse_memory_recorder_action("rectrans", (s_transcribe_audio ? 1 : 0) |
                                     (muse_settings_transcribe_english() ? 2 : 0),
                                     muse_settings_module_mic_level()))
      strlcpy(s_transcribe_notice, "Microphone busy. Finish playback first.",
              sizeof(s_transcribe_notice));
    else {
      conversation_render("");
      s_conversation_follow = true;
    }
  } else if (action == 2 && v->active) {
    s_transcribe_finish_requested = true;
    muse_memory_recorder_action("recstop", 0, 0);
  } else if (action == 3 && !v->active && !v->polishing &&
             !s_transcribe_reading && !s_transcribe_blank && v->text[0]) {
    s_transcribe_original = false;
    s_transcribe_raw = false;
    s_transcribe_auto = true;
    s_transcribe_read_view = v->has_polished ? 4 : 3;
    transcribe_page(0, true);
  } else if (action == 4) {
    if (s_transcribe_tools)
      transcribe_tools_close();
    else
      transcribe_show_tools();
  } else if (action == 5 && !v->active && !s_transcribe_reading) {
    s_transcribe_blank = false;
    s_transcribe_raw = false;
    s_transcribe_original = !s_transcribe_original;
    transcribe_page(0, false);
    transcribe_tools_close();
  } else if (action == 7) {
    s_transcribe_auto = false;
    s_transcribe_play_pending = false;
    if (s_transcribe_reading)
      muse_module_llm_cancel(s_transcribe_generation);
  } else if (action == 8 && !v->active && !v->polishing) {
    s_transcribe_auto = true;
    if (!s_transcribe_read_view)
      s_transcribe_read_view = v->has_polished ? 4 : 3;
    s_transcribe_play_pending = true;
    s_transcribe_original = false;
    if (s_transcribe_reading) {
      muse_module_llm_cancel(s_transcribe_generation);
      s_transcribe_next_page = 0;
    } else
      transcribe_page(0, true);
  } else if (action == 9 && !v->active && !s_transcribe_reading && v->page)
    transcribe_page(v->page - 1, false);
  else if (action == 10 && !v->active && !s_transcribe_reading &&
           v->page + 1 < v->pages)
    transcribe_page(v->page + 1, false);
  else if ((action == 11 || action == 12) && !v->active &&
           !s_transcribe_reading) {
    s_transcribe_blank = false;
    s_transcribe_original = false;
    muse_memory_recorder_action(action == 11 ? "recprev" : "recnext", 0, 0);
  } else if (action == 13 && !v->active && !s_transcribe_reading) {
    s_transcribe_audio = !s_transcribe_audio;
    transcribe_show_tools();
    return;
  } else if (action == 19 && !v->active && !s_transcribe_reading && !v->polishing) {
    muse_settings_set_transcribe_english(!muse_settings_transcribe_english());
    transcribe_show_tools();
    return;
  }
  if (action == 15 && !v->active && !s_transcribe_reading && !v->polishing &&
      !strcmp(v->purpose, "transcribe") && v->lines) {
    s_transcribe_original = false;
    s_transcribe_raw = false;
    s_transcribe_blank = false;
    if (!muse_memory_recorder_action("recpolish", 0, 0))
      strlcpy(s_transcribe_notice, "Module busy. Tap Polish again shortly.",
              sizeof(s_transcribe_notice));
    transcribe_tools_close();
    transcribe_page(0, false);
  } else if (action == 18) {
    muse_memory_recorder_action("recpcancel", 0, 0);
    transcribe_tools_close();
  } else if ((action == 16 || action == 17) && !v->active &&
             !s_transcribe_reading) {
    s_transcribe_original = false;
    s_transcribe_raw = action == 16;
    s_transcribe_blank = false;
    transcribe_page(0, false);
    transcribe_tools_close();
  }
  if (action >= 9 && action <= 12)
    transcribe_tools_close();
}

static bool transcribe_playback_tick(void) {
  if (!s_transcribe_screen)
    return false;
#if LV_USE_SNAPSHOT
  int action = s_playback_test_action;
  if (action == 0) {
    s_playback_test_action = -1;
    muse_module_llm_status_t status;
    muse_module_llm_status(&status);
    printf("@transcribe "
           "{\"active\":true,\"wifi_connected\":%s,\"recording\":%s,"
           "\"reading\":%s,\"waiting_page\":%s,\"original\":%s,\"page\":%u,"
           "\"pages\":%u,\"chars\":%u,\"word_active\":%s,\"word_start\":%u,"
           "\"word_end\":%u,\"highlight\":%s,\"paused\":%s,\"saved_mode\":%d,"
           "\"polishing\":%s,\"polish_state\":\"%s\",\"polish_done\":%u,"
           "\"polish_total\":%u,\"copy_kind\":\"%s\",\"cue\":\"%s\",\"can_"
           "speak\":%s,\"capture_fresh\":%s}\n",
           muse_wifi_connected() ? "true" : "false",
           s_transcribe_view->active ? "true" : "false",
           s_transcribe_reading ? "true" : "false",
           s_transcribe_wait_page ? "true" : "false",
           s_transcribe_original ? "true" : "false", s_transcribe_view->page,
           s_transcribe_view->pages, (unsigned)strlen(s_conversation_text),
           status.word_active ? "true" : "false", status.word_start,
           status.word_end,
           s_reader_selection_start != LV_LABEL_TEXT_SELECTION_OFF &&
                   s_reader_selection_end > s_reader_selection_start
               ? "true"
               : "false",
           status.paused ? "true" : "false", muse_settings_offline_mode(),
           s_transcribe_view->polishing ? "true" : "false",
           s_transcribe_view->polish_state, s_transcribe_view->polish_done,
           s_transcribe_view->polish_total, s_transcribe_view->copy_kind,
           muse_transcribe_cue_name(s_transcribe_cue_state),
           s_transcribe_cue_state == MUSE_CUE_LISTENING ? "true" : "false",
           s_transcribe_fresh ? "true" : "false");
    fflush(stdout);
  }
  if (action == 87) {
    s_playback_test_action = -1;
    transcribe_header_tap();
  } else if (action == 83) {
    s_playback_test_action = -1;
    transcribe_action(15);
  } else if (action == 84) {
    s_playback_test_action = -1;
    transcribe_action(18);
  } else if (action == 81) {
    s_playback_test_action = -1;
    transcribe_action(14);
  } else if (action == 82) {
    s_playback_test_action = -1;
    transcribe_action(11);
  } else if (action == 80) {
    s_playback_test_action = -1;
    transcribe_action(12);
  } else if (action == 88) {
    s_playback_test_action = -1;
    transcribe_action(19);
  } else if (action >= 71 && action <= 79) {
    s_playback_test_action = -1;
    transcribe_action(action == 71   ? 1
                      : action == 72 ? 2
                      : action == 73 ? 3
                      : action == 74 ? 7
                      : action == 75 ? 8
                      : action == 76 ? 0
                      : action == 77 ? 4
                      : action == 78 ? 5
                                     : 9);
  } else if (action == 1) {
    s_playback_test_action = -1;
    playback_pause_clicked(NULL);
  }
#endif
  muse_module_llm_status_t st;
  muse_module_llm_status(&st);
  bool reading = s_transcribe_reading;
  lv_obj_set_flag(s_transcribe_bar, LV_OBJ_FLAG_HIDDEN, reading);
  lv_obj_set_flag(s_stop_button, LV_OBJ_FLAG_HIDDEN, !reading);
  lv_obj_set_flag(s_pause_button, LV_OBJ_FLAG_HIDDEN, !reading);
  lv_obj_set_flag(s_restart_button, LV_OBJ_FLAG_HIDDEN, !reading);
  lv_obj_set_state(s_stop_button, LV_STATE_DISABLED,
                   st.state == MUSE_MODULE_LLM_CANCELLING);
  lv_obj_set_state(s_restart_button, LV_STATE_DISABLED,
                   st.state == MUSE_MODULE_LLM_CANCELLING);
  lv_obj_set_state(s_pause_button, LV_STATE_DISABLED,
                   st.pause_requested != st.paused ||
                       st.state == MUSE_MODULE_LLM_CANCELLING);
  const char *text = st.pause_requested != st.paused
                         ? (st.pause_requested ? "Pausing..." : "Resuming...")
                     : st.paused ? LV_SYMBOL_PLAY " Resume"
                                 : LV_SYMBOL_PAUSE " Pause";
  if (strcmp(lv_label_get_text(s_pause_label), text))
    lv_label_set_text(s_pause_label, text);
  muse_module_llm_set_playback_volume(
      muse_settings_speaker_on() ? muse_settings_volume() : 0);
  return true;
}

static void transcribe_tick(void) {
  if (s_transcribe_pending && s_conversation && s_pause_button) {
    if (!s_transcribe_view)
      s_transcribe_view =
          heap_caps_calloc(1, sizeof(*s_transcribe_view), MUSE_BIG_CAPS);
    if (!s_transcribe_view)
      return;
    s_transcribe_pending = false;
    s_transcribe_screen = true;
    s_transcribe_exit = false;
    s_transcribe_original = false;
    s_transcribe_reading = false;
    s_transcribe_auto = false;
    s_transcribe_wait_page = false;
    s_transcribe_notice[0] = 0;
    s_transcribe_saved_size = s_conversation_size_mode;
    muse_settings_set_offline_mode(3);
    muse_state_poke();
    muse_wifi_apply();
    muse_settings_ui_transcribe_handoff();
    muse_story_clear();
    library_close();
    s_archive_visible = false;
    s_conversation_preview = false;
    s_conversation_follow = true;
    s_conversation_size_mode = 2;
    for (unsigned i = 0; i < 5; i++)
      archive_row_visible(i, false);
    lv_obj_remove_flag(s_conversation_label, LV_OBJ_FLAG_HIDDEN);
    if (s_reader_spacer)
      lv_obj_remove_flag(s_reader_spacer, LV_OBJ_FLAG_HIDDEN);
    if (s_tv)
      lv_tileview_set_tile(s_tv, s_face, LV_ANIM_OFF);
    s_transcribe_root = lv_obj_create(lv_screen_active());
    lv_obj_remove_style_all(s_transcribe_root);
    lv_obj_set_size(s_transcribe_root, s_w, s_h);
    lv_obj_remove_flag(s_transcribe_root, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(s_transcribe_root, lv_color_hex(0x100b1b), 0);
    lv_obj_set_style_bg_opa(s_transcribe_root, LV_OPA_COVER, 0);
    transcribe_button(s_transcribe_root, LV_SYMBOL_LEFT " Muse", 0, 4, 2, 64);
    transcribe_button(s_transcribe_root, "New", 14, s_w - 48, 2, 44);
    lv_obj_t *title =
        make_label(s_transcribe_root, &lv_font_montserrat_16, 0xcbb0ff);
    lv_label_set_text(title, "Offline transcribe");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 7);
    transcribe_cue_build();
    conversation_set_dismissed(false);
    lv_obj_set_parent(s_conversation, s_transcribe_root);
    transcribe_size();
    s_transcribe_bar = lv_obj_create(s_transcribe_root);
    lv_obj_remove_style_all(s_transcribe_bar);
    lv_obj_set_pos(s_transcribe_bar, 4, s_h - 32);
    lv_obj_set_size(s_transcribe_bar, s_w - 8, 30);
    int width = (s_w - 26) / 4;
    s_transcribe_record = transcribe_button(
        s_transcribe_bar, LV_SYMBOL_BULLET " Record", 1, 0, 0, width);
    s_transcribe_save =
        transcribe_button(s_transcribe_bar, "Save", 2, width + 6, 0, width);
    s_transcribe_play = transcribe_button(
        s_transcribe_bar, LV_SYMBOL_PLAY " Read", 3, 2 * (width + 6), 0, width);
    transcribe_button(s_transcribe_bar, LV_SYMBOL_LIST " Tools", 4,
                      3 * (width + 6), 0, width);
    lv_obj_t *transport[] = {s_stop_button, s_pause_button, s_restart_button};
    for (unsigned i = 0; i < 3; i++) {
      lv_obj_set_parent(transport[i], s_transcribe_root);
      lv_obj_add_flag(transport[i], LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_t *hide[] = {s_live_button, s_updates_button, s_retry_button,
                        s_cancel_wait_button, s_settings_shortcut};
    for (unsigned i = 0; i < 5; i++)
      if (hide[i])
        lv_obj_add_flag(hide[i], LV_OBJ_FLAG_HIDDEN);
    transcribe_clear_view();
    muse_memory_recorder_action("recpage", 0, 0);
    s_transcribe_poll = esp_timer_get_time() + 1500000;
  }
  if (!s_transcribe_screen)
    return;
  muse_memory_recorder_copy(s_transcribe_view);
  muse_recorder_view_t *v = s_transcribe_view;
  if (s_transcribe_tools) {
    lv_obj_set_state(s_transcribe_polish_button, LV_STATE_DISABLED,
                     v->active || v->polishing || s_transcribe_reading ||
                         strcmp(v->purpose, "transcribe") || !v->lines);
    lv_obj_set_flag(s_transcribe_polish_cancel, LV_OBJ_FLAG_HIDDEN,
                    !v->polishing);
  }
  if (s_transcribe_starting && v->capture_live && v->active &&
      strcmp(v->id, s_transcribe_before_id) &&
      !strcmp(v->purpose, "transcribe")) {
    s_transcribe_starting = false;
    s_transcribe_blank = false;
    s_conversation_text[0] = 0;
  }
  if (s_transcribe_new_pending && !v->active && !s_transcribe_reading)
    transcribe_clear_view();
  unsigned keys = atomic_exchange(&s_transcribe_keys, 0);
  if (keys & 1)
    transcribe_action(1);
  if (keys & 2)
    transcribe_action(2);
  if (s_transcribe_reading) {
    muse_module_llm_playback_t p =
        muse_module_llm_playback(s_transcribe_generation);
    if (p == MUSE_MODULE_LLM_PLAYBACK_DONE ||
        p == MUSE_MODULE_LLM_PLAYBACK_CANCELLED ||
        p == MUSE_MODULE_LLM_PLAYBACK_FAILED) {
      s_transcribe_reading = false;
      if (s_transcribe_play_pending)
        transcribe_page(0, true);
      else if (p == MUSE_MODULE_LLM_PLAYBACK_DONE && s_transcribe_auto &&
               v->page + 1 < v->pages)
        transcribe_page(v->page + 1, true);
      else {
        s_transcribe_auto = false;
        if (p == MUSE_MODULE_LLM_PLAYBACK_FAILED)
          strlcpy(s_transcribe_notice,
                  "Piper stopped. Saved text is safe; tap Read to retry.",
                  sizeof(s_transcribe_notice));
      }
    }
  }
  if (s_transcribe_exit && !v->active && !s_transcribe_reading) {
    transcribe_tools_close();
    muse_memory_recorder_action("recpcancel", 0, 0);
    lv_obj_set_parent(s_conversation, s_face ? s_face : lv_screen_active());
    lv_obj_t *transport[] = {s_stop_button, s_pause_button, s_restart_button};
    for (unsigned i = 0; i < 3; i++) {
      lv_obj_set_parent(transport[i], lv_screen_active());
      lv_obj_add_flag(transport[i], LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_delete(s_transcribe_root);
    s_transcribe_root = NULL;
    s_transcribe_screen = false;
    muse_settings_set_offline_mode(0);
    muse_wifi_apply();
    muse_state_poke();
    s_conversation_version = UINT32_MAX;
    s_conversation_size_mode = s_transcribe_saved_size;
    s_conversation_preview = false;
    conversation_size();
    return;
  }
  if (s_transcribe_wait_page && v->page_version > s_transcribe_page_version &&
      v->page == s_transcribe_next_page) {
    s_transcribe_wait_page = false;
    if (s_transcribe_play_pending && !v->active && v->text[0] &&
        !s_transcribe_exit) {
      s_transcribe_play_pending = false;
      s_transcribe_generation++;
      s_transcribe_reading =
          muse_module_llm_speak(s_transcribe_generation, v->text,
                                muse_settings_volume()) == ESP_OK;
      if (!s_transcribe_reading) {
        s_transcribe_auto = false;
        strlcpy(s_transcribe_notice, "Speaker busy. Tap Read to retry.",
                sizeof(s_transcribe_notice));
      }
    }
  }
  if (!s_transcribe_reading && esp_timer_get_time() > s_transcribe_poll) {
    s_transcribe_poll = esp_timer_get_time() + (v->active ? 500000 : 1500000);
    muse_memory_recorder_action(
        s_transcribe_wait_page ? "recpage"
        : v->active            ? "reclive"
                               : "recpage",
        s_transcribe_wait_page ? s_transcribe_next_page : v->page,
        s_transcribe_wait_page && s_transcribe_play_pending
            ? s_transcribe_read_view
            : transcribe_view());
  }
  if (!s_transcribe_blank && !s_transcribe_starting &&
      !s_transcribe_wait_page && v->text[0] &&
      strcmp(s_conversation_text, v->text)) {
    strlcpy(s_conversation_text, v->text, MUSE_CONVERSATION_CAP);
    conversation_render(s_conversation_text);
    if (v->active && s_conversation_follow) {
      lv_obj_update_layout(s_conversation_body);
      lv_obj_scroll_to_y(s_conversation_body, LV_COORD_MAX, LV_ANIM_OFF);
    }
  }
  char status[96];
  muse_module_llm_status_t st;
  muse_module_llm_status(&st);
  if (s_transcribe_notice[0])
    strlcpy(status, s_transcribe_notice, sizeof(status));
  else if (s_transcribe_new_pending)
    strlcpy(status, "Saving before the new session...", sizeof(status));
  else if (s_transcribe_exit)
    strlcpy(status, "Saving final words before returning...", sizeof(status));
  else if (muse_wifi_connected())
    strlcpy(status, "Pausing Wi-Fi safely...", sizeof(status));
  else if (st.state != MUSE_MODULE_LLM_READY && !v->active &&
           !s_transcribe_reading)
    strlcpy(status, "Waiting for powered Module LLM...", sizeof(status));
  else if (s_transcribe_reading)
    snprintf(status, sizeof(status), "%s / Piper / page %u of %u",
             st.paused ? "Paused" : "Reading", v->page + 1, v->pages);
  else if (v->active) {
    if (!strcmp(v->state, "starting"))
      strlcpy(status, "Starting microphone...", sizeof(status));
    else if (!strcmp(v->state, "saving"))
      strlcpy(status, "Finishing the last words...", sizeof(status));
    else if (v->decoding || v->queued)
      snprintf(status, sizeof(status), "%s / decoding %u / %u saved",
               v->capture_live ? "Mic on" : "Mic check", v->queued + 1,
               v->lines);
    else
      snprintf(status, sizeof(status), "%s / %s / %u:%02u",
               v->capture_live ? "Mic on" : "Mic check",
               v->language[0] ? v->language : "Auto language", v->seconds / 60,
               v->seconds % 60);
  } else if (s_transcribe_blank)
    strlcpy(status, "Ready / Tap Record / No internet", sizeof(status));
  else if (v->polishing)
    snprintf(status, sizeof(status), "Local AI / section %u of %u",
             LV_MIN(v->polish_done + 1, LV_MAX(1, v->polish_total)),
             LV_MAX(1, v->polish_total));
  else if (!strcmp(v->polish_state, "done"))
    snprintf(status, sizeof(status), "AI ready / %u edits kept / %u unchanged",
             v->polish_total - LV_MIN(v->polish_total, v->polish_rejected),
             v->polish_rejected);
  else if (!strcmp(v->polish_state, "deferred"))
    strlcpy(status, "AI paused / Tools > Polish to continue", sizeof(status));
  else if (!strcmp(v->polish_state, "error") ||
           !strcmp(v->polish_state, "too_large"))
    strlcpy(status, "AI unavailable / formatted text safe", sizeof(status));
  else if (!strcmp(v->state, "error") || !strcmp(v->state, "interrupted"))
    strlcpy(status, v->note, sizeof(status));
  else
    snprintf(status, sizeof(status), "%s / %s / saved locally",
             v->language[0] ? v->language : "Auto language",
             s_transcribe_original ? "Original" : "English");
  transcribe_cue_update(v, &st, status);
  char title[48];
  snprintf(title, sizeof(title), "%s %u/%u",
           s_transcribe_original               ? "Original"
           : s_transcribe_raw                  ? "Raw"
           : !strcmp(v->copy_kind, "polished") ? "AI copy"
                                               : "English",
           s_transcribe_blank ? 1 : v->page + 1,
           s_transcribe_blank ? 1
           : v->pages         ? v->pages
                              : 1);
  if (strcmp(lv_label_get_text(s_conversation_title), title))
    lv_label_set_text(s_conversation_title, title);
  lv_obj_set_state(s_transcribe_record, LV_STATE_DISABLED,
                   v->active || s_transcribe_starting || s_transcribe_reading || s_transcribe_exit ||
                       muse_wifi_connected() ||
                       st.state != MUSE_MODULE_LLM_READY);
  lv_obj_set_state(s_transcribe_save, LV_STATE_DISABLED,
                   !v->active || !strcmp(v->state, "saving") ||
                       s_transcribe_exit);
  lv_obj_set_state(s_transcribe_play, LV_STATE_DISABLED,
                   v->active || v->polishing || s_transcribe_reading ||
                       s_transcribe_blank || !v->text[0] || s_transcribe_exit ||
                       s_transcribe_wait_page ||
                       st.state != MUSE_MODULE_LLM_READY);
}
