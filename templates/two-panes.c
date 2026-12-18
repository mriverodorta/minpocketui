/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Template T10, two panes: two lists side by side, L and R switch between them. Used by: File Manager. Built from
 * mp_ui_screen_begin/end, mp_ui_pane_begin/end and mp_ui_list.
 * Rules: each pane has a title with its button glyph and a summary line; the status line shows the active path.
 * Copy this file into a screen, rename two_panes() and its model, fill row(); keep the frame. Switch `right` on L and
 * R in your screen.
 * The story at the end is its usual state with long names: keep it passing (mp-ui-stories check). */
#include "story.h"

#include <stdio.h>

typedef struct two_panes {
  const char *title;
  const char *left_title, *right_title;
  unsigned left_count, right_count;
  mp_ui_list_row_fn row;
  const char *left_summary, *right_summary, *path;
  /* the screen's state */
  bool right; /* the active pane */
  unsigned left_focused, right_focused;
} two_panes;

static void two_panes_view(mp_ui *ui, two_panes *s) {
  mp_ui_screen_begin(ui, "screen", &(mp_ui_screen_props){.size = sizeof(mp_ui_screen_props), .title = s->title});
  mp_ui_handles(ui, MP_UI_ACT_BACK, "Back");
  mp_ui_pane_begin(ui, "left", &(mp_ui_pane_props){.size = sizeof(mp_ui_pane_props), .title = s->left_title,
                                                  .glyph = MP_UI_GLYPH_L, .active = !s->right});
  mp_ui_list(ui, "list", s->left_count, &s->left_focused, s->row, s,
             &(mp_ui_list_props){.size = sizeof(mp_ui_list_props), .accept = "Open", .stripes = true});
  mp_ui_pane_end(ui, s->left_summary);
  mp_ui_pane_begin(ui, "right", &(mp_ui_pane_props){.size = sizeof(mp_ui_pane_props), .title = s->right_title,
                                                   .glyph = MP_UI_GLYPH_R, .active = s->right});
  mp_ui_list(ui, "list", s->right_count, &s->right_focused, s->row, s,
             &(mp_ui_list_props){.size = sizeof(mp_ui_list_props), .accept = "Open", .stripes = true});
  mp_ui_pane_end(ui, s->right_summary);
  mp_ui_screen_end(ui, s->path);
}

/* ---- Story: the usual state with long names ---- */

static void file_row(mp_ui *ui, unsigned index, void *user) {
  (void)user;
  static const char *const folders[] = {"Bios", "Roms", "Saves", "Screenshots", "States"};
  bool folder = index < 5;
  char size[16];
  snprintf(size, sizeof size, "%u KiB", index * 13 + 32);
  mp_ui_list_item(ui, &(mp_ui_list_item_props){.size = sizeof(mp_ui_list_item_props),
                                                .icon = folder ? MP_UI_ICON_FOLDER : MP_UI_ICON_FILE,
                                                .title = folder ? folders[index] : "harbor-lights-collectors-slot-2.srm",
                                                .detail = folder ? NULL : size, .detail_width = 126,
                                                .selected = index == 7});
}

MP_STORY(mp_ui_pane_begin, tpl_panes, 960, 720, "Template T10 two panes: two lists side by side, L/R switch, summaries, a path line") {
  static two_panes s = {.title = "File Manager", .left_title = "Primary storage", .right_title = "Games card",
                        .left_count = 30, .right_count = 12, .row = file_row, .left_summary = "30 items   2 GiB free",
                        .right_summary = "12 items", .path = "Primary storage / Saves"};
  two_panes_view(ui, &s);
}
