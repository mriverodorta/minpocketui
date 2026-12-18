/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* List (with ListItem): a column of rows for long collections, declared only for the rows that fit. */
#include "story.h"

#include <stdio.h>

static const char *const games[] = {"Harbor Lights", "Pixel Orchard", "Moon Garden", "Deep Caves", "Sky Post",
                                    "Rally Fields", "Tiny Kingdoms", "Paper Pilots", "Night Market", "Salt Flats"};
static const char *const details[] = {"Handheld", "Home console", "Arcade", "Handheld", "Computer"};

static void game_row(mp_ui *ui, unsigned index, void *user) {
  (void)user;
  mp_ui_list_item(ui, &(mp_ui_list_item_props){.size = sizeof(mp_ui_list_item_props), .icon = MP_UI_ICON_CARTRIDGE,
                                                .title = games[index % 10], .detail = details[index % 5],
                                                .detail_width = 200});
}

MP_STORY(mp_ui_list, default, 960, 360, "Six game rows; the first is focused and Accept opens it") {
  static unsigned focused;
  MP_STORY_FRAME(ui) {
    if (mp_ui_list(ui, "games", 6, &focused, game_row, NULL,
                   &(mp_ui_list_props){.size = sizeof(mp_ui_list_props), .accept = "Open"}))
      mp_story_action("games", "accepted row %u", focused);
  }
}

static void marked_row(mp_ui *ui, unsigned index, void *user) {
  (void)user;
  bool folder = index < 2;
  char name[48];
  snprintf(name, sizeof(name), "%s", folder ? (index ? "Saves" : "Roms") : games[index]);
  mp_ui_list_item(ui, &(mp_ui_list_item_props){.size = sizeof(mp_ui_list_item_props),
                                                .icon = folder ? MP_UI_ICON_FOLDER : MP_UI_ICON_FILE, .title = name,
                                                .detail = folder ? NULL : "128 KiB", .detail_width = 120,
                                                .selected = index == 3 || index == 4, .disabled = index == 5});
}

MP_STORY(mp_ui_list, focused_item, 960, 360, "The third row focused after two Down presses; stripes, two marked rows, one dimmed") {
  static unsigned focused;
  MP_STORY_FRAME(ui) {
    mp_ui_list(ui, "files", 7, &focused, marked_row, NULL,
               &(mp_ui_list_props){.size = sizeof(mp_ui_list_props), .accept = "Open", .stripes = true});
  }
}
MP_STORY_SCRIPT(mp_ui_list, focused_item) {
  mp_story_press(story, MP_UI_ACT_DOWN);
  mp_story_press(story, MP_UI_ACT_DOWN);
}

static void long_row(mp_ui *ui, unsigned index, void *user) {
  (void)user;
  mp_ui_list_item(ui, &(mp_ui_list_item_props){.size = sizeof(mp_ui_list_item_props), .icon = MP_UI_ICON_FILE,
                                                .title = index == 0 ? "Harbor Lights - Director's Cut (Disc 2 of 3) [Rev A] (Region Free) (Translated).bin"
                                                                    : games[index],
                                                .detail = index == 0 ? "1.2 GiB" : "16 MiB", .detail_width = 140});
}

MP_STORY(mp_ui_list, longest, 960, 240, "A title far too long for the row is cut with an ellipsis; details stay aligned") {
  static unsigned focused;
  MP_STORY_FRAME(ui) {
    mp_ui_list(ui, "long", 3, &focused, long_row, NULL, &(mp_ui_list_props){.size = sizeof(mp_ui_list_props)});
  }
}

MP_STORY(mp_ui_list, empty, 960, 300, "No rows: the empty state fills the list") {
  static unsigned focused;
  MP_STORY_FRAME(ui) {
    mp_ui_list(ui, "none", 0, &focused, game_row, NULL,
               &(mp_ui_list_props){.size = sizeof(mp_ui_list_props),
                                   .empty = &(mp_ui_empty_state_props){.size = sizeof(mp_ui_empty_state_props),
                                                                       .icon = MP_UI_ICON_FOLDER, .title = "Empty folder",
                                                                       .hint = "Copy games here from your computer."}});
  }
}

MP_STORY(mp_ui_list, many, 960, 360, "A thousand rows, focus moved well down: the list scrolls by whole rows with a scrollbar") {
  static unsigned focused;
  MP_STORY_FRAME(ui) {
    mp_ui_list(ui, "many", 1000, &focused, game_row, NULL,
               &(mp_ui_list_props){.size = sizeof(mp_ui_list_props), .accept = "Open", .pages = MP_UI_LIST_PAGES_SHOULDERS});
  }
}
MP_STORY_SCRIPT(mp_ui_list, many) {
  mp_story_press(story, MP_UI_ACT_DOWN);
  mp_story_press(story, MP_UI_ACT_PAGE_NEXT);
  mp_story_press(story, MP_UI_ACT_PAGE_NEXT);
  mp_story_press(story, MP_UI_ACT_PAGE_NEXT);
}
