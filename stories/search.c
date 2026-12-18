/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Search input and media list (2.7.0): a live search over a game library. */
#include "story.h"

MP_STORY(mp_ui_search_input, empty, 960, 120, "Empty and not typing: the muted placeholder and no count") {
  MP_STORY_FRAME(ui) {
    mp_ui_search_input(ui, "input", "",
                       &(mp_ui_search_input_props){.size = sizeof(mp_ui_search_input_props),
                                                   .placeholder = mp_story_text("placeholder", "Search the library"),
                                                   .count = -1});
  }
}

MP_STORY(mp_ui_search_input, typing, 960, 120, "Typing: accent frame and magnifier, a caret after the text, a result count") {
  MP_STORY_FRAME(ui) {
    mp_ui_search_input(ui, "input", mp_story_text("text", "harbor"),
                       &(mp_ui_search_input_props){.size = sizeof(mp_ui_search_input_props),
                                                   .active = mp_story_bool("active", true),
                                                   .count = mp_story_int("count", 12, -1, 9999)});
  }
}

MP_STORY(mp_ui_search_input, long_query, 960, 120, "A query wider than the input: its end and the caret stay in view") {
  MP_STORY_FRAME(ui) {
    mp_ui_search_input(ui, "input", "the lost tower of the twelve doors and the harbor lights",
                       &(mp_ui_search_input_props){.size = sizeof(mp_ui_search_input_props), .active = true,
                                                   .count = 3});
  }
}

MP_STORY(mp_ui_search_input, no_results, 960, 120, "Not typing, a query with no result: the plain frame and a count of zero") {
  MP_STORY_FRAME(ui) {
    mp_ui_search_input(ui, "input", "zzz lantern",
                       &(mp_ui_search_input_props){.size = sizeof(mp_ui_search_input_props), .count = 0});
  }
}

typedef struct library {
  const char *const *titles;
  unsigned count;
} library;

static const char *const games[] = {
    "Harbor Lights",       "Tiny Lantern",          "The Lost Tower",      "Moon Garden: Bloom",
    "Pixel Racer Turbo",   "Cavern Song",           "Ocean Tales",         "Robot Repair Shop",
    "Desert Train - Express", "Castle of Twelve Doors", "Tea Time Tactics", "Frog and the Forest",
    "Night Market",        "Tower Defense Club",
    "A Very Long Title About a Small Lantern Keeper Who Travels Across Seven Kingdoms to Find a Lost Song"};

static void row(mp_ui *ui, unsigned index, mp_ui_media_row *row, void *user) {
  static const mp_ui_media_tag device = {MP_UI_ICON_HANDHELD, MP_UI_C_ACCENT, "On device"};
  static const mp_ui_media_tag card = {MP_UI_ICON_SD_CARD, 0, "SD card"};
  const library *lib = user;
  (void)ui;
  const char *title = lib->titles[index % lib->count];
  row->title = title;
  row->brief = index % 2 ? "GBA / 2024" : "SNES / 2025";
  row->detail = index % 2 ? "2024 / Example Works / Puzzle" : "2025 / Example Works / Adventure";
  row->tags = index % 3 ? &card : &device;
  row->tag_count = 1;
  if (index % lib->count == 3) /* a title with a colon: the focused row shows it in two lines */
    row->heading = "Moon Garden\nBloom";
}

static const library lib = {games, sizeof games / sizeof *games};

MP_STORY(mp_ui_media_list, results, 960, 720, "Search results: collapsed banner rows, the focused one grown with heading, detail and tag") {
  static unsigned focused = 1;
  MP_STORY_FRAME(ui) {
    mp_ui_media_list(ui, "results", 6, &focused, row, (void *)&lib,
                     &(mp_ui_media_list_props){.size = sizeof(mp_ui_media_list_props), .accept = "Play"});
  }
}

MP_STORY(mp_ui_media_list, scrolling, 960, 720, "Thousands of rows are fine: 2000 results scrolled down, the longest title cut with an ellipsis") {
  static unsigned focused;
  MP_STORY_FRAME(ui) {
    mp_ui_media_list(ui, "results", 2000, &focused, row, (void *)&lib,
                     &(mp_ui_media_list_props){.size = sizeof(mp_ui_media_list_props), .accept = "Play"});
  }
}
MP_STORY_SCRIPT(mp_ui_media_list, scrolling) {
  for (int i = 0; i < 14; ++i)
    mp_story_press(story, MP_UI_ACT_DOWN);
}

MP_STORY(mp_ui_media_list, empty, 960, 480, "No results: the empty state with an icon, a title and a hint") {
  static unsigned focused;
  MP_STORY_FRAME(ui) {
    mp_ui_media_list(ui, "results", 0, &focused, row, (void *)&lib,
                     &(mp_ui_media_list_props){
                         .size = sizeof(mp_ui_media_list_props),
                         .empty = &(mp_ui_empty_state_props){.size = sizeof(mp_ui_empty_state_props),
                                                             .icon = MP_UI_ICON_SEARCH, .title = "No games found",
                                                             .hint = "Check the spelling or try a shorter title"}});
  }
}

static void match_row(mp_ui *ui, unsigned index, mp_ui_media_row *r, void *user) {
  static const uint16_t found[][2] = {{0, 6}};
  row(ui, index, r, user);
  r->matches = found;
  r->match_count = 1;
}

MP_STORY(mp_ui_media_list, matches, 960, 720, "Fuzzy matches: the matched letters of each title drawn in the accent colour") {
  static unsigned focused = 1;
  static const char *const titles[] = {"Harbor Lights", "Harbor Night", "Harbor Tales", "Harbor Market"};
  static const library harbor = {titles, 4};
  MP_STORY_FRAME(ui) {
    mp_ui_media_list(ui, "results", 4, &focused, match_row, (void *)&harbor,
                     &(mp_ui_media_list_props){.size = sizeof(mp_ui_media_list_props), .accept = "Play",
                                               .show_matches = true});
  }
}
