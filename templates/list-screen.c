/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Template T2, list screen: a title with the position ("12 of 340"), one long list, a status line, legends.
 * Used by: Library, a ScreenScraper game list, a one-pane File Manager. Built from mp_ui_screen_begin/end and mp_ui_list.
 * Rules: the status line says where you are, or what went wrong in the danger tone; an empty list shows its empty
 * state with a hint (never a bare blank screen); row details end in dots.
 * Copy this file into a screen, rename list_screen() and its model, and draw your rows in row(); keep the frame.
 * The stories at the end are its usual state, its worst case and its empty state: keep them passing. */
#include "story.h"

#include <stdio.h>

typedef struct list_screen {
  const char *title;
  unsigned count;
  mp_ui_list_row_fn row;
  const char *accept;       /* Accept's legend on a row ("Play", "Open") */
  const char *status;       /* where you are; NULL = none */
  const char *failure;      /* what went wrong, in the danger tone, in place of status; NULL = none */
  const mp_ui_empty_state_props *empty; /* shown when count is 0 */
  unsigned focused;         /* the screen's state */
} list_screen;

static void list_screen_view(mp_ui *ui, list_screen *s) {
  char position[32] = "";
  if (s->count)
    snprintf(position, sizeof position, "%u of %u", s->focused + 1, s->count);
  mp_ui_screen_begin(ui, "screen", &(mp_ui_screen_props){.size = sizeof(mp_ui_screen_props), .title = s->title,
                                                          .detail = s->count ? position : NULL});
  mp_ui_handles(ui, MP_UI_ACT_BACK, "Back");
  if (s->count)
    mp_ui_handles(ui, MP_UI_ACT_INFO, "Details");
  mp_ui_list(ui, "items", s->count, &s->focused, s->row, s,
             &(mp_ui_list_props){.size = sizeof(mp_ui_list_props), .accept = s->accept, .empty = s->empty});
  if (s->failure)
    mp_ui_screen_end_tone(ui, s->failure, MP_UI_TONE_DANGER);
  else
    mp_ui_screen_end(ui, s->status);
}

/* ---- Stories: the usual state, the worst case and the empty state ---- */

static const char *const titles[] = {"Harbor Lights", "Pixel Orchard", "Moon Garden", "Deep Caves", "Sky Post",
                                     "A Very Long Title About a Small Lantern Keeper Who Travels Across Seven Kingdoms"};

static void game_row(mp_ui *ui, unsigned index, void *user) {
  (void)user;
  mp_ui_list_item(ui, &(mp_ui_list_item_props){.size = sizeof(mp_ui_list_item_props), .icon = MP_UI_ICON_CARTRIDGE,
                                                .title = titles[index % 6], .detail = index % 2 ? "Handheld" : "Console",
                                                .detail_width = 160});
}

MP_STORY(mp_ui_screen_begin, tpl_list, 960, 720, "Template T2 list screen: title and position, a list, a status line, legends") {
  static list_screen s = {.title = "Library", .count = 25, .row = game_row, .accept = "Play", .status = "Games card / Roms / Handheld"};
  list_screen_view(ui, &s);
}

MP_STORY(mp_ui_screen_begin, tpl_list_worst, 960, 720, "Template T2 worst case: 2000 rows scrolled deep, longest title, a long failure on the status line") {
  static list_screen s = {.title = "Library - favourites and recently played on this card", .count = 2000,
                          .row = game_row, .accept = "Play",
                          .failure = "Could not read 3 games: the card is locked or damaged, so their saves were not "
                                     "changed.",
                          .focused = 1997};
  list_screen_view(ui, &s);
}

MP_STORY(mp_ui_screen_begin, tpl_list_empty, 960, 720, "Template T2 empty: the list's empty state with icon, title and hint") {
  static const mp_ui_empty_state_props empty = {.size = sizeof(mp_ui_empty_state_props), .icon = MP_UI_ICON_CARTRIDGE,
                                                .title = "No games yet",
                                                .hint = "Copy games to the Roms folder of the games card."};
  static list_screen s = {.title = "Library", .row = game_row, .empty = &empty};
  list_screen_view(ui, &s);
}
