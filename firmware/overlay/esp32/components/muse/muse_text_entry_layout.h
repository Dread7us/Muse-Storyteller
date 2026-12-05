#pragma once
#include <stdbool.h>

/* Flat, short screens need a top-anchored form, not the tall round-screen
 * layout centered around y=233. Geometry is shared by every keyboard form. */
typedef struct {
    int title_y, field_y, field_h, field_w, keyboard_y, keyboard_h, show_w;
} muse_text_entry_layout_t;

static inline bool muse_text_entry_compact(int width,int height,bool round) {
    return !round && width>=240 && height>=200 && height<=320;
}
static inline muse_text_entry_layout_t muse_text_entry_layout(int width,int height) {
    muse_text_entry_layout_t r={8,44,40,width-16,92,height-100,60};
    return r;
}
