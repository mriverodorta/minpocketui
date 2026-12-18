/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Template T3, list with details: the list screen (T2) plus facts about the focused item in a drawer from the right.
 * Used by: game details, file details, screenshot details. Built from mp_ui_screen_begin/end, mp_ui_list,
 * mp_ui_drawer_begin/end, mp_ui_info_section and mp_ui_info_field.
 * Rules: facts grouped under short section titles; the drawer's own actions first (its legend), then its facts; facts
 * taller than the drawer scroll with Up and Down (2.17.0), so never cut or shorten them to fit.
 * Copy this file into a screen, rename list_details() and its model, fill row() and facts(); keep the frame.
 * The stories at the end are its usual state and its worst case: keep them passing (mp-ui-stories check). */
#include "story.h"

#include <stdio.h>

typedef struct list_details {
  const char *title;
  unsigned count;
  mp_ui_list_row_fn row;
  void (*facts)(mp_ui *ui, struct list_details *s); /* the focused item's facts, in the drawer */
  const char *status;
  /* the screen's state */
  unsigned focused;
  bool open; /* the drawer; Info opens it, Back or Info closes it */
  unsigned saves; /* example content: extra facts in the worst case */
} list_details;

static void list_details_view(mp_ui *ui, list_details *s) {
  char position[32];
  snprintf(position, sizeof position, "%u of %u", s->focused + 1, s->count);
  mp_ui_screen_begin(ui, "screen", &(mp_ui_screen_props){.size = sizeof(mp_ui_screen_props), .title = s->title,
                                                          .detail = position});
  mp_ui_handles(ui, MP_UI_ACT_BACK, "Back");
  mp_ui_handles(ui, MP_UI_ACT_INFO, "Details");
  if (mp_ui_took(ui, MP_UI_ACT_INFO))
    s->open = true;
  mp_ui_list(ui, "items", s->count, &s->focused, s->row, s,
             &(mp_ui_list_props){.size = sizeof(mp_ui_list_props), .accept = "Play"});
  if (mp_ui_drawer_begin(ui, "drawer", &s->open,
                         &(mp_ui_drawer_props){.size = sizeof(mp_ui_drawer_props), .close = "Close",
                                               .toggle = MP_UI_ACT_INFO})) {
    s->facts(ui, s);
    mp_ui_drawer_end(ui);
  }
  mp_ui_screen_end(ui, s->status);
}

/* ---- Stories: the usual state and the worst case ---- */

static const char *const titles[] = {"Harbor Lights", "Pixel Orchard", "Moon Garden", "Deep Caves", "Sky Post",
                                     "A Very Long Title About a Small Lantern Keeper Who Travels Across Seven Kingdoms"};

static void game_row(mp_ui *ui, unsigned index, void *user) {
  (void)user;
  mp_ui_list_item(ui, &(mp_ui_list_item_props){.size = sizeof(mp_ui_list_item_props), .icon = MP_UI_ICON_CARTRIDGE,
                                                .title = titles[index % 6], .detail = index % 2 ? "Handheld" : "Console",
                                                .detail_width = 160});
}

static void game_facts(mp_ui *ui, list_details *s) {
  mp_ui_handles(ui, MP_UI_ACT_ACCEPT, "Play");
  mp_ui_info_section(ui, "section", 0, "GAME");
  mp_ui_info_field(ui, "field", 0, "Title", titles[s->focused % 6]);
  mp_ui_info_field(ui, "field", 1, "System", s->focused % 2 ? "Handheld" : "Console");
  mp_ui_info_section(ui, "section", 1, "FILE");
  mp_ui_info_field(ui, "field", 2, "Path", "Games / Roms / Handheld / harbor-lights-collectors-edition-rev-2.bin");
  mp_ui_info_field(ui, "field", 3, "Size", "16 MiB");
  for (unsigned i = 0; i < s->saves; ++i) {
    char label[16];
    snprintf(label, sizeof label, "Save %u", i + 1);
    mp_ui_info_field(ui, "save", i, label, "Saved on 6 Dec 2026 at 21:14, 14 minutes played");
  }
}

MP_STORY(mp_ui_drawer_begin, tpl_details, 960, 720, "Template T3 list with details: the drawer over the list") {
  static list_details s = {.title = "Library", .count = 25, .row = game_row, .facts = game_facts,
                           .status = "Games card / Roms", .open = true};
  list_details_view(ui, &s);
}

MP_STORY(mp_ui_drawer_begin, tpl_details_worst, 960, 720, "Template T3 worst case: more facts than fit, a long path, Down to the end") {
  static list_details s = {.title = "Library", .count = 25, .row = game_row, .facts = game_facts,
                           .status = "Games card / Roms", .open = true, .saves = 14};
  list_details_view(ui, &s);
}
MP_STORY_SCRIPT(mp_ui_drawer_begin, tpl_details_worst) {
  for (int i = 0; i < 30; i++)
    mp_story_press(story, MP_UI_ACT_DOWN);
}
