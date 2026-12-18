/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Legend bar: the actions the focused element and its ancestors handle, with their button glyphs. */
#include "story.h"

MP_STORY(mp_ui_legend_bar, slots, 960, 240, "Settings layout: equal slots, here Info and Change on a focused slider row") {
  static int brightness = 70;
  static const mp_ui_row_props info = {.info = "Changes the screen backlight."};
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM, .pb = MP_UI_SP_2) {
    MP_UI_COL(ui, "content", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .p = MP_UI_SP_4) {
      mp_ui_slider_row(ui, "brightness", "Brightness", &brightness, 5, 100, 5, &info);
    }
    mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
  }
}

MP_STORY(mp_ui_legend_bar, compact, 960, 240, "Compact layout (the default, NULL props): items sized to their text, right-aligned") {
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM, .pb = MP_UI_SP_2) {
    MP_UI_COL(ui, "content", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .p = MP_UI_SP_4) {
      mp_ui_nav_row(ui, "network", "Connected network", "Home-5G", &(mp_ui_row_props){.info = "The saved network in use."});
    }
    mp_ui_legend_bar(ui, "legend", NULL);
  }
}

MP_STORY(mp_ui_legend_bar, inline_layout, 960, 240, "Inline layout: items as tall as their content, centred on one line with the glyphs") {
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM, .pb = MP_UI_SP_2) {
    MP_UI_COL(ui, "content", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .p = MP_UI_SP_4) {
      mp_ui_switch_row(ui, "wifi", "Wi-Fi", &(bool){true}, &(mp_ui_row_props){.info = "Turns the wireless radio on or off."});
    }
    mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_INLINE});
  }
}

MP_STORY(mp_ui_legend_bar, nested_back, 960, 240, "Ancestors add their legends: the page's Back appears beside the row's Info and Open") {
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM, .pb = MP_UI_SP_2) {
    MP_UI_COL(ui, "content", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .p = MP_UI_SP_4) {
      mp_ui_handles(ui, MP_UI_ACT_BACK, "Back");
      mp_ui_nav_row(ui, "storage", "Memory card", "58.2 GB free", &(mp_ui_row_props){.info = "Free space on the card."});
    }
    mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
  }
}

MP_STORY(mp_ui_legend_bar, empty, 960, 240, "Nothing focused handles an action: the bar has no legends") {
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM, .pb = MP_UI_SP_2) {
    MP_UI_COL(ui, "content", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .p = MP_UI_SP_4) {
      mp_ui_text(ui, "note", "Nothing to do on this screen", NULL);
    }
    mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
  }
}
