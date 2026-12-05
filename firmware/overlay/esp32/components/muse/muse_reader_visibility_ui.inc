/* SPDX-License-Identifier: Apache-2.0
 * This controls presentation only; it never changes playback or Follow
 * settings.
 */
static lv_obj_t *s_conversation_close_button, *s_conversation_restore_button;
static void conversation_size(void);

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
}
