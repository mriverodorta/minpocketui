/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Template T11, about page: read-only facts about the device or an app. Used by: About, connection details, storage
 * details. Built from MP_UI_PAGE and value rows.
 * Rules: the label on the left, the value on the right ending in dots; the focused row shows which one Info or Accept
 * acts on; a row that opens more (Licenses) is a nav row.
 * Copy this file into a screen, rename about_page() and its model, fill the facts; keep the frame.
 * The story at the end is its usual state with the longest device name: keep it passing (mp-ui-stories check). */
#include "story.h"

#include <stdio.h>

typedef struct about_fact {
  const char *label, *value;
} about_fact;

typedef struct about_page {
  const char *title;
  const about_fact *facts;
  unsigned count;
  const char *more; /* a last row that opens more; NULL = none */
} about_page;

static void about_page_view(mp_ui *ui, const about_page *a) {
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM, .pb = MP_UI_SP_2) {
    MP_UI_COL(ui, "content", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .pb = MP_UI_SP_4) {
      MP_UI_PAGE(ui, "page", 0, .title = a->title, .icon = MP_UI_ICON_INFO) {
        for (unsigned i = 0; i < a->count; ++i) {
          char key[16];
          snprintf(key, sizeof key, "fact%u", i);
          mp_ui_value_row(ui, key, a->facts[i].label, a->facts[i].value, NULL);
        }
        if (a->more)
          mp_ui_nav_row(ui, "more", a->more, NULL, NULL);
      }
    }
    mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
  }
}

/* ---- Story: the usual state with the longest device name ---- */

MP_STORY(mp_ui_page_begin, tpl_about, 960, 720, "Template T11 about page: label and value facts, the longest device name") {
  static const about_fact facts[] = {
      {"Device name", "a-device-name-of-sixty-three-letters-digits-and-hyphens-0123456"},
      {"MinPocket", "0.8.27"},
      {"UI 2", "2.17.0"},
      {"Kernel", "6.12.30-minpocket"},
      {"Device storage", "5.4 GiB, 3.1 GiB free"},
      {"Games card", "128 GiB exFAT, 118 GiB free"},
      {"IP address", "255.255.255.255"}};
  static const about_page a = {.title = "About", .facts = facts, .count = 7, .more = "Licenses"};
  about_page_view(ui, &a);
}
