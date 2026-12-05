/* SPDX-License-Identifier: Apache-2.0 */
/* Included after the shared settings navigation/building blocks. */
LV_FONT_DECLARE(muse_reader_bold_font);
static lv_font_t s_update_font;
static lv_obj_t *s_update_listen_button;
static lv_obj_t *update_note(lv_obj_t *list, const char *text) {
  lv_obj_t *l = note(list, text);
  lv_label_set_text(l, text);
  return l;
}
static lv_obj_t *s_update_options, *s_update_options_button;
static bool s_update_options_on;
static void update_options(lv_event_t *e) {
  (void)e;
  s_update_options_on = !s_update_options_on;
  lv_obj_set_flag(s_update_options, LV_OBJ_FLAG_HIDDEN, !s_update_options_on);
  lv_obj_set_flag(s_updates_items, LV_OBJ_FLAG_HIDDEN, s_update_options_on);
  lv_label_set_text(lv_obj_get_child(s_update_options_button, 0),
                    s_update_options_on ? LV_SYMBOL_LIST : LV_SYMBOL_SETTINGS);
  lv_obj_scroll_to_y(lv_obj_get_user_data(s_updates_page), 0, LV_ANIM_OFF);
}
static void build_updates(lv_obj_t *tile);
static const page_t UPDATES = {&s_updates_page, build_updates};
static void updates_refresh(void);
static void update_choice(lv_event_t *e) {
  lv_obj_t *obj = lv_event_get_target(e);
  unsigned n = (unsigned)(uintptr_t)lv_event_get_user_data(e);
  muse_notifications_config((int)n, lv_obj_has_state(obj, LV_STATE_CHECKED));
}
static bool update_selected(void) {
  muse_notifications_copy(&s_updates_view);
  return s_update_slot < MUSE_NOTIFY_COUNT &&
         !strcmp(s_updates_view.items[s_update_slot].key, s_update_key);
}
static void update_listen(lv_event_t *e) {
  (void)e;
  if (update_selected())
    muse_notifications_speak(s_update_slot);
}
static void update_stop(lv_event_t *e) {
  (void)e;
  muse_notifications_stop();
}
static void update_read(lv_event_t *e) {
  (void)e;
  if (update_selected())
    muse_notifications_read(s_update_slot);
}
static void update_remove(lv_event_t *e) {
  (void)e;
  if (update_selected())
    muse_notifications_delete(s_update_slot);
  lv_obj_t *old = s_updates_detail;
  show(s_updates_page);
  drop(old);
  updates_refresh();
}
static void update_clear(lv_event_t *e) {
  (void)e;
  muse_notifications_clear_read();
  updates_refresh();
}
static void update_open(lv_event_t *e) {
  s_update_slot = (unsigned)(uintptr_t)lv_event_get_user_data(e);
  muse_notifications_copy(&s_updates_view);
  strcpy(s_update_key, s_updates_view.items[s_update_slot].key);
  if (s_updates_detail) {
    lv_obj_t *old = s_updates_detail;
    s_updates_detail = NULL;
    drop(old);
  }
  lv_obj_t *list;
  s_updates_detail = page(s_tile, "MUSE UPDATE", true, &list);
  s_update_detail_note = update_note(list, "Saved on this device");
  lv_obj_t *controls = column(list);
  lv_obj_set_flex_flow(controls, LV_FLEX_FLOW_ROW_WRAP);
  lv_obj_t *b = button(controls, LV_SYMBOL_PLAY " Listen", COLOR_ACCENT,
                       update_listen, NULL);
  s_update_listen_button = b;
  lv_obj_set_width(b, lv_pct(48));
  b = button(controls, LV_SYMBOL_STOP " Stop", COLOR_DIM, update_stop, NULL);
  lv_obj_set_width(b, lv_pct(48));
  b = button(controls, "Mark read", COLOR_OK, update_read, NULL);
  lv_obj_set_width(b, lv_pct(48));
  b = button(controls, LV_SYMBOL_TRASH " Delete", COLOR_DANGER, update_remove,
             NULL);
  lv_obj_set_width(b, lv_pct(48));
  for (unsigned i = 0; i < lv_obj_get_child_count(controls); i++)
    lv_obj_set_style_text_font(
        lv_obj_get_child(lv_obj_get_child(controls, i), 0),
        &lv_font_montserrat_14, 0);
  s_update_font = lv_font_montserrat_14;
  s_update_font.fallback = &muse_reader_bold_font;
  s_update_body = label(list, &s_update_font, COLOR_TEXT, "");
  lv_obj_set_width(s_update_body, lv_pct(100));
  lv_label_set_long_mode(s_update_body, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_text_line_space(s_update_body, 5, 0);
  s_update_detail_version = UINT32_MAX;
  show(s_updates_detail);
}
static void updates_refresh(void) {
  muse_notifications_copy(&s_updates_view);
  if (!s_updates_page)
    return;
  set_text(s_updates_status, s_updates_view.status);
  char meta[96];
  snprintf(meta, sizeof(meta), "%u unread / %u saved%s", s_updates_view.unread,
           s_updates_view.count,
           s_updates_view.storage_pending ? " / archive syncing" : "");
  set_text(s_updates_count, meta);
  if (s_updates_view.write_errors || !s_updates_view.durable)
    set_text(
        s_updates_warning,
        "Storage needs attention. Keep power on; updates remain in memory.");
  else if (s_updates_view.overwritten) {
    snprintf(meta, sizeof(meta),
             "Inbox holds the latest 8; %lu older unread replaced.",
             (unsigned long)s_updates_view.overwritten);
    set_text(s_updates_warning, meta);
  } else
    set_text(
        s_updates_warning,
        "Saved previews survive restart. Full text is archived on the Module.");
  lv_obj_set_flag(s_updates_warning, LV_OBJ_FLAG_HIDDEN,
                  !s_updates_view.write_errors && s_updates_view.durable &&
                      !s_updates_view.overwritten);
  if (s_updates_drawn == s_updates_view.version)
    return;
  s_updates_drawn = s_updates_view.version;
  int32_t scroll = lv_obj_get_scroll_y(s_updates_items);
  lv_obj_clean(s_updates_items);
  bool shown[MUSE_NOTIFY_COUNT] = {0};
  for (unsigned n = 0; n < s_updates_view.count; n++) {
    int at = -1;
    for (unsigned i = 0; i < MUSE_NOTIFY_COUNT; i++)
      if (!shown[i] && s_updates_view.items[i].id[0] &&
          (at < 0 ||
           s_updates_view.items[i].serial > s_updates_view.items[at].serial))
        at = (int)i;
    if (at < 0)
      break;
    shown[at] = true;
    const muse_notification_item_t *item = &s_updates_view.items[at];
    lv_obj_t *c = card(s_updates_items, true);
    lv_obj_set_height(c, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_ver(c, 12, 0);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_START);
    char title[72];
    if (item->received >= 1735689600u) {
      time_t when = item->received;
      struct tm tm;
      localtime_r(&when, &tm);
      char date[40];
      strftime(date, sizeof(date), "%b %e  %I:%M %p", &tm);
      snprintf(title, sizeof(title), "%s%s", item->unread ? "NEW  " : "", date);
    } else
      snprintf(title, sizeof(title), "%sMuse update",
               item->unread ? "NEW  " : "");
    label(c, &lv_font_montserrat_14, item->unread ? COLOR_OK : COLOR_DIM,
          title);
    char preview[150];
    muse_notify_copy(preview, sizeof(preview), item->text);
    for (char *p = preview; *p; p++)
      if (*p == '\n' || *p == '\r')
        *p = ' ';
    lv_obj_t *text = label(c, &lv_font_montserrat_16, COLOR_TEXT, preview);
    lv_obj_set_width(text, lv_pct(100));
    lv_label_set_long_mode(text, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_height(text, 42);
    lv_obj_add_event_cb(c, update_open, LV_EVENT_CLICKED,
                        (void *)(uintptr_t)at);
  }
  if (!s_updates_view.count)
    update_note(s_updates_items, "No updates yet. New Muse messages and device "
                                 "notifications appear here.");
  lv_obj_scroll_to_y(s_updates_items, scroll, LV_ANIM_OFF);
}
static void build_updates(lv_obj_t *tile) {
  lv_obj_t *list;
  s_updates_page = page(tile, "MUSE UPDATES", true, &list);
  s_updates_status = update_note(list, "Connecting...");
  s_updates_count = update_note(list, "");
  s_updates_warning = update_note(list, "");
  s_updates_items = column(list);
  s_update_options = column(list);
  lv_obj_add_flag(s_update_options, LV_OBJ_FLAG_HIDDEN);
  s_update_options_on = false;
  s_update_options_button = lv_button_create(s_updates_page);
  lv_obj_remove_style_all(s_update_options_button);
  lv_obj_set_size(s_update_options_button, 40, 40);
  lv_obj_align(s_update_options_button, LV_ALIGN_TOP_RIGHT, -4, 0);
  lv_obj_t *icon = label(s_update_options_button, &lv_font_montserrat_20,
                         COLOR_ACCENT, LV_SYMBOL_SETTINGS);
  lv_obj_center(icon);
  lv_obj_add_event_cb(s_update_options_button, update_options, LV_EVENT_CLICKED,
                      NULL);
  muse_notifications_copy(&s_updates_view);
  const char *names[] = {"Receive updates", "Speak new updates",
                         "Speak synced updates"};
  bool flags[] = {s_updates_view.enabled, s_updates_view.speak,
                  s_updates_view.catchup};
  for (unsigned i = 0; i < 3; i++) {
    lv_obj_t *sw =
        switch_row(s_update_options, names[i], flags[i], update_choice);
    lv_obj_remove_event_cb(sw, update_choice);
    lv_obj_add_event_cb(sw, update_choice, LV_EVENT_VALUE_CHANGED,
                        (void *)(uintptr_t)i);
    lv_obj_set_style_text_font(lv_obj_get_child(lv_obj_get_parent(sw), 0),
                               &lv_font_montserrat_16, 0);
  }
  button(s_update_options, "Clear read updates", COLOR_DIM, update_clear, NULL);
  update_note(s_update_options,
              "Spoken updates use local Piper at matched volume. They wait for "
              "stories, calls and recording; mute is respected. Receiving with "
              "the screen off uses more battery.");
  update_note(s_update_options,
              "Uses Muse's main chat stream and notification.show device "
              "command. Phone-only push alerts are not exposed by the public "
              "SDK. Updates missed while fully offline may not be replayed.");
  s_updates_drawn = UINT32_MAX;
  updates_refresh();
}
void muse_settings_ui_open_updates(void) {
  s_last_route = &UPDATES;
  s_forward_route = NULL;
  if (!s_updates_page)
    build_updates(s_tile);
  show(s_updates_page);
  updates_refresh();
}
static void tick_updates(void) {
  if (s_current == s_updates_page) {
    updates_refresh();
    return;
  }
  if (s_current != s_updates_detail)
    return;
  if (!update_selected()) {
    set_text(s_update_detail_note, "This item is no longer in the inbox.");
    return;
  }
  char *body = heap_caps_malloc(MUSE_NOTIFY_FULL + 1,
                                MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!body)
    return;
  bool complete = false;
  muse_notifications_detail(s_update_slot, body, MUSE_NOTIFY_FULL + 1,
                            &complete);
  lv_obj_set_state(s_update_listen_button, LV_STATE_DISABLED,
                   !complete || s_updates_view.speaking);
  if (s_update_detail_version != s_updates_view.version) {
    /* Existing rich renderer removes Markdown markers; fallback fonts preserve
     * the same reading text. No AI rewrite can change the received message. */
    char *shown = heap_caps_malloc(3 * (MUSE_NOTIFY_FULL + 1),
                                   MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    uint16_t *map = heap_caps_calloc(MUSE_NOTIFY_FULL + 1, sizeof(*map),
                                     MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (shown) {
      if (!map || !muse_rich_render(body, shown, 3 * (MUSE_NOTIFY_FULL + 1),
                                    map, MUSE_NOTIFY_FULL + 1))
        strlcpy(shown, body, 3 * (MUSE_NOTIFY_FULL + 1));
      lv_label_set_text(s_update_body, shown);
      free(shown);
    } else
      lv_label_set_text(s_update_body, body);
    free(map);
    s_update_detail_version = s_updates_view.version;
  }
  set_text(s_update_detail_note,
           complete ? "Full saved update / scroll to read"
           : muse_notifications_loading(s_update_slot)
               ? "Preview / loading full text from Module..."
               : "Preview saved / full text unavailable; retrying later");
  free(body);
}
