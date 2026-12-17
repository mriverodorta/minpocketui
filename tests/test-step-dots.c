/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Step dots (2.9.0, MP_UI_FEATURE_STEP_DOTS): sizes from the space scale, the lit bar over the current dot, a change
 * of current slides the bar and then the engine sleeps, never focusable; busy moves 1-2-3 every 400 ms and stops with
 * reduced motion (middle lit). */
#include <minpocket/ui/ui.h>

#include <stdio.h>

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);                                         \
      return 1;                                                                                                        \
    }                                                                                                                  \
  } while (0)

static uint8_t mode, count = 5, current = 2;
static mp_ui_id dots;

static void declare(mp_ui *ui, void *user) {
  (void)user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
    MP_UI_ROW(ui, "body", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .focus = MP_UI_FOCUSABLE) {}
    dots = mp_ui_id_of(ui, "dots", 0);
    mp_ui_step_dots(ui, "dots",
                    &(mp_ui_step_dots_props){.size = sizeof(mp_ui_step_dots_props), .mode = mode, .count = count,
                                             .current = current});
  }
}

static int box(mp_ui *ui, const char *key, unsigned index, mp_ui_rect *r) {
  return mp_ui_element_box(ui, mp_ui_id_child(dots, key, index), r);
}

/* x of the bar relative to the row. */
static int bar_x(mp_ui *ui) {
  mp_ui_rect row, bar;
  if (mp_ui_element_box(ui, dots, &row) || box(ui, "bar", 0, &bar))
    return -1000;
  return bar.x - row.x;
}

/* Pixels of the accent colour in a full render. */
static uint32_t frame[960 * 720];
static long accent_pixels(mp_ui *ui) {
  mp_ui_target target = {.size = sizeof(target), .pixels = frame, .width = 960, .height = 720, .stride = 960};
  if (mp_ui_render(ui, &target, NULL, 0) < 0)
    return -1;
  uint32_t accent = mp_ui_theme_color(mp_ui_theme_default(), MP_UI_C_ACCENT) & 0xffffffu;
  long n = 0;
  for (size_t i = 0; i < sizeof(frame) / sizeof(frame[0]); ++i)
    n += (frame[i] & 0xffffffu) == accent;
  return n;
}

/* Steps until the engine sleeps; returns how many steps it took, or -1. */
static int settle(mp_ui *ui, uint64_t *now) {
  for (int i = 0; i < 100; ++i) {
    int64_t due = mp_ui_step(ui, declare, NULL, *now);
    if (due == MP_UI_IDLE)
      return i;
    *now += (uint64_t)(due > 0 ? due : 1);
  }
  return -1;
}

int main(void) {
  CHECK(mp_ui_has(MP_UI_FEATURE_STEP_DOTS));
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 960, .height = 720});
  CHECK(ui);
  uint64_t now = 1000000;
  CHECK(settle(ui, &now) >= 0);

  /* Steps: five 12 px dots 16 apart, the current one 18 wide, the bar over it; 4 * 28 + 18 = 130 wide. */
  mp_ui_rect row, d, bar;
  CHECK(mp_ui_element_box(ui, dots, &row) == 0 && row.w == 130 && row.h == 12);
  CHECK(box(ui, "dot", 0, &d) == 0 && d.w == 12 && d.x == row.x);
  CHECK(box(ui, "dot", 2, &d) == 0 && d.w == 18 && d.x == row.x + 56);
  CHECK(box(ui, "dot", 3, &d) == 0 && d.w == 12 && d.x == row.x + 56 + 18 + 16);
  CHECK(box(ui, "bar", 0, &bar) == 0 && bar.w == 18 && bar.x == row.x + 56);
  CHECK(mp_ui_focused(ui) != dots);
  CHECK(accent_pixels(ui) == 18 * 12);

  /* The host moves to the next step: the bar slides over a few frames from x 56 to 84, then the engine sleeps. */
  current = 3;
  mp_ui_invalidate(ui);
  int64_t due = mp_ui_step(ui, declare, NULL, now);
  CHECK(due != MP_UI_IDLE && due <= 20000);
  CHECK(bar_x(ui) == 56);
  now += 80000;
  mp_ui_step(ui, declare, NULL, now);
  int mid = bar_x(ui);
  CHECK(mid > 56 && mid < 84);
  int steps = settle(ui, &now);
  CHECK(steps >= 1 && steps <= 12);
  CHECK(bar_x(ui) == 84);
  CHECK(box(ui, "dot", 3, &d) == 0 && d.w == 18);
  CHECK(box(ui, "dot", 2, &d) == 0 && d.w == 12);

  /* Reduced motion: the bar jumps and nothing wakes. */
  mp_ui_set_reduced_motion(ui, true);
  current = 0;
  mp_ui_invalidate(ui);
  CHECK(mp_ui_step(ui, declare, NULL, now += 1000) == MP_UI_IDLE);
  CHECK(bar_x(ui) == 0);
  mp_ui_set_reduced_motion(ui, false);

  /* Current past the end is clamped; count 0 draws nothing. */
  current = 9;
  mp_ui_invalidate(ui);
  CHECK(settle(ui, &now) >= 0 && bar_x(ui) == 4 * 28);
  count = 0;
  mp_ui_invalidate(ui);
  CHECK(settle(ui, &now) >= 0);
  CHECK(accent_pixels(ui) == 0);

  /* Busy: three dots, the lit one at the 400 ms step; it wakes for the next step only. */
  mode = MP_UI_STEP_DOTS_BUSY;
  count = 0;
  now = 4000000; /* step 10: 10 % 3 = slot 1 */
  mp_ui_invalidate(ui);
  due = mp_ui_step(ui, declare, NULL, now);
  CHECK(mp_ui_element_box(ui, dots, &row) == 0 && row.w == 2 * 28 + 18);
  CHECK(bar_x(ui) == 28);
  CHECK(due > 0 && due <= 400000);
  now = 4400000;
  mp_ui_step(ui, declare, NULL, now);
  CHECK(bar_x(ui) == 56);
  now = 4800000;
  mp_ui_step(ui, declare, NULL, now);
  CHECK(bar_x(ui) == 0);

  /* Busy with reduced motion: the middle dot stays lit and the engine sleeps. */
  mp_ui_set_reduced_motion(ui, true);
  now = 5000000;
  CHECK(mp_ui_step(ui, declare, NULL, now) == MP_UI_IDLE);
  CHECK(bar_x(ui) == 28);
  CHECK(mp_ui_step(ui, declare, NULL, now += 1000000) == MP_UI_IDLE);
  CHECK(bar_x(ui) == 28);

  mp_ui_destroy(ui);
  printf("step-dots: OK\n");
  return 0;
}
