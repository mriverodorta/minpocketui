/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Template T6, wizard step: one step of a short sequence with a body (a list or setting rows) under the lead lines.
 * Used by: the first-run wizard (Wi-Fi, date and time, updates), the installer. Built from MP_UI_STEP_PAGE with a body,
 * mp_ui_list or setting rows.
 * Rules: one question or status per step; an error goes in the lead line in the danger colour and the body keeps its
 * place under it; the header and footer (step dots, legends) never move, only the body scrolls.
 * Copy this file into a screen, rename wizard_step() and its model, fill body(); keep the frame. Handle the returned
 * mp_ui_step_event (back, info, accept) in your screen.
 * The stories at the end are a list body, a rows body and the worst case: keep them passing (mp-ui-stories check). */
#include "story.h"

#include <stdio.h>

typedef struct wizard_step {
  const char *title;
  uint16_t icon;
  const mp_ui_step_line *lines; /* lead lines: the question, a clock, or an error in the danger colour */
  unsigned line_count, lines_beside;
  const char *status;
  unsigned steps, step;
  const char *info;
  void (*body)(mp_ui *ui, struct wizard_step *s);
  /* the screen's state */
  unsigned focused;
  bool automatic;
  unsigned networks;
} wizard_step;

static mp_ui_step_event wizard_step_view(mp_ui *ui, wizard_step *s) {
  mp_ui_step_event ev = MP_UI_STEP_NONE;
  MP_UI_STEP_PAGE(ui, "page", ev, .title = s->title, .icon = s->icon, .lines = s->lines, .line_count = s->line_count,
                  .lines_beside = s->lines_beside, .status = s->status, .body = true, .steps = s->steps,
                  .step = s->step, .back = "Back", .info = s->info) {
    s->body(ui, s);
  }
  return ev;
}

/* ---- Stories: a list body, a rows body and the worst case ---- */

static void network_row(mp_ui *ui, unsigned index, void *user) {
  (void)user;
  char name[48];
  snprintf(name, sizeof name, index ? "Network %02u with a long name" : "Thirty-two characters long SSID", index);
  mp_ui_list_item(ui, &(mp_ui_list_item_props){.size = sizeof(mp_ui_list_item_props), .icon = MP_UI_ICON_WIFI,
                                                .title = name, .detail = index % 3 ? "Secured" : "Open",
                                                .detail_width = 120});
}

static void network_list(mp_ui *ui, wizard_step *s) {
  mp_ui_list(ui, "networks", s->networks, &s->focused, network_row, s,
             &(mp_ui_list_props){.size = sizeof(mp_ui_list_props), .accept = "Join"});
}

static void time_rows(mp_ui *ui, wizard_step *s) {
  mp_ui_switch_row(ui, "auto", "Set time automatically", &s->automatic, NULL);
  mp_ui_nav_row(ui, "zone", "Timezone", "America/New_York", NULL);
  mp_ui_nav_row(ui, "display", "Clock display", "12-hour", NULL);
  mp_ui_nav_row(ui, "next", "Next", NULL, NULL);
}

MP_STORY(mp_ui_step_page_begin, tpl_step_list, 960, 720, "Template T6 wizard step: header, lead line, a list body, step dots and legends") {
  static const mp_ui_step_line lines[] = {{"Choose your network", MP_UI_T_MD, MP_UI_C_FG}};
  static wizard_step s = {.title = "Wi-Fi", .icon = MP_UI_ICON_WIFI, .lines = lines, .line_count = 1, .steps = 4,
                          .body = network_list, .networks = 12};
  wizard_step_view(ui, &s);
}

MP_STORY(mp_ui_step_page_begin, tpl_step_rows, 960, 720, "Template T6 with rows: a big clock, a status line, setting rows as the body") {
  static const mp_ui_step_line lines[] = {{"12:59 PM", MP_UI_T_LG, MP_UI_C_FG}, {"2026-12-18", MP_UI_T_LG, MP_UI_C_FG}};
  static wizard_step s = {.title = "Date and time", .icon = MP_UI_ICON_CLOCK, .lines = lines, .line_count = 2,
                          .lines_beside = 2, .status = "Getting the time from the network", .steps = 4, .step = 1,
                          .body = time_rows, .automatic = true};
  wizard_step_view(ui, &s);
}

MP_STORY(mp_ui_step_page_begin, tpl_step_worst, 960, 720, "Template T6 worst case: a four-line failure above 48 networks, scrolled to the end") {
  static const mp_ui_step_line lines[] = {
      {"Could not join the network: the password was not accepted by the access point after several tries; check it "
       "and try again please now",
       MP_UI_T_MD, MP_UI_C_DANGER}};
  static wizard_step s = {.title = "Wi-Fi", .icon = MP_UI_ICON_WIFI, .lines = lines, .line_count = 1, .steps = 4,
                          .info = "Scan again", .body = network_list, .networks = 48, .focused = 47};
  wizard_step_view(ui, &s);
}
