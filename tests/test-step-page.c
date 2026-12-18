/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Step page (2.10.0, MP_UI_FEATURE_STEP_PAGE, proposal 0017): Accept, Back and Info on the page as events, a body row
 * that takes Accept itself wins, focus moves into a body that appears later and back to the page when it goes, and
 * Up/Down wrap among the body's rows. */
#include <minpocket/ui/ui.h>

#include <stdio.h>

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);                                         \
      return 1;                                                                                                        \
    }                                                                                                                  \
  } while (0)

static unsigned rows; /* body rows: 0 = none */
static int events[4], opened[3];
static mp_ui_id page, row_id[3];

static void declare(mp_ui *ui, void *user) {
  (void)user;
  static const mp_ui_step_line lines[] = {{"Looking for networks", MP_UI_T_SM, MP_UI_C_INFO}};
  page = mp_ui_id_of(ui, "page", 0);
  mp_ui_step_event ev;
  MP_UI_STEP_PAGE(ui, "page", ev, .title = "Wi-Fi", .icon = MP_UI_ICON_WIFI, .busy = rows == 0, .lines = lines,
                  .line_count = 1, .body = rows > 0, .steps = 4, .step = 2, .accept = "Next", .back = "Back",
                  .info = "Help") {
    for (unsigned i = 0; i < rows; ++i) {
      char key[4] = {'n', (char)('0' + i), 0};
      row_id[i] = mp_ui_id_of(ui, key, 0);
      if (mp_ui_nav_row(ui, key, key, NULL, NULL))
        opened[i]++;
    }
  }
  events[ev]++;
}

/* 2.13.0: a page whose picture is a UI 2 icon (the done check) */
static void declare_done(mp_ui *ui, void *user) {
  (void)user;
  static const mp_ui_step_line lines[] = {{"No update available", MP_UI_T_MD, 0}};
  mp_ui_step_event ev;
  MP_UI_STEP_PAGE(ui, "done", ev, .title = "Updates", .picture_icon = MP_UI_ICON_CHECK,
                  .picture_tone = MP_UI_C_SUCCESS, .lines = lines, .line_count = 1, .accept = "Next") {}
  (void)ev;
}

static void step(mp_ui *ui, uint64_t *now) {
  int64_t due = mp_ui_step(ui, declare, NULL, *now += 33333);
  for (int i = 0; i < 5 && due != MP_UI_IDLE && due < 100000; ++i)
    due = mp_ui_step(ui, declare, NULL, *now += (uint64_t)(due > 0 ? due : 1));
}

static void press(mp_ui *ui, mp_ui_action a, uint64_t *now) {
  mp_ui_input(ui, a, true, *now += 1000);
  step(ui, now);
  mp_ui_input(ui, a, false, *now += 1000);
  step(ui, now);
}

static int count_event(mp_ui *ui, mp_ui_action a, mp_ui_step_event e, uint64_t *now) {
  int before = events[e];
  press(ui, a, now);
  return events[e] - before;
}

int main(void) {
  CHECK(mp_ui_has(MP_UI_FEATURE_STEP_PAGE));
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 960, .height = 720});
  CHECK(ui);
  uint64_t now = 1000000;
  for (int i = 0; i < 3; ++i)
    step(ui, &now);
  CHECK(mp_ui_focused(ui) == page);
  CHECK(count_event(ui, MP_UI_ACT_ACCEPT, MP_UI_STEP_ACCEPT, &now) == 1);
  CHECK(count_event(ui, MP_UI_ACT_BACK, MP_UI_STEP_BACK, &now) == 1);
  CHECK(count_event(ui, MP_UI_ACT_INFO, MP_UI_STEP_INFO, &now) == 1);
  /* the scan found networks: focus moves into the body */
  rows = 3;
  mp_ui_invalidate(ui);
  step(ui, &now);
  CHECK(mp_ui_focused(ui) == row_id[0]);
  /* the row takes Accept itself; Back still reaches the page */
  CHECK(count_event(ui, MP_UI_ACT_ACCEPT, MP_UI_STEP_ACCEPT, &now) == 0 && opened[0] == 1);
  CHECK(count_event(ui, MP_UI_ACT_BACK, MP_UI_STEP_BACK, &now) == 1);
  /* Up/Down wrap among the rows and never land on the page */
  press(ui, MP_UI_ACT_UP, &now);
  CHECK(mp_ui_focused(ui) == row_id[2]);
  press(ui, MP_UI_ACT_DOWN, &now);
  CHECK(mp_ui_focused(ui) == row_id[0]);
  press(ui, MP_UI_ACT_DOWN, &now);
  CHECK(mp_ui_focused(ui) == row_id[1]);
  /* the rows go: focus returns to the page, which takes Accept again */
  rows = 0;
  mp_ui_invalidate(ui);
  step(ui, &now);
  CHECK(mp_ui_focused(ui) == page);
  CHECK(count_event(ui, MP_UI_ACT_ACCEPT, MP_UI_STEP_ACCEPT, &now) == 1);
  mp_ui_destroy(ui);

  /* picture_icon: 192 px square in the column, between the title and the lines, nothing off the screen */
  CHECK(mp_ui_has(MP_UI_FEATURE_STEP_ICON));
  int iw = 0, ih = 0;
  CHECK(mp_ui_icon_size(MP_UI_ICON_CLOCK, &iw, &ih) == 0 && iw == 24 && ih == 24);
  ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 960, .height = 720});
  CHECK(ui);
  for (int i = 0; i < 3; ++i)
    mp_ui_step(ui, declare_done, NULL, now += 33333);
  mp_ui_id done = mp_ui_id_of(ui, "done", 0);
  mp_ui_id column = mp_ui_id_child(mp_ui_id_child(done, "middle", 0), "column", 0);
  mp_ui_rect pic = {0}, title = {0}, line = {0};
  CHECK(mp_ui_element_box(ui, mp_ui_id_child(column, "picture", 0), &pic) == 0);
  CHECK(mp_ui_element_box(ui, mp_ui_id_child(column, "title", 0), &title) == 0);
  CHECK(mp_ui_element_box(ui, mp_ui_id_child(mp_ui_id_child(column, "line", 0), "text", 0), &line) == 0);
  CHECK(pic.w == 192 && pic.h == 192);
  CHECK(title.y + title.h <= pic.y && pic.y + pic.h <= line.y);
  CHECK(pic.x + pic.w / 2 == 480);
  CHECK(mp_ui_layout_issues(ui, NULL, 0) == 0);
  mp_ui_destroy(ui);
  return 0;
}
