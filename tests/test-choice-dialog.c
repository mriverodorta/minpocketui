/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Choice dialog (2.14.1): a short list keeps its size; a list longer than the screen keeps the title fixed and
 * scrolls the choices, so the dialog never leaves the screen and the focused last choice is in view. The choices keep
 * their path (dialog/panel/choice), which hosts focus by. */
#include <minpocket/ui/ui.h>

#include <stdio.h>

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);                                         \
      return 1;                                                                                                        \
    }                                                                                                                  \
  } while (0)

static unsigned count;
static bool open_ = true;
static int value;
static mp_ui_choice choices[16];
static char labels[16][4];

static void declare(mp_ui *ui, void *user) {
  (void)user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG) {
    mp_ui_choice_dialog(ui, "dialog", &open_, "Priority", &value, choices, count);
  }
}

static int check(unsigned n) {
  count = n;
  open_ = true;
  value = (int)n - 1; /* the last choice opens focused */
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 960, .height = 720});
  CHECK(ui);
  uint64_t now = 1000000;
  for (int i = 0; i < 40; ++i)
    mp_ui_step(ui, declare, NULL, now += 33333);
  mp_ui_id dialog = mp_ui_id_child(mp_ui_id_of(ui, "root", 0), "dialog", 0);
  mp_ui_id panel = mp_ui_id_child(dialog, "panel", 0), last = mp_ui_id_child(panel, "choice", n - 1);
  mp_ui_rect head = {0}, box = {0}, focus = {0};
  CHECK(mp_ui_element_box(ui, mp_ui_id_child(dialog, "heading", 0), &head) == 0);
  CHECK(mp_ui_element_box(ui, panel, &box) == 0);
  CHECK(mp_ui_element_box(ui, last, &focus) == 0);
  CHECK(mp_ui_focused(ui) == last);
  CHECK(head.y >= 0 && head.y + head.h == box.y && box.y + box.h <= 720); /* title fixed above, all on screen */
  CHECK(focus.y >= box.y && focus.y + focus.h <= box.y + box.h);          /* the focused choice is in view */
  CHECK(head.y >= 32 && box.y + box.h <= 720 - 32); /* 2.15.0: a margin above and below, however many choices */
  CHECK(mp_ui_layout_issues(ui, NULL, 0) == 0);
  mp_ui_destroy(ui);
  return 0;
}

int main(void) {
  for (int i = 0; i < 16; ++i) {
    snprintf(labels[i], sizeof labels[i], "%d", i);
    choices[i] = (mp_ui_choice){.label = labels[i], .value = i};
  }
  if (check(3) || check(11) || check(16))
    return 1;
  puts("choice-dialog ok");
  return 0;
}
