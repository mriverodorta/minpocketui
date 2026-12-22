/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Choice cards (2.10.0): a centred row of 2 to 4 cards for a choice a screen asks once. */
#include "story.h"

static unsigned two_focused;
static unsigned four_focused;
static unsigned off_focused;

MP_STORY(mp_ui_choice_cards, two, 960, 480, "Two cards: the first, recommended and focused, is the light block") {
  static const mp_ui_choice_card cards[] = {
      {.icon = MP_UI_ICON_SD_CARD, .title = "Run from card", .lines = {"Stay on the SD card", "Device unchanged"},
       .tag = "Recommended"},
      {.icon = MP_UI_ICON_HANDHELD, .title = "Install", .lines = {"Copy to the device", "Back up first"}}};
  MP_STORY_FRAME(ui) {
    mp_ui_choice_cards(ui, "cards", cards, 2, &two_focused, NULL);
  }
}

MP_STORY(mp_ui_choice_cards, second_focused, 960, 480, "Two cards with the second focused after pressing Right") {
  static const mp_ui_choice_card cards[] = {
      {.icon = MP_UI_ICON_SD_CARD, .title = "Run from card", .lines = {"Stay on the SD card", "Device unchanged"},
       .tag = "Recommended"},
      {.icon = MP_UI_ICON_HANDHELD, .title = "Install", .lines = {"Copy to the device", "Back up first"}}};
  static unsigned focused;
  MP_STORY_FRAME(ui) {
    if (mp_ui_choice_cards(ui, "cards", cards, 2, &focused,
                           &(mp_ui_choice_cards_props){.size = sizeof(mp_ui_choice_cards_props), .accept = "Install"}))
      mp_story_action("cards", "accepted card %u", focused);
  }
}
MP_STORY_SCRIPT(mp_ui_choice_cards, second_focused) { mp_story_press(story, MP_UI_ACT_RIGHT); }

MP_STORY(mp_ui_choice_cards, four_flexible, 960, 480, "Four flexible cards sharing the row, each with its own tag or none") {
  static const mp_ui_choice_card cards[] = {
      {.icon = MP_UI_ICON_SD_CARD, .title = "Card", .lines = {"Keep SD", "No change"}, .tag = "Best"},
      {.icon = MP_UI_ICON_HANDHELD, .title = "Device", .lines = {"Copy over", "Back up"}},
      {.icon = MP_UI_ICON_WIFI, .title = "Online", .lines = {"Download", "420 MB"}, .tag = "Wi-Fi"},
      {.icon = MP_UI_ICON_CLOCK, .title = "Later", .lines = {"Ask again", NULL}}};
  MP_STORY_FRAME(ui) {
    mp_ui_choice_cards(ui, "cards", cards, 4, &four_focused, NULL);
  }
}

MP_STORY(mp_ui_choice_cards, disabled_card, 960, 480, "Three cards, the middle one disabled and dimmed; focus skips it") {
  static const mp_ui_choice_card cards[] = {
      {.icon = MP_UI_ICON_SD_CARD, .title = "Run from card", .lines = {"Stay on the SD card", "Device unchanged"}},
      {.icon = MP_UI_ICON_HANDHELD, .title = "Install", .lines = {"Copy to the device", "Back up first"},
       .tag = "Coming soon", .disabled = true},
      {.icon = MP_UI_ICON_GAMEPAD, .title = "Play now", .lines = {"Open the game library", NULL}}};
  MP_STORY_FRAME(ui) {
    mp_ui_choice_cards(ui, "cards", cards, 3, &off_focused, NULL);
  }
}
MP_STORY_SCRIPT(mp_ui_choice_cards, disabled_card) { mp_story_press(story, MP_UI_ACT_RIGHT); }

MP_STORY(mp_ui_choice_cards, uneven_lines, 960, 480, "Cards with different lines share the tallest one's height") {
  static const mp_ui_choice_card cards[] = {
      {.icon = MP_UI_ICON_SD_CARD, .title = "Run from card", .lines = {"Stay on the SD card", "Install unfinished"}},
      {.icon = MP_UI_ICON_HANDHELD, .title = "Install", .lines = {"Finish the install", "Backup kept"},
       .tag = "Continue"}};
  static unsigned focused;
  MP_STORY_FRAME(ui) {
    mp_ui_choice_cards(ui, "cards", cards, 2, &focused, NULL);
  }
}
