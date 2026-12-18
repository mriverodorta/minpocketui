/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Focus skips disabled items (2.10.0, MP_UI_FEATURE_SKIP_DISABLED, proposal 0016): Up/Down pass disabled rows, a
 * focused row that becomes disabled hands focus to the nearest enabled one, a list and a grid with an enabled callback
 * never focus a row or tile it refuses, and a row with an accept legend still opens (the legend itself is in the step-page-rows golden). */
#include <minpocket/ui/ui.h>

#include <stdio.h>

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);                                         \
      return 1;                                                                                                        \
    }                                                                                                                  \
  } while (0)

/* ---- rows ---- */
static bool row_off[5] = {false, true, true, false, false};
static mp_ui_id row_id[5];
static int opened[5];

static void rows(mp_ui *ui, void *user) {
  (void)user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .focus = MP_UI_FOCUS_GROUP | MP_UI_FOCUS_WRAP) {
    for (int i = 0; i < 5; ++i) {
      char key[4] = {'r', (char)('0' + i), 0};
      row_id[i] = mp_ui_id_of(ui, key, 0);
      mp_ui_row_props p = {.size = sizeof p, .disabled = row_off[i], .accept = i == 4 ? "Next" : NULL};
      if (mp_ui_nav_row(ui, key, key, NULL, &p))
        opened[i]++;
    }
  }
}

static void step(mp_ui *ui, mp_ui_declare_fn fn, uint64_t *now) { mp_ui_step(ui, fn, NULL, *now += 33333); }

static void press(mp_ui *ui, mp_ui_declare_fn fn, mp_ui_action a, uint64_t *now) {
  mp_ui_input(ui, a, true, *now += 1000);
  step(ui, fn, now);
  mp_ui_input(ui, a, false, *now += 1000);
  step(ui, fn, now);
}

/* ---- list and grid ---- */
static bool item_off[6] = {false, true, true, false, false, true};
static bool enabled(unsigned index, void *user) {
  (void)user;
  return index < 6 && !item_off[index];
}
static void nothing(mp_ui *ui, unsigned index, void *user) { (void)ui, (void)index, (void)user; }
static unsigned list_at, grid_at;
static mp_ui_id list_id;

static void list(mp_ui *ui, void *user) {
  (void)user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
    list_id = mp_ui_id_of(ui, "list", 0);
    mp_ui_list(ui, "list", 6, &list_at, nothing, NULL,
               &(mp_ui_list_props){.size = sizeof(mp_ui_list_props), .enabled = enabled});
  }
}

static void grid(mp_ui *ui, void *user) {
  (void)user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
    mp_ui_grid(ui, "grid", 6, &grid_at, nothing, NULL,
               &(mp_ui_grid_props){.size = sizeof(mp_ui_grid_props), .columns = 3, .rows = 2, .enabled = enabled});
  }
}

int main(void) {
  CHECK(mp_ui_has(MP_UI_FEATURE_SKIP_DISABLED) && mp_ui_has(MP_UI_FEATURE_ROW_ACCEPT));
  uint64_t now = 1000000;
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 640, .height = 480});
  CHECK(ui);
  for (int i = 0; i < 3; ++i)
    step(ui, rows, &now);
  CHECK(mp_ui_focused(ui) == row_id[0]);
  press(ui, rows, MP_UI_ACT_DOWN, &now); /* past r1 and r2 */
  CHECK(mp_ui_focused(ui) == row_id[3]);
  press(ui, rows, MP_UI_ACT_UP, &now);
  CHECK(mp_ui_focused(ui) == row_id[0]);
  press(ui, rows, MP_UI_ACT_UP, &now); /* wraps to the last enabled */
  CHECK(mp_ui_focused(ui) == row_id[4]);
  press(ui, rows, MP_UI_ACT_ACCEPT, &now);
  CHECK(opened[4] == 1);
  /* a focus request on a disabled row is refused */
  mp_ui_focus(ui, row_id[1]);
  step(ui, rows, &now);
  CHECK(mp_ui_focused(ui) == row_id[4]);
  /* the focused row becomes disabled: the nearest enabled one after it, else before it */
  press(ui, rows, MP_UI_ACT_UP, &now);
  CHECK(mp_ui_focused(ui) == row_id[3]);
  row_off[3] = true;
  mp_ui_invalidate(ui);
  step(ui, rows, &now);
  CHECK(mp_ui_focused(ui) == row_id[4]);
  row_off[4] = true;
  mp_ui_invalidate(ui);
  step(ui, rows, &now);
  CHECK(mp_ui_focused(ui) == row_id[0]);
  mp_ui_destroy(ui);

  /* list: 0 1x 2x 3 4 5x */
  ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 640, .height = 480});
  CHECK(ui);
  list_at = 1; /* starts on a disabled row: moved to the next enabled */
  for (int i = 0; i < 3; ++i)
    step(ui, list, &now);
  CHECK(list_at == 3 && mp_ui_focused(ui) == list_id);
  press(ui, list, MP_UI_ACT_DOWN, &now);
  CHECK(list_at == 4);
  press(ui, list, MP_UI_ACT_DOWN, &now); /* past 5, wraps to 0 */
  CHECK(list_at == 0);
  press(ui, list, MP_UI_ACT_UP, &now); /* wraps past 5 to 4 */
  CHECK(list_at == 4);
  press(ui, list, MP_UI_ACT_UP, &now);
  CHECK(list_at == 3);
  press(ui, list, MP_UI_ACT_UP, &now); /* past 2 and 1 */
  CHECK(list_at == 0);
  /* nothing enabled: the list is not focusable */
  bool saved[6];
  for (int i = 0; i < 6; ++i)
    saved[i] = item_off[i], item_off[i] = true;
  mp_ui_invalidate(ui);
  step(ui, list, &now);
  CHECK(mp_ui_focused(ui) != list_id);
  for (int i = 0; i < 6; ++i)
    item_off[i] = saved[i];
  mp_ui_destroy(ui);

  /* grid, 3 columns: [0 1x 2x] [3 4 5x] */
  ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 640, .height = 480});
  CHECK(ui);
  for (int i = 0; i < 3; ++i)
    step(ui, grid, &now);
  CHECK(grid_at == 0);
  press(ui, grid, MP_UI_ACT_RIGHT, &now); /* past 1 and 2 */
  CHECK(grid_at == 3);
  press(ui, grid, MP_UI_ACT_RIGHT, &now);
  CHECK(grid_at == 4);
  press(ui, grid, MP_UI_ACT_RIGHT, &now); /* 5 is disabled: no move */
  CHECK(grid_at == 4);
  press(ui, grid, MP_UI_ACT_UP, &now); /* 1 is disabled: the column wraps back to 4, so no move */
  CHECK(grid_at == 4);
  press(ui, grid, MP_UI_ACT_LEFT, &now);
  CHECK(grid_at == 3);
  press(ui, grid, MP_UI_ACT_UP, &now);
  CHECK(grid_at == 0);
  mp_ui_destroy(ui);
  return 0;
}
