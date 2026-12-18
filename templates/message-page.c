/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Template T8, message page: a full-screen result or warning with one or two actions. Used by: welcome, "you are all
 * set", no update, storage almost full. Built from MP_UI_STEP_PAGE with a picture icon and lead lines, no body.
 * Rules: the icon in the tone of the news (success, warning, danger); a title line, then an explanation; at most two
 * actions (accept and back).
 * Copy this file into a screen, rename message_page() and its model; keep the frame. Handle the returned
 * mp_ui_step_event in your screen.
 * The stories at the end are its usual state and its worst case: keep them passing (mp-ui-stories check). */
#include "story.h"

typedef struct message_page {
  const char *title;
  uint16_t picture_icon;
  uint8_t picture_tone;
  const mp_ui_step_line *lines;
  unsigned line_count;
  const char *accept, *back;
} message_page;

static mp_ui_step_event message_page_view(mp_ui *ui, const message_page *m) {
  mp_ui_step_event ev = MP_UI_STEP_NONE;
  MP_UI_STEP_PAGE(ui, "page", ev, .title = m->title, .picture_icon = m->picture_icon,
                  .picture_tone = m->picture_tone, .lines = m->lines, .line_count = m->line_count,
                  .accept = m->accept, .back = m->back) {
  }
  return ev;
}

/* ---- Stories: the usual state and the worst case ---- */

MP_STORY(mp_ui_step_page_begin, tpl_message, 960, 720, "Template T8 message page: a big icon, two lines, one action") {
  static const mp_ui_step_line lines[] = {{"No update available", MP_UI_T_MD, MP_UI_C_FG},
                                          {"MinPocket 0.8.27 is up to date", MP_UI_T_SM, MP_UI_C_INFO}};
  static const message_page m = {.title = "Updates", .picture_icon = MP_UI_ICON_CHECK,
                                 .picture_tone = MP_UI_C_SUCCESS, .lines = lines, .line_count = 2, .accept = "Done"};
  message_page_view(ui, &m);
}

MP_STORY(mp_ui_step_page_begin, tpl_message_worst, 960, 720, "Template T8 worst case: a warning with long lines and two actions") {
  static const mp_ui_step_line lines[] = {
      {"The games card is almost full", MP_UI_T_MD, MP_UI_C_FG},
      {"Only 12 MiB are left on the games card. New saves and screenshots may fail until you free some space; "
       "the File Manager can show what takes the most room.",
       MP_UI_T_SM, MP_UI_C_FG_MUTED}};
  static const message_page m = {.title = "Storage", .picture_icon = MP_UI_ICON_WARNING,
                                 .picture_tone = MP_UI_C_WARNING, .lines = lines, .line_count = 2,
                                 .accept = "Open File Manager", .back = "Later"};
  message_page_view(ui, &m);
}
