/* SPDX-License-Identifier: Apache-2.0
 * This controls presentation only; it never changes playback or Follow
 * settings.
 */
static lv_obj_t *s_conversation_close_button, *s_conversation_restore_button;
static lv_obj_t *s_conversation_caption[5];
static uint32_t s_caption_line_version = UINT32_MAX;
static size_t s_caption_line_start, s_caption_line_end;
EXT_RAM_BSS_ATTR static char s_caption_raw[385], s_caption_plain[1153];
EXT_RAM_BSS_ATTR static uint16_t s_caption_positions[385];
static char s_caption_line[385];
static void conversation_size(void);
static int32_t conversation_caption_width(const char *text, size_t bytes) {
  lv_text_attributes_t attributes = {0};
  return lv_text_get_width(text, bytes, &lv_font_montserrat_14, &attributes);
}

/* One readable line, without a panel. The four dark text copies form a thin
 * outline over either bright or dark artwork. No background rectangle is drawn.
 * Its phrase window follows real playback word offsets, including a pause. */
static void conversation_caption_tick(const char *fallback) {
  if (!s_conversation_caption[4]) return;
  bool show = s_conversation_dismissed && !s_transcribe_screen &&
              !s_archive_visible && !muse_live_active();
  for (unsigned i = 0; i < 5; i++)
    lv_obj_set_flag(s_conversation_caption[i], LV_OBJ_FLAG_HIDDEN, !show);
  if (!show) return;
  muse_module_llm_status_t status; muse_module_llm_status(&status);
  size_t begin = 0, end = 0;
  bool mapped = (status.word_active || (status.paused && status.word_end > status.word_start)) &&
      muse_conversation_word_position(s_conversation_version, status.word_start,
                                     status.word_end, &begin, &end);
  bool changed = false;
  if (mapped && (s_caption_line_version != s_conversation_version ||
                 begin < s_caption_line_start || end > s_caption_line_end)) {
    s_caption_line_version = s_conversation_version;
    s_caption_line_start = begin;
    const char *source = s_conversation_text + begin;
    size_t n = strcspn(source, "\r\n");
    if (n >= sizeof(s_caption_raw)) n = sizeof(s_caption_raw) - 1;
    while (n && ((unsigned char)source[n] & 0xc0) == 0x80) n--;
    memcpy(s_caption_raw, source, n); s_caption_raw[n] = 0;
    if (!muse_rich_render(s_caption_raw, s_caption_plain, sizeof(s_caption_plain),
                          s_caption_positions, 385)) {
      strlcpy(s_caption_plain, s_caption_raw, sizeof(s_caption_plain));
      unsigned chars = 0;
      for (size_t i = 0; i <= n; i++) {
        s_caption_positions[i] = chars;
        if (i < n && ((unsigned char)s_caption_raw[i] & 0xc0) != 0x80) chars++;
      }
    }
    size_t fit = 0, space = 0, chars = 0, chosen_chars = 0;
    while (s_caption_plain[fit]) {
      size_t bytes = 1;
      muse_reader_decode(s_caption_plain + fit, strlen(s_caption_plain + fit), &bytes);
      if (conversation_caption_width(s_caption_plain, fit + bytes) > s_w - 16) break;
      if (s_caption_plain[fit] == ' ') { space = fit; chosen_chars = chars; }
      fit += bytes; chars++;
    }
    if (s_caption_plain[fit] && space) { fit = space; chars = chosen_chars; }
    if (fit >= sizeof(s_caption_line)) fit = sizeof(s_caption_line) - 1;
    memcpy(s_caption_line, s_caption_plain, fit); s_caption_line[fit] = 0;
    size_t raw_end = 0;
    while (raw_end < n && s_caption_positions[raw_end] < chars) raw_end++;
    s_caption_line_end = begin + raw_end;
    changed = true;
  } else if (!mapped) {
    char line[sizeof(s_caption_line)];
    strlcpy(line, fallback ? fallback : "", sizeof(line));
    for (char *p = line; *p; p++) if (*p == '\n' || *p == '\r' || *p == '\t') *p = ' ';
    if (strcmp(s_caption_line, line)) {
      strlcpy(s_caption_line, line, sizeof(s_caption_line)); changed = true;
    }
    s_caption_line_version = UINT32_MAX;
  }
  static const int dx[] = {-1, 1, 0, 0, 0}, dy[] = {0, 0, -1, 1, 0};
  int y = s_h - (s_transport_visible ? 53 : 27);
  for (unsigned i = 0; i < 5; i++) {
    lv_obj_set_pos(s_conversation_caption[i], 8 + dx[i], y + dy[i]);
    if (changed || strcmp(lv_label_get_text(s_conversation_caption[i]), s_caption_line))
      lv_label_set_text(s_conversation_caption[i], s_caption_line);
  }
}

static bool conversation_can_dismiss(void) {
  return !s_transcribe_screen && !s_archive_visible && !muse_live_active();
}

static void conversation_header_layout(bool close) {
  int w = lv_obj_get_width(s_conversation);
  lv_obj_set_width(s_conversation_header, w - (close ? 150 : 142));
  lv_obj_set_pos(s_conversation_follow_button, w - (close ? 150 : 142), 2);
  lv_obj_set_width(s_conversation_follow_button, 74);
  lv_obj_set_x(s_conversation_latest_button, w - (close ? 74 : 66));
  lv_obj_set_width(s_conversation_latest_button, close ? 44 : 66);
  if (s_conversation_close_button) {
    lv_obj_set_pos(s_conversation_close_button, w - 28, 1);
    lv_obj_set_flag(s_conversation_close_button, LV_OBJ_FLAG_HIDDEN, !close);
  }
}

static void conversation_set_dismissed(bool hidden) {
  if (hidden && !conversation_can_dismiss())
    return;
  if (s_conversation_dismissed == hidden && s_conversation &&
      lv_obj_has_flag(s_conversation, LV_OBJ_FLAG_HIDDEN) == hidden)
    return;
  s_conversation_dismissed = hidden;
  s_caption_line_version = UINT32_MAX;
  s_caption_line_end = 0;
  if (s_conversation)
    lv_obj_set_flag(s_conversation, LV_OBJ_FLAG_HIDDEN, hidden);
  if (!hidden) {
    s_conversation_version = UINT32_MAX;
    s_conversation_word_seen = UINT32_MAX;
    s_reader_layout_dirty = true;
    s_reader_decor_dirty = true;
    s_reader_layout_valid = false;
    if (s_conversation)
      conversation_size();
  }
}

static void conversation_visibility_click(lv_event_t *e) {
  muse_state_poke();
  conversation_set_dismissed((intptr_t)lv_event_get_user_data(e) != 0);
}

static void conversation_visibility_tick(void) {
  if (!s_conversation)
    return;
  if (!conversation_can_dismiss() && s_conversation_dismissed)
    conversation_set_dismissed(false);
  bool closed = s_conversation_dismissed;
  lv_obj_set_flag(s_conversation, LV_OBJ_FLAG_HIDDEN, closed);
  bool close = conversation_can_dismiss();
  if (s_conversation_close_button &&
      lv_obj_has_flag(s_conversation_close_button, LV_OBJ_FLAG_HIDDEN) == close)
    conversation_header_layout(close);
  if (s_conversation_restore_button) {
    lv_obj_set_flag(s_conversation_restore_button, LV_OBJ_FLAG_HIDDEN,
                    !closed || !close);
    lv_obj_set_pos(s_conversation_restore_button, s_w - 72, 46);
  }
  if (s_story_caption)
    lv_obj_set_flag(s_story_caption, LV_OBJ_FLAG_HIDDEN,
                    closed || !s_story_pixels || muse_live_active());
  static int previous = -1, previous_transport = -1;
  if (s_story_image && (previous != (int)closed ||
                        previous_transport != (int)s_transport_visible)) {
    previous = closed;
    previous_transport = s_transport_visible;
    int scale = 256;
    if (closed) {
      int available =
          s_h - 44 - (s_transport_visible ? MUSE_TRANSPORT_RESERVED_PX : 6);
      scale = LV_MIN(256, LV_MIN((s_w - 8) * 256 / MUSE_STORY_WIDTH,
                                 available * 256 / MUSE_STORY_HEIGHT));
    }
    lv_image_set_pivot(s_story_image, 0, 0);
    lv_image_set_scale(s_story_image, scale);
    lv_obj_set_pos(s_story_image,
                   closed ? (s_w - MUSE_STORY_WIDTH * scale / 256) / 2 : 0,
                   closed ? 44 : 42);
  }
}

static void conversation_visibility_build(lv_obj_t *face) {
  s_conversation_close_button = lv_button_create(s_conversation);
  lv_obj_remove_style_all(s_conversation_close_button);
  lv_obj_set_size(s_conversation_close_button, 26, 26);
  lv_obj_set_style_radius(s_conversation_close_button, 8, 0);
  lv_obj_set_style_bg_color(s_conversation_close_button, lv_color_hex(0x39264e),
                            0);
  lv_obj_set_style_bg_opa(s_conversation_close_button, LV_OPA_80, 0);
  lv_obj_t *x =
      make_label(s_conversation_close_button, &lv_font_montserrat_14, 0xe9d9ff);
  lv_label_set_text(x, LV_SYMBOL_CLOSE);
  lv_obj_center(x);
  lv_obj_add_event_cb(s_conversation_close_button,
                      conversation_visibility_click, LV_EVENT_CLICKED,
                      (void *)1);
  s_conversation_restore_button = lv_button_create(face);
  lv_obj_remove_style_all(s_conversation_restore_button);
  lv_obj_set_size(s_conversation_restore_button, 64, 27);
  lv_obj_set_style_radius(s_conversation_restore_button, 10, 0);
  lv_obj_set_style_bg_color(s_conversation_restore_button,
                            lv_color_hex(0x251a38), 0);
  lv_obj_set_style_bg_opa(s_conversation_restore_button, LV_OPA_90, 0);
  lv_obj_set_style_border_width(s_conversation_restore_button, 1, 0);
  lv_obj_set_style_border_color(s_conversation_restore_button,
                                lv_color_hex(0xb792e8), 0);
  lv_obj_t *text = make_label(s_conversation_restore_button,
                              &lv_font_montserrat_14, 0xf1e7ff);
  lv_label_set_text(text, LV_SYMBOL_LIST " Text");
  lv_obj_center(text);
  lv_obj_add_flag(s_conversation_restore_button, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_event_cb(s_conversation_restore_button,
                      conversation_visibility_click, LV_EVENT_CLICKED, NULL);
  for (unsigned i = 0; i < 5; i++) {
    s_conversation_caption[i] = make_label(face, &lv_font_montserrat_14,
                                          i == 4 ? 0xf9f3ff : 0x080511);
    lv_obj_set_size(s_conversation_caption[i], s_w - 16, 19);
    lv_obj_set_style_text_align(s_conversation_caption[i], LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_bg_opa(s_conversation_caption[i], LV_OPA_TRANSP, 0);
    lv_label_set_long_mode(s_conversation_caption[i], LV_LABEL_LONG_MODE_DOTS);
    lv_obj_add_flag(s_conversation_caption[i], LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(s_conversation_caption[i], LV_OBJ_FLAG_CLICKABLE);
  }
}
