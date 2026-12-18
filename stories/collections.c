/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Pane, Screen and Drawer: the frames of an app screen (two-pane file manager, a gallery, an information drawer). */
#include "story.h"

#include <stdio.h>

static const char *const folders[] = {"Bios", "Roms", "Saves", "Screenshots", "States"};

static void file_row(mp_ui *ui, unsigned index, void *user) {
  (void)user;
  bool folder = index < 5;
  char name[48], size[16];
  snprintf(name, sizeof(name), "%s", folder ? folders[index] : "harbor-lights-slot-2.srm");
  snprintf(size, sizeof(size), "%u KiB", index * 13 + 32);
  mp_ui_list_item(ui, &(mp_ui_list_item_props){.size = sizeof(mp_ui_list_item_props),
                                                .icon = folder ? MP_UI_ICON_FOLDER : MP_UI_ICON_FILE, .title = name,
                                                .detail = folder ? NULL : size, .detail_width = 126,
                                                .selected = index == 7});
}

static void file_actions(mp_ui *ui, unsigned focused, void *user) {
  (void)focused;
  (void)user;
  mp_ui_handles(ui, MP_UI_ACT_SECONDARY, "Mark");
  mp_ui_handles(ui, MP_UI_ACT_INFO, "Actions");
}

/* ---- Pane ---- */

MP_STORY(mp_ui_pane_begin, two_panes, 960, 720, "Two panes in a file manager: the left active with its list, the right empty; summaries under each") {
  static unsigned left, right;
  mp_ui_screen_begin(ui, "screen", &(mp_ui_screen_props){.size = sizeof(mp_ui_screen_props), .title = "File Manager"});
  mp_ui_handles(ui, MP_UI_ACT_BACK, "Back");
  mp_ui_pane_begin(ui, "left", &(mp_ui_pane_props){.size = sizeof(mp_ui_pane_props), .title = "Primary storage",
                                                  .glyph = MP_UI_GLYPH_L, .active = true});
  mp_ui_list(ui, "list", 30, &left, file_row, NULL,
             &(mp_ui_list_props){.size = sizeof(mp_ui_list_props), .accept = "Open", .stripes = true,
                                 .actions = file_actions});
  mp_ui_pane_end(ui, "30 items   2 GiB free");
  mp_ui_pane_begin(ui, "right", &(mp_ui_pane_props){.size = sizeof(mp_ui_pane_props), .title = "Games card",
                                                   .glyph = MP_UI_GLYPH_R});
  mp_ui_list(ui, "list", 0, &right, file_row, NULL,
             &(mp_ui_list_props){.size = sizeof(mp_ui_list_props), .stripes = true,
                                 .empty = &(mp_ui_empty_state_props){.size = sizeof(mp_ui_empty_state_props),
                                                                     .title = "This folder is empty."}});
  mp_ui_pane_end(ui, "0 items");
  mp_ui_screen_end(ui, "Primary storage / Saves");
}

MP_STORY(mp_ui_pane_begin, other_active, 960, 720, "The right pane active after R1: its header takes the focus colours, the list is focused") {
  static unsigned left, right;
  mp_ui_screen_begin(ui, "screen", &(mp_ui_screen_props){.size = sizeof(mp_ui_screen_props), .title = "File Manager"});
  mp_ui_handles(ui, MP_UI_ACT_BACK, "Back");
  mp_ui_pane_begin(ui, "left", &(mp_ui_pane_props){.size = sizeof(mp_ui_pane_props), .title = "Primary storage",
                                                  .glyph = MP_UI_GLYPH_L});
  mp_ui_list(ui, "list", 12, &left, file_row, NULL, &(mp_ui_list_props){.size = sizeof(mp_ui_list_props), .stripes = true});
  mp_ui_pane_end(ui, "12 items");
  mp_ui_pane_begin(ui, "right", &(mp_ui_pane_props){.size = sizeof(mp_ui_pane_props),
                                                   .title = "Games card with a very long volume name that cannot fit",
                                                   .glyph = MP_UI_GLYPH_R, .active = true});
  mp_ui_list(ui, "list", 12, &right, file_row, NULL,
             &(mp_ui_list_props){.size = sizeof(mp_ui_list_props), .stripes = true, .accept = "Open"});
  static bool focused_once;
  if (!focused_once) {
    mp_ui_focus(ui, mp_ui_id_of(ui, "list", 0));
    focused_once = true;
  }
  mp_ui_pane_end(ui, "12 items marked 1   118 GiB free of 128 GiB, formatted exFAT, mounted read and write");
  mp_ui_screen_end(ui, "Games card / Roms");
}

/* ---- Screen ---- */

static void game_row(mp_ui *ui, unsigned index, void *user) {
  (void)user;
  static const char *const games[] = {"Harbor Lights", "Pixel Orchard", "Moon Garden", "Deep Caves", "Sky Post"};
  mp_ui_list_item(ui, &(mp_ui_list_item_props){.size = sizeof(mp_ui_list_item_props), .icon = MP_UI_ICON_CARTRIDGE,
                                                .title = games[index % 5], .detail = "Handheld", .detail_width = 160});
}

MP_STORY(mp_ui_screen_begin, default, 960, 720, "A screen: title and detail at the top left, a list as content, a status line and the legends") {
  static unsigned focused;
  mp_ui_screen_begin(ui, "screen", &(mp_ui_screen_props){.size = sizeof(mp_ui_screen_props), .title = "Library",
                                                          .detail = "1 of 25"});
  mp_ui_handles(ui, MP_UI_ACT_BACK, "Back");
  mp_ui_list(ui, "games", 25, &focused, game_row, NULL, &(mp_ui_list_props){.size = sizeof(mp_ui_list_props), .accept = "Play"});
  mp_ui_screen_end(ui, "Games card / Roms / Handheld");
}

MP_STORY(mp_ui_screen_begin, tone_danger, 960, 720, "A failure on the status line in the danger tone, with an empty content area") {
  static unsigned focused;
  mp_ui_screen_begin(ui, "screen", &(mp_ui_screen_props){.size = sizeof(mp_ui_screen_props), .title = "Library"});
  mp_ui_handles(ui, MP_UI_ACT_BACK, "Back");
  mp_ui_list(ui, "games", 0, &focused, game_row, NULL,
             &(mp_ui_list_props){.size = sizeof(mp_ui_list_props),
                                 .empty = &(mp_ui_empty_state_props){.size = sizeof(mp_ui_empty_state_props),
                                                                     .icon = MP_UI_ICON_WARNING, .title = "No games found",
                                                                     .hint = "The games card could not be read."}});
  mp_ui_screen_end_tone(ui, "Cannot read the games card: the card is locked or damaged.", MP_UI_TONE_DANGER);
}

MP_STORY(mp_ui_screen_begin, tone_success, 960, 720, "A success notice on the status line in the success colour, with a long title and detail") {
  static unsigned focused;
  mp_ui_screen_begin(ui, "screen", &(mp_ui_screen_props){.size = sizeof(mp_ui_screen_props),
                                                          .title = "Library - favourites and recently played",
                                                          .detail = "12 of 340"});
  mp_ui_handles(ui, MP_UI_ACT_BACK, "Back");
  mp_ui_handles(ui, MP_UI_ACT_MENU, "Options");
  mp_ui_list(ui, "games", 340, &focused, game_row, NULL, &(mp_ui_list_props){.size = sizeof(mp_ui_list_props), .accept = "Play"});
  mp_ui_screen_end_tone(ui, "Harbor Lights was added to your favourites.", MP_UI_TONE_SUCCESS);
}

static void tile_cell(mp_ui *ui, unsigned index, void *user) {
  (void)index;
  (void)user;
  mp_ui_grid_tile(ui, &(mp_ui_grid_tile_props){.size = sizeof(mp_ui_grid_tile_props)});
}

MP_STORY(mp_ui_screen_begin, compact, 960, 720, "A compact screen: the title in the tray bar's row, no status line, content is the point") {
  static unsigned focused;
  mp_ui_screen_begin(ui, "screen", &(mp_ui_screen_props){.size = sizeof(mp_ui_screen_props), .title = "Gallery",
                                                          .compact = true});
  mp_ui_handles(ui, MP_UI_ACT_BACK, "Back");
  mp_ui_grid(ui, "grid", 8, &focused, tile_cell, NULL, &(mp_ui_grid_props){.size = sizeof(mp_ui_grid_props), .accept = "View"});
  mp_ui_screen_end(ui, NULL);
}

/* ---- Drawer ---- */

static void drawer_rows(mp_ui *ui, bool many) {
  mp_ui_handles(ui, MP_UI_ACT_ACCEPT, "Play");
  mp_ui_info_section(ui, "section", 0, "GAME");
  mp_ui_info_field(ui, "field", 0, "Title", "Harbor Lights");
  mp_ui_info_field(ui, "field", 1, "System", "Handheld");
  mp_ui_info_section(ui, "section", 1, "FILE");
  mp_ui_info_field(ui, "field", 2, "Path", "Games / Roms / Handheld / harbor-lights.bin");
  mp_ui_info_field(ui, "field", 3, "Size", "16 MiB");
  if (many)
    for (unsigned i = 0; i < 12; ++i) {
      char label[16];
      snprintf(label, sizeof(label), "Note %u", i + 1);
      mp_ui_info_field(ui, "extra", i, label, "Saved on 6 Dec 2026 at 21:14, 14 minutes played");
    }
}

static void drawer_story(mp_ui *ui, bool many, bool *open_state, unsigned *focus_state) {
  unsigned *focused_p = focus_state;
  bool *open = open_state;
  mp_ui_screen_begin(ui, "screen", &(mp_ui_screen_props){.size = sizeof(mp_ui_screen_props), .title = "Library"});
  mp_ui_handles(ui, MP_UI_ACT_BACK, "Back");
  mp_ui_list(ui, "games", 25, focused_p, game_row, NULL, &(mp_ui_list_props){.size = sizeof(mp_ui_list_props), .accept = "Play"});
  if (mp_ui_drawer_begin(ui, "drawer", open, &(mp_ui_drawer_props){.size = sizeof(mp_ui_drawer_props), .close = "Close"})) {
    drawer_rows(ui, many);
    mp_ui_drawer_end(ui);
  }
  mp_ui_screen_end(ui, "Games card / Roms");
}

MP_STORY(mp_ui_drawer_begin, open, 960, 720, "A drawer open over the library with two info sections; what is behind stays in view") {
  static bool open = true;
  static unsigned focused;
  drawer_story(ui, false, &open, &focused);
}

MP_STORY(mp_ui_drawer_begin, long_content, 960, 720, "Twelve more fields than fit: they scroll above the legend, a scrollbar shows there is more") {
  static bool open = true;
  static unsigned focused;
  drawer_story(ui, true, &open, &focused);
}

MP_STORY(mp_ui_drawer_begin, scrolled, 960, 720, "Down pressed until the end: the last fields in view, Up scrolls back (2.17.0)") {
  static bool open = true;
  static unsigned focused;
  drawer_story(ui, true, &open, &focused);
}
MP_STORY_SCRIPT(mp_ui_drawer_begin, scrolled) {
  for (int i = 0; i < 30; ++i)
    mp_story_press(story, MP_UI_ACT_DOWN);
}

MP_STORY(mp_ui_drawer_begin, closed, 960, 720, "Opened then closed with Back: the drawer is gone and focus is back on the list") {
  static bool open = true;
  static unsigned focused;
  drawer_story(ui, false, &open, &focused);
}
MP_STORY_SCRIPT(mp_ui_drawer_begin, closed) { mp_story_press(story, MP_UI_ACT_BACK); }
