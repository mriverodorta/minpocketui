/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Focus wrap (2.6.0, MP_UI_FEATURE_FOCUS_WRAP): Up/Down wrap on the rail and inside a page, and never leave the
 * page for the rail; Left/Right still cross between them. */
#include <minpocket/ui/ui.h>

#include <stdio.h>

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);                                         \
      return 1;                                                                                                        \
    }                                                                                                                  \
  } while (0)

static const mp_ui_rail_item cats[] = {{"One", 0, NULL}, {"Two", 0, NULL}, {"Three", 0, NULL}};
static unsigned category;
static mp_ui_id item[3], row[4];

static void declare(mp_ui *ui, void *user) {
  (void)user;
  MP_UI_ROW(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
    mp_ui_id page = mp_ui_id_of(ui, "page", 0);
    mp_ui_id rail = mp_ui_id_of(ui, "rail", 0);
    mp_ui_rail(ui, "rail", &category, cats, 3, page);
    MP_UI_PAGE(ui, "page", rail, .title = "Page") {
      for (unsigned i = 0; i < 4; ++i) {
        row[i] = mp_ui_id_of(ui, "row", i);
        mp_ui_open(ui, "row", i, &(mp_ui_style){.w = MP_UI_GROW(1), .h = MP_UI_PX(40), .focus = MP_UI_FOCUSABLE});
        mp_ui_close(ui);
      }
    }
  }
}

static void press(mp_ui *ui, uint64_t *now, mp_ui_action a) {
  mp_ui_input(ui, a, true, *now += 1000);
  mp_ui_step(ui, declare, NULL, *now);
  mp_ui_input(ui, a, false, *now += 1000);
  mp_ui_step(ui, declare, NULL, *now);
}

static int index_of(const mp_ui_id *ids, unsigned n, mp_ui_id id) {
  for (unsigned i = 0; i < n; ++i)
    if (ids[i] == id)
      return (int)i;
  return -1;
}

int main(void) {
  CHECK(mp_ui_has(MP_UI_FEATURE_FOCUS_WRAP));
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 960, .height = 720});
  CHECK(ui);
  uint64_t now = 1000000;
  for (int i = 0; i < 5; ++i)
    mp_ui_step(ui, declare, NULL, now += 33333);
  mp_ui_id first = mp_ui_focused(ui);
  CHECK(category == 0 && first);
  item[0] = first;
  press(ui, &now, MP_UI_ACT_DOWN);
  item[1] = mp_ui_focused(ui);
  CHECK(category == 1);
  press(ui, &now, MP_UI_ACT_DOWN);
  item[2] = mp_ui_focused(ui);
  CHECK(category == 2);
  press(ui, &now, MP_UI_ACT_DOWN); /* last -> first */
  CHECK(category == 0 && mp_ui_focused(ui) == item[0]);
  press(ui, &now, MP_UI_ACT_UP); /* first -> last */
  CHECK(category == 2 && mp_ui_focused(ui) == item[2]);

  press(ui, &now, MP_UI_ACT_ACCEPT); /* Open: into the page */
  CHECK(mp_ui_focused(ui) == row[0]);
  press(ui, &now, MP_UI_ACT_UP); /* top row -> last row, not the rail */
  CHECK(mp_ui_focused(ui) == row[3]);
  CHECK(category == 2);
  press(ui, &now, MP_UI_ACT_DOWN); /* last row -> top row */
  CHECK(mp_ui_focused(ui) == row[0]);
  press(ui, &now, MP_UI_ACT_DOWN);
  CHECK(mp_ui_focused(ui) == row[1]);
  press(ui, &now, MP_UI_ACT_LEFT); /* Left still returns to the rail */
  CHECK(index_of(item, 3, mp_ui_focused(ui)) == 2);
  mp_ui_destroy(ui);
  printf("focus wrap: ok\n");
  return 0;
}
