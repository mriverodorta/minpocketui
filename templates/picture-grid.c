/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Template T4, picture grid: pictures in a grid with captions under a compact title; Accept opens the full-screen
 * viewer. Used by: Screenshots, game artwork. Built from mp_ui_screen_begin/end (compact), mp_ui_grid, mp_ui_grid_tile
 * and mp_ui_image_viewer.
 * Rules: the compact title leaves the room to the pictures; captions end in dots; a picture that cannot open says so in
 * its tile (failed), never a blank tile.
 * Copy this file into a screen, rename picture_grid() and its model, fill tile(); keep the frame.
 * The stories at the end are its usual state and its worst case: keep them passing (mp-ui-stories check). */
#include "story.h"

typedef struct picture_grid {
  const char *title;
  unsigned count;
  mp_ui_grid_cell_fn tile;
  /* the screen's state */
  unsigned focused;
} picture_grid;

static void picture_grid_view(mp_ui *ui, picture_grid *s) {
  mp_ui_screen_begin(ui, "screen", &(mp_ui_screen_props){.size = sizeof(mp_ui_screen_props), .title = s->title,
                                                          .compact = true});
  mp_ui_handles(ui, MP_UI_ACT_BACK, "Back");
  mp_ui_handles(ui, MP_UI_ACT_INFO, "Details");
  mp_ui_grid(ui, "grid", s->count, &s->focused, s->tile, s,
             &(mp_ui_grid_props){.size = sizeof(mp_ui_grid_props), .accept = "View"});
  mp_ui_screen_end(ui, NULL);
}

/* ---- Stories: the usual state and the worst case ---- */

static void shot_tile(mp_ui *ui, unsigned index, void *user) {
  (void)user;
  mp_ui_grid_tile(ui, &(mp_ui_grid_tile_props){.size = sizeof(mp_ui_grid_tile_props),
                                                .caption = index % 7 == 3 ? "harbor-lights-2026-12-06-21-14-03-boss-fight.png"
                                                                          : "2026-12-06 21:14",
                                                .failed = index == 5 || index == 331});
}

MP_STORY(mp_ui_screen_begin, tpl_gallery, 960, 720, "Template T4 picture grid: compact title, a grid of pictures, legends") {
  static picture_grid s = {.title = "Screenshots", .count = 12, .tile = shot_tile};
  picture_grid_view(ui, &s);
}

MP_STORY(mp_ui_screen_begin, tpl_gallery_worst, 960, 720, "Template T4 worst case: 340 pictures scrolled down, long captions, one that cannot open") {
  static picture_grid s = {.title = "Screenshots", .count = 340, .tile = shot_tile, .focused = 333};
  picture_grid_view(ui, &s);
}
