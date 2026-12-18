/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Template T7, task progress: a long task the user waits for, then its result. Used by: restore, update, artwork
 * download, copying. Built from mp_ui_progress_view (running, done, failed).
 * Rules: say what is happening, how far, and what to keep doing ("Keep the device on."); a failure says what was and
 * was not changed and offers one way out. The message wraps to six lines, then ends in dots: say the most important
 * part first.
 * Copy this file into a screen, rename task_progress() and its model, and update state, percent and message as the
 * task runs; keep the frame. task_progress_view() returns true when the button was pressed.
 * The stories at the end are its running state and its worst failure: keep them passing (mp-ui-stories check). */
#include "story.h"

typedef struct task_progress {
  mp_ui_progress_state state;
  const char *title, *subtitle;
  int percent; /* < 0: busy, no percentage */
  const char *hint, *message, *action;
} task_progress;

static bool task_progress_view(mp_ui *ui, const task_progress *t) {
  bool pressed = false;
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG) {
    pressed = mp_ui_progress_view(ui, "progress",
                                  &(mp_ui_progress_view_props){.size = sizeof(mp_ui_progress_view_props),
                                                               .state = t->state, .title = t->title,
                                                               .subtitle = t->subtitle, .percent = t->percent,
                                                               .hint = t->hint, .message = t->message,
                                                               .action = t->action});
  }
  return pressed;
}

/* ---- Stories: running and the worst failure ---- */

MP_STORY(mp_ui_progress_view, tpl_progress, 960, 720, "Template T7 task progress: title, subtitle, bar, percentage, hint") {
  static const task_progress t = {.state = MP_UI_PROGRESS_RUNNING, .title = "Downloading artwork",
                                  .subtitle = "Game 124 of 2000: Harbor Lights", .percent = 6,
                                  .hint = "Keep the device on."};
  task_progress_view(ui, &t);
}

MP_STORY(mp_ui_progress_view, tpl_progress_failed, 960, 720, "Template T7 worst case: a failure longer than six lines and its way out") {
  static const task_progress t = {
      .state = MP_UI_PROGRESS_FAILED, .title = "Artwork not downloaded", .subtitle = "Stopped at game 124 of 2000",
      .message = "Nothing else was changed: the 123 games already done keep their artwork. The connection to the "
                 "artwork service was lost three times in a row. Check that Wi-Fi is on and reaches the internet, then "
                 "start the download again from the library; it goes on where it stopped. If it keeps failing the "
                 "service may be busy, so try again later today or use another network.",
      .action = "Back to the library"};
  task_progress_view(ui, &t);
}
