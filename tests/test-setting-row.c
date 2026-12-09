/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* The presentational setting row (2.0.0-pre.28): it fills its box, is not focusable, and draws the focused state it is
 * given, for every kind. */
#include <minpocket/ui/ui.h>

#include <stdio.h>
#include <string.h>

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);                                         \
      return 1;                                                                                                        \
    }                                                                                                                  \
  } while (0)

static mp_ui_id rows_id[5];
static void declare(mp_ui *ui, void *user) {
  (void)user;
  static const mp_ui_setting_row_props props[5] = {
      {.kind = MP_UI_SETTING_ROW_VALUE, .value_text = "1.2.3"},
      {.kind = MP_UI_SETTING_ROW_NAV, .value_text = "Home", .focused = true},
      {.kind = MP_UI_SETTING_ROW_SWITCH, .on = true},
      {.kind = MP_UI_SETTING_ROW_SLIDER, .value = 40, .minimum = 0, .maximum = 100},
      {.kind = MP_UI_SETTING_ROW_SELECT, .value_text = "60 Hz", .disabled = true, .note = "Running",
       .note_rgb = 0x9ece6a},
  };
  static const char *keys[5] = {"value", "nav", "switch", "slider", "select"};
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
    mp_ui_id root = mp_ui_last_id(ui);
    for (int i = 0; i < 5; ++i)
      MP_UI_BOX(ui, keys[i], .w = MP_UI_GROW(1), .h = MP_UI_PX(54)) {
        mp_ui_setting_row(ui, "row", keys[i], &props[i]);
        rows_id[i] = mp_ui_id_child(mp_ui_id_child(root, keys[i], 0), "row", 0);
      }
  }
}

static uint32_t pixels[640 * 300];

int main(void) {
  CHECK(mp_ui_has(MP_UI_FEATURE_SETTING_ROW));
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.width = 640, .height = 300});
  CHECK(ui);
  mp_ui_step(ui, declare, NULL, 1000);
  mp_ui_step(ui, declare, NULL, 2000000);
  mp_ui_target target = {.size = sizeof target, .pixels = pixels, .width = 640, .height = 300, .stride = 640};
  CHECK(mp_ui_render(ui, &target, NULL, 0) >= 0);
  CHECK(!mp_ui_focused(ui)); /* nothing focusable */
  mp_ui_rect box[5];
  for (int i = 0; i < 5; ++i)
    CHECK(mp_ui_element_box(ui, rows_id[i], &box[i]) == 0 && box[i].w == 640 && box[i].h == 54);
  /* The focused row has the focus background; its neighbours do not. */
  uint32_t focus = pixels[(box[1].y + 2) * 640 + 4], plain = pixels[(box[0].y + 2) * 640 + 4];
  CHECK(focus != plain);
  CHECK(pixels[(box[2].y + 2) * 640 + 4] == plain);
  mp_ui_destroy(ui);
  puts("setting-row: ok");
  return 0;
}
