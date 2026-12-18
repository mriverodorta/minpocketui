/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Grid (with GridTile): a page of picture tiles for a collection of screenshots or box art. */
#include "story.h"

#include <stdio.h>

/* Four synthetic 16x12 pictures (colour bands), made on first use. */
static uint32_t art_pixels[4][16 * 12];
static mp_ui_image art_images[4];

static const mp_ui_image *art(unsigned index) {
  static const uint32_t top[4] = {0x007aa2f7u, 0x009ece6au, 0x00e0af68u, 0x00bb9af7u};
  static const uint32_t bottom[4] = {0x001a1b26u, 0x003b4261u, 0x00414868u, 0x00292e42u};
  unsigned k = index % 4;
  if (!art_images[k].pixels) {
    for (unsigned i = 0; i < 16 * 12; ++i)
      art_pixels[k][i] = (i / 16 < 7 ? top[k] : bottom[k]) | ((i % 16 + i / 16) % 5 == 0 ? 0x00303030u : 0);
    art_images[k] = (mp_ui_image){sizeof(mp_ui_image), art_pixels[k], 16, 12, 16, 1, 1};
  }
  return &art_images[k];
}

static void shot_cell(mp_ui *ui, unsigned index, void *user) {
  (void)user;
  static const char *const when[] = {"6 Dec 18:58", "6 Dec 18:57", "5 Dec 09:12", "4 Dec 21:40"};
  mp_ui_grid_tile(ui, &(mp_ui_grid_tile_props){.size = sizeof(mp_ui_grid_tile_props), .image = art(index),
                                                .caption = when[index % 4]});
}

MP_STORY(mp_ui_grid, default, 960, 720, "Twelve picture tiles in four columns and three rows; the first is focused") {
  static unsigned focused;
  MP_STORY_FRAME(ui) {
    if (mp_ui_grid(ui, "shots", 12, &focused, shot_cell, NULL,
                   &(mp_ui_grid_props){.size = sizeof(mp_ui_grid_props), .accept = "View"}))
      mp_story_action("shots", "accepted tile %u", focused);
  }
}

static void mixed_cell(mp_ui *ui, unsigned index, void *user) {
  (void)user;
  mp_ui_grid_tile(ui, &(mp_ui_grid_tile_props){
                          .size = sizeof(mp_ui_grid_tile_props), .image = index == 1 || index == 2 ? NULL : art(index),
                          .caption = index == 4 ? "Harbor Lights - Director's Cut (Region Free) (Translated)"
                                                : "Sky Post",
                          .failed = index == 2});
}

MP_STORY(mp_ui_grid, tile_states, 960, 720, "Tiles in every state: a picture, one still loading, one that cannot open, a caption too long for its tile; focus on the fifth") {
  static unsigned focused;
  MP_STORY_FRAME(ui) {
    mp_ui_grid(ui, "mixed", 8, &focused, mixed_cell, NULL,
               &(mp_ui_grid_props){.size = sizeof(mp_ui_grid_props), .accept = "View"});
  }
}
MP_STORY_SCRIPT(mp_ui_grid, tile_states) {
  mp_story_press(story, MP_UI_ACT_RIGHT);
  mp_story_press(story, MP_UI_ACT_RIGHT);
  mp_story_press(story, MP_UI_ACT_RIGHT);
  mp_story_press(story, MP_UI_ACT_RIGHT);
}

MP_STORY(mp_ui_grid, empty, 960, 480, "No pictures: the empty state with its hint") {
  static unsigned focused;
  MP_STORY_FRAME(ui) {
    mp_ui_grid(ui, "none", 0, &focused, shot_cell, NULL,
               &(mp_ui_grid_props){.size = sizeof(mp_ui_grid_props),
                                   .empty = &(mp_ui_empty_state_props){
                                       .size = sizeof(mp_ui_empty_state_props), .icon = MP_UI_ICON_ALBUM,
                                       .title = "No screenshots yet",
                                       .hint = "Press Select and R1 in a game to save the screen. Your screenshots appear here."}});
  }
}

MP_STORY(mp_ui_grid, many, 960, 720, "Sixty tiles with focus moved down four rows: the page scrolls by whole rows and shows a scrollbar") {
  static unsigned focused;
  MP_STORY_FRAME(ui) {
    mp_ui_grid(ui, "many", 60, &focused, shot_cell, NULL,
               &(mp_ui_grid_props){.size = sizeof(mp_ui_grid_props), .accept = "View"});
  }
}
MP_STORY_SCRIPT(mp_ui_grid, many) {
  for (unsigned i = 0; i < 4; ++i)
    mp_story_press(story, MP_UI_ACT_DOWN);
  mp_story_press(story, MP_UI_ACT_RIGHT);
}

MP_STORY(mp_ui_grid, flow, 960, 720, "Flow layout: three columns of pictures only, focus ring inside the picture, the next row showing in part") {
  static unsigned focused;
  MP_STORY_FRAME(ui) {
    mp_ui_grid(ui, "flow", 12, &focused, shot_cell, NULL,
               &(mp_ui_grid_props){.size = sizeof(mp_ui_grid_props), .columns = 3, .layout = MP_UI_GRID_FLOW,
                                   .accept = "View"});
  }
}
MP_STORY_SCRIPT(mp_ui_grid, flow) { mp_story_press(story, MP_UI_ACT_DOWN); }
