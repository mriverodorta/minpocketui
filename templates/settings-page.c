/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Template T1, settings page: a header, the setting rows in one scrolling body, the legend bar at the bottom.
 * Used by: Settings pages (Display, Sound, Network, System). Built from MP_UI_PAGE, setting rows and the legend bar.
 * Rules: rows only inside the page (it scrolls them and keeps focus in view); labels on the left, values end in dots.
 * Copy this file into a screen, rename settings_page() and its model, and declare your rows in rows(); keep the frame.
 * The stories at the end are its usual state and its worst case: keep them passing (mp-ui-stories check). */
#include "story.h"

#include <stdio.h>

typedef struct settings_page {
  const char *title;
  uint16_t icon;
  void (*rows)(mp_ui *ui, struct settings_page *page); /* declares the page's rows */
  /* the screen's state */
  int brightness, rate;
  bool dim, on[30];
} settings_page;

static void settings_page_view(mp_ui *ui, settings_page *page) {
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM, .pb = MP_UI_SP_2) {
    MP_UI_COL(ui, "content", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .pb = MP_UI_SP_4) {
      MP_UI_PAGE(ui, "page", 0, .title = page->title, .icon = page->icon) {
        page->rows(ui, page);
      }
    }
    mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
  }
}

/* ---- Stories: the usual state and the worst case ---- */

static const mp_ui_choice rates[] = {{"60 Hz", 60}, {"120 Hz", 120}};

static void display_rows(mp_ui *ui, settings_page *page) {
  mp_ui_slider_row(ui, "brightness", "Brightness", &page->brightness, 5, 100, 5, NULL);
  mp_ui_select_row(ui, "rate", "Refresh rate", &page->rate, rates, 2, NULL);
  mp_ui_switch_row(ui, "dim", "Dim before screen off", &page->dim, NULL);
  mp_ui_nav_row(ui, "off", "Screen off after", "5 minutes", NULL);
  mp_ui_value_row(ui, "panel", "Panel", "Built-in screen, 960 x 720", NULL);
}

static void many_rows(mp_ui *ui, settings_page *page) {
  for (unsigned i = 0; i < 30; i++) {
    char key[16];
    snprintf(key, sizeof key, "row%u", i);
    if (i % 3 == 0)
      mp_ui_switch_row(ui, key, "Reconnect automatically when the saved network comes back", &page->on[i], NULL);
    else
      mp_ui_nav_row(ui, key, "Thirty-two characters long SSID name", "WPA2 Personal, 5 GHz, channel 149", NULL);
  }
}

MP_STORY(mp_ui_page_begin, tpl_settings, 960, 720, "Template T1 settings page: header, rows, legend bar") {
  static settings_page page = {.title = "Display", .icon = MP_UI_ICON_MONITOR, .rows = display_rows,
                               .brightness = 70, .rate = 60, .dim = true};
  settings_page_view(ui, &page);
}

MP_STORY(mp_ui_page_begin, tpl_settings_worst, 960, 720, "Template T1 worst case: 30 rows, longest title, labels and values, focus on the last") {
  static settings_page page = {.title = "Connection diagnostics and advanced network options", .icon = MP_UI_ICON_WIFI,
                               .rows = many_rows};
  settings_page_view(ui, &page);
}
MP_STORY_SCRIPT(mp_ui_page_begin, tpl_settings_worst) {
  for (int i = 0; i < 29; i++)
    mp_story_press(story, MP_UI_ACT_DOWN);
}
