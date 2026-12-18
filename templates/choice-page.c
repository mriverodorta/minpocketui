/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Template T9, choice page: a question asked once with 2 to 4 big answers. Used by: where to run MinPocket, install
 * type. Built from MP_UI_STEP_PAGE with mp_ui_choice_cards as the body.
 * Rules: the question as the lead line; one card may be tagged (Recommended); a card that cannot be chosen is
 * disabled (dimmed, skipped). Short texts only (owner): with 2 / 3 / 4 cards a title fits 15 / 9 / 6 characters and a
 * line or tag 21 / 12 / 8 (docs/COMPONENTS.md, Choice cards); more words, or more than four answers, belong in a list.
 * Copy this file into a screen, rename choice_page() and its model, fill the cards; keep the frame.
 * choice_page_view() returns true when a card was chosen (s->focused is its index).
 * The stories at the end are two cards and four cards at their limits: keep them passing (mp-ui-stories check). */
#include "story.h"

typedef struct choice_page {
  const char *title;
  uint16_t icon;
  const mp_ui_step_line *lines;
  unsigned line_count;
  const mp_ui_choice_card *cards;
  unsigned count; /* 2 to 4 */
  unsigned steps, step;
  const char *info;
  /* the screen's state */
  unsigned focused;
} choice_page;

static bool choice_page_view(mp_ui *ui, choice_page *s) {
  bool chosen = false;
  mp_ui_step_event ev = MP_UI_STEP_NONE;
  MP_UI_STEP_PAGE(ui, "page", ev, .title = s->title, .icon = s->icon, .lines = s->lines, .line_count = s->line_count,
                  .body = true, .steps = s->steps, .step = s->step, .back = "Back", .info = s->info) {
    chosen = mp_ui_choice_cards(ui, "cards", s->cards, s->count, &s->focused,
                                &(mp_ui_choice_cards_props){.size = sizeof(mp_ui_choice_cards_props),
                                                            .accept = "Choose"});
  }
  (void)ev; /* back and info: handle them in your screen */
  return chosen;
}

/* ---- Stories: two cards and four cards at their limits ---- */

MP_STORY(mp_ui_step_page_begin, tpl_choice, 960, 720, "Template T9 choice page: header, the question as a line, cards, legends") {
  static const mp_ui_choice_card cards[] = {
      {.icon = MP_UI_ICON_SD_CARD, .title = "Run from card", .lines = {"Stay on the SD card", "Device unchanged"},
       .tag = "Recommended"},
      {.icon = MP_UI_ICON_HANDHELD, .title = "Install", .lines = {"Copy to the device", "Back up first"}}};
  static const mp_ui_step_line lines[] = {{"Where should MinPocket run?", MP_UI_T_MD, MP_UI_C_FG}};
  static choice_page s = {.title = "Where to run MinPocket", .icon = MP_UI_ICON_HANDHELD, .lines = lines,
                          .line_count = 1, .cards = cards, .count = 2};
  choice_page_view(ui, &s);
}

MP_STORY(mp_ui_step_page_begin, tpl_choice_worst, 960, 720, "Template T9 worst case: four cards at their text limits (title 6, lines and tag 8 characters), one disabled") {
  static const mp_ui_choice_card cards[] = {
      {.icon = MP_UI_ICON_SD_CARD, .title = "Card", .lines = {"Stays on", "the card"}, .tag = "Best"},
      {.icon = MP_UI_ICON_HANDHELD, .title = "Device", .lines = {"Copies", "Back up!"}},
      {.icon = MP_UI_ICON_DOWNLOAD, .title = "Update", .lines = {"Wi-Fi", "900 MiB"}, .disabled = true},
      {.icon = MP_UI_ICON_TOOLS, .title = "Repair", .lines = {"Keeps", "saves"}, .tag = "Advanced"}};
  static const mp_ui_step_line lines[] = {
      {"Where should MinPocket run? You can change this later from Settings, System, Storage.", MP_UI_T_MD, MP_UI_C_FG}};
  static choice_page s = {.title = "Where to run MinPocket", .icon = MP_UI_ICON_HANDHELD, .lines = lines,
                          .line_count = 1, .cards = cards, .count = 4, .steps = 6, .step = 4, .info = "Help"};
  choice_page_view(ui, &s);
}
