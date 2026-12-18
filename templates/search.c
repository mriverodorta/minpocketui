/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Template T5, search: type to find something in a long collection. Used by: game search, timezone search. Built from
 * mp_ui_search_input, mp_ui_media_list (or mp_ui_list for plain rows) and mp_ui_keyboard.
 * Rules: the input always on top with the result count; X opens the keyboard, which floats over the results with its
 * own legends while typing; the legend bar is back when it closes; no results shows the empty state with a hint.
 * Copy this file into a screen, rename search_screen() and its model, fill result() and filter the results as the
 * text changes; keep the frame.
 * The stories at the end are its usual state, typing and no results: keep them passing (mp-ui-stories check). */
#include "story.h"

typedef struct search_screen {
  const char *placeholder;
  unsigned count; /* results for text */
  mp_ui_media_row_fn result;
  const mp_ui_empty_state_props *empty;
  /* the screen's state */
  char text[64];
  bool typing; /* the keyboard is open */
  unsigned focused;
} search_screen;

static void search_screen_view(mp_ui *ui, search_screen *s) {
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM, .px = MP_UI_SP_4, .pt = MP_UI_SP_4, .pb = MP_UI_SP_2, .gap = MP_UI_SP_3) {
    mp_ui_handles(ui, MP_UI_ACT_BACK, "Back");
    mp_ui_handles(ui, MP_UI_ACT_SECONDARY, "Type");
    if (mp_ui_took(ui, MP_UI_ACT_SECONDARY))
      s->typing = true;
    mp_ui_search_input(ui, "input", s->text,
                       &(mp_ui_search_input_props){.size = sizeof(mp_ui_search_input_props),
                                                   .placeholder = s->placeholder, .active = s->typing,
                                                   .count = s->count});
    mp_ui_media_list(ui, "results", s->count, &s->focused, s->result, s,
                     &(mp_ui_media_list_props){.size = sizeof(mp_ui_media_list_props), .accept = "Play",
                                               .empty = s->empty});
    if (!s->typing) /* the keyboard shows its own legends */
      mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
    mp_ui_keyboard(ui, "keyboard", &s->typing, s->text, sizeof s->text, NULL);
  }
}

/* ---- Stories: results, typing and no results ---- */

static const char *const titles[] = {"Harbor Lights", "Pixel Orchard", "Moon Garden", "Deep Caves", "Sky Post",
                                     "A Very Long Title About a Small Lantern Keeper Who Travels Across Seven Kingdoms"};

static void game_result(mp_ui *ui, unsigned index, mp_ui_media_row *row, void *user) {
  (void)ui;
  (void)user;
  row->title = titles[index % 6];
  row->brief = index % 2 ? "GBA / 2024" : "SNES / 2025";
  row->detail = index % 2 ? "2024 / Example Works / Puzzle" : "2025 / Example Works / Adventure";
}

static const mp_ui_empty_state_props none = {.size = sizeof(mp_ui_empty_state_props), .icon = MP_UI_ICON_SEARCH,
                                             .title = "No games found", .hint = "Try fewer letters."};

MP_STORY(mp_ui_search_input, tpl_search, 960, 720, "Template T5 search: the input on top, results below, keyboard closed") {
  static search_screen s = {.placeholder = "Search the library", .count = 6, .result = game_result, .empty = &none,
                            .text = "moon"};
  search_screen_view(ui, &s);
}

MP_STORY(mp_ui_search_input, tpl_search_typing, 960, 720, "Template T5 typing: the keyboard floats over 2000 results") {
  static search_screen s = {.placeholder = "Search the library", .count = 2000, .result = game_result,
                            .empty = &none, .text = "harbor lights collectors", .typing = true};
  search_screen_view(ui, &s);
}

MP_STORY(mp_ui_search_input, tpl_search_none, 960, 720, "Template T5 no results: the empty state under the input") {
  static search_screen s = {.placeholder = "Search the library", .result = game_result, .empty = &none,
                            .text = "zzzz"};
  search_screen_view(ui, &s);
}
