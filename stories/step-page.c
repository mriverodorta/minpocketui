/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Step page (2.10.0): a full-screen page of a first-run wizard or installer. */
#include "story.h"

MP_STORY(mp_ui_step_page_begin, loading, 960, 720, "A start page: title, busy dots under it, step dots hidden, Start legend") {
  mp_ui_step_event ev = MP_UI_STEP_NONE;
  MP_UI_STEP_PAGE(ui, "page", ev, .title = "First-time setup", .busy = true, .accept = "Start") {
  }
  (void)ev;
}

MP_STORY(mp_ui_step_page_begin, done_check, 960, 720, "A finished step: the large success check, two lines, step dots and legends") {
  static const mp_ui_step_line lines[] = {{"No update available", MP_UI_T_MD, MP_UI_C_FG},
                                          {"MinPocket is up to date", MP_UI_T_SM, MP_UI_C_INFO}};
  mp_ui_step_event ev = MP_UI_STEP_NONE;
  MP_UI_STEP_PAGE(ui, "page", ev, .title = mp_story_text("title", "Updates"), .picture_icon = MP_UI_ICON_CHECK,
                  .picture_tone = MP_UI_C_SUCCESS, .lines = lines, .line_count = 2,
                  .steps = (unsigned)mp_story_int("steps", 4, 0, 10), .step = (unsigned)mp_story_int("step", 2, 0, 9),
                  .accept = mp_story_text("accept", "Next"), .back = mp_story_text("back", "Back")) {
  }
  (void)ev;
}

static void network_row(mp_ui *ui, unsigned index, void *user) {
  static const char *const names[] = {"Home", "Office (out of range)", "Cafe", "Library", "Neighbours", "Guest",
                                      "Workshop 2.4 GHz", "Workshop 5 GHz", "Garden", "Kitchen", "Hotel Lobby", "Bus", "Attic", "Basement", "Studio", "Balcony", "Garage", "Shed", "Porch", "Loft"};
  (void)user;
  mp_ui_list_item(ui, &(mp_ui_list_item_props){.size = sizeof(mp_ui_list_item_props), .icon = MP_UI_ICON_WIFI,
                                               .title = names[index], .detail = index == 1 ? NULL : "Secured",
                                               .disabled = index == 1});
}

static bool network_enabled(unsigned index, void *user) {
  (void)user;
  return index != 1;
}

MP_STORY(mp_ui_step_page_begin, wifi_list, 960, 720, "A body page: header with icon, a scrolling list of 20 networks scrolled down with the scrollbar, one out of range and skipped") {
  static unsigned network;
  mp_ui_step_event ev = MP_UI_STEP_NONE;
  MP_UI_STEP_PAGE(ui, "page", ev, .title = "Wi-Fi", .icon = MP_UI_ICON_WIFI, .body = true, .steps = 4, .step = 0,
                  .back = "Back") {
    mp_ui_list(ui, "networks", 20, &network, network_row, NULL,
               &(mp_ui_list_props){.size = sizeof(mp_ui_list_props), .accept = "Join", .enabled = network_enabled});
  }
  (void)ev;
}
MP_STORY_SCRIPT(mp_ui_step_page_begin, wifi_list) {
  for (int i = 0; i < 14; ++i)
    mp_story_press(story, MP_UI_ACT_DOWN);
}

MP_STORY(mp_ui_step_page_begin, clock_and_status, 960, 720, "Lines side by side (a clock and its date), a status line and the Info legend") {
  static const mp_ui_step_line lines[] = {{"10:04", MP_UI_T_2XL, MP_UI_C_FG},
                                          {"PM", MP_UI_T_LG, MP_UI_C_FG_MUTED},
                                          {"Thursday, 17 December 2026", MP_UI_T_MD, MP_UI_C_INFO}};
  mp_ui_step_event ev = MP_UI_STEP_NONE;
  MP_UI_STEP_PAGE(ui, "page", ev, .title = "Date and time", .icon = MP_UI_ICON_CLOCK, .lines = lines,
                  .line_count = 3, .lines_beside = 2, .status = "Time set from the network, zone Europe/Madrid",
                  .steps = 4, .step = 1, .accept = "Next", .back = "Back", .info = "Why?") {
  }
  (void)ev;
}

MP_STORY(mp_ui_step_page_begin, error_lines, 960, 720, "The longest realistic lines: wrapped centred lines in danger and muted tones, 8 lines at most") {
  static const mp_ui_step_line lines[] = {
      {"The update could not be installed", MP_UI_T_LG, MP_UI_C_DANGER},
      {"The SD card was removed while the files were being copied, so the new version is incomplete.", MP_UI_T_MD, MP_UI_C_FG},
      {"Put the card back and try again. Your games and saves were not touched.", MP_UI_T_SM, MP_UI_C_FG_MUTED}};
  mp_ui_step_event ev = MP_UI_STEP_NONE;
  MP_UI_STEP_PAGE(ui, "page", ev, .title = "Updates", .icon = MP_UI_ICON_WARNING, .lines = lines, .line_count = 3,
                  .steps = 4, .step = 2, .accept = "Try again", .back = "Skip") {
  }
  (void)ev;
}
