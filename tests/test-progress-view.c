/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Progress view (2.5.0, MP_UI_FEATURE_PROGRESS_VIEW): running it holds focus and ignores Accept; when it ends focus
 * moves to its button, which answers Accept once; without an action there is no button; a busy bar runs. */
#include <minpocket/ui/ui.h>

#include <stdio.h>

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);                                         \
      return 1;                                                                                                        \
    }                                                                                                                  \
  } while (0)

static uint8_t state;
static int percent = 40, pressed, backs;
static const char *action = "Restart now";
static const char *message = "Restart to use it.";
static mp_ui_id view;

static void declare(mp_ui *ui, void *user) {
  (void)user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
    mp_ui_handles(ui, MP_UI_ACT_BACK, "Done");
    if (mp_ui_took(ui, MP_UI_ACT_BACK))
      backs++;
    view = mp_ui_id_of(ui, "view", 0);
    if (mp_ui_progress_view(ui, "view",
                            &(mp_ui_progress_view_props){.size = sizeof(mp_ui_progress_view_props), .state = state,
                                                         .title = "Writing system", .subtitle = "Version 0.1.0",
                                                         .percent = percent, .hint = "Keep the device on.",
                                                         .message = message, .action = action}))
      pressed++;
  }
}

static void press(mp_ui *ui, mp_ui_action action_id, uint64_t *now) {
  mp_ui_input(ui, action_id, true, *now += 1000);
  mp_ui_step(ui, declare, NULL, *now);
  mp_ui_input(ui, action_id, false, *now += 1000);
  mp_ui_step(ui, declare, NULL, *now);
}

/* The host changed what it declares: it says so, then lets the engine run a few frames. */
static void settle(mp_ui *ui, uint64_t *now) {
  mp_ui_invalidate(ui);
  for (int i = 0; i < 4; ++i)
    mp_ui_step(ui, declare, NULL, *now += 33333);
}

int main(void) {
  CHECK(mp_ui_has(MP_UI_FEATURE_PROGRESS_VIEW));
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 960, .height = 720});
  CHECK(ui);
  uint64_t now = 1000000;
  settle(ui, &now);
  mp_ui_id button = mp_ui_id_child(mp_ui_id_child(view, "middle", 0), "action", 0);
  /* Running: the view has focus, Accept does nothing, Back goes on to the screen. */
  CHECK(mp_ui_focused(ui) == view);
  press(ui, MP_UI_ACT_ACCEPT, &now);
  CHECK(pressed == 0);
  press(ui, MP_UI_ACT_BACK, &now);
  CHECK(backs == 1);
  /* Busy bar: no percentage, still declared without errors. */
  percent = -1;
  settle(ui, &now);
  CHECK(mp_ui_last_error(ui) == 0);
  /* Done: focus on the button, Accept presses it once. */
  state = MP_UI_PROGRESS_DONE;
  settle(ui, &now);
  CHECK(mp_ui_focused(ui) == button);
  press(ui, MP_UI_ACT_ACCEPT, &now);
  CHECK(pressed == 1);
  settle(ui, &now);
  CHECK(pressed == 1);
  /* Failed without an action: no button, focus back on the view. */
  state = MP_UI_PROGRESS_FAILED;
  action = NULL;
  settle(ui, &now);
  CHECK(mp_ui_focused(ui) == view);
  press(ui, MP_UI_ACT_ACCEPT, &now);
  CHECK(pressed == 1);
  /* 2.21.1: a word wider than the column (a path) breaks inside it: one line more, in the column, nothing cut */
  mp_ui_rect one, two, column;
  mp_ui_id middle = mp_ui_id_child(view, "middle", 0), text = mp_ui_id_child(middle, "message", 0);
  CHECK(mp_ui_element_box(ui, text, &one) == 0);
  message = "MinPocket-Backup/20261221-182214";
  settle(ui, &now);
  CHECK(mp_ui_element_box(ui, text, &two) == 0 && mp_ui_element_box(ui, middle, &column) == 0);
  CHECK(two.h == 2 * one.h && two.x >= column.x && two.x + two.w <= column.x + column.w);
  CHECK(mp_ui_layout_issues(ui, NULL, 0) == 0);
  mp_ui_destroy(ui);
  return 0;
}
