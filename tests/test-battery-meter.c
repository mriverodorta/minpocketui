/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* BatteryMeter (2.14.0, MP_UI_FEATURE_BATTERY_METER): the tray's battery art at 48 px times a whole scale: the box is
 * that size, every art pixel is a scale x scale block, more bars light more pixels, ALERT paints only the danger
 * colour and BLANK paints nothing. */
#include <minpocket/ui/ui.h>

#include <stdio.h>
#include <stdlib.h>

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);                                         \
      return 1;                                                                                                        \
    }                                                                                                                  \
  } while (0)

enum { W = 320, H = 240 };
static mp_ui_battery_meter_props meter;

static void declare(mp_ui *ui, void *user) {
  (void)user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG) {
    mp_ui_battery_meter(ui, "battery", &meter);
  }
}

static uint32_t px[W * H];
static uint64_t now = 1000000;

/* Renders the meter; returns the count of pixels that are not the background, or -1. */
static int draw(mp_ui *ui, uint8_t level, uint8_t state, uint8_t scale, mp_ui_rect *box) {
  meter = (mp_ui_battery_meter_props){.size = sizeof meter, .level = level, .state = state, .scale = scale};
  mp_ui_step(ui, declare, NULL, now += 33333);
  mp_ui_target t = {.size = sizeof t, .pixels = px, .width = W, .height = H, .stride = W};
  mp_ui_invalidate(ui);
  if (mp_ui_render(ui, &t, NULL, 0) < 0)
    return -1;
  if (mp_ui_element_box(ui, mp_ui_id_child(mp_ui_id_of(ui, "root", 0), "battery", 0), box) != 0)
    return -1;
  uint32_t bg = px[(H - 1) * W + W - 1];
  int ink = 0;
  for (int i = 0; i < W * H; ++i)
    ink += px[i] != bg;
  return ink;
}

int main(void) {
  CHECK(mp_ui_has(MP_UI_FEATURE_BATTERY_METER));
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = W, .height = H});
  CHECK(ui);
  mp_ui_rect box;
  CHECK(draw(ui, 0, MP_UI_STATUS_METER_NORMAL, 0, &box) > 0);
  CHECK(box.w == 48 && box.h == 48); /* scale 0 = 1 */
  int empty = draw(ui, 0, MP_UI_STATUS_METER_NORMAL, 4, &box);
  CHECK(box.w == 192 && box.h == 192);
  int full = draw(ui, 3, MP_UI_STATUS_METER_NORMAL, 4, &box);
  CHECK(empty > 0 && full > empty);
  CHECK(mp_ui_layout_issues(ui, NULL, 0) == 0);
  for (int y = box.y; y < box.y + 192; y += 4) /* nearest neighbour: each art pixel is a 4 x 4 block */
    for (int x = box.x; x < box.x + 192; x += 4)
      for (int d = 1; d < 16; ++d)
        CHECK(px[(y + d / 4) * W + x + d % 4] == px[y * W + x]);
  uint32_t bg = px[(H - 1) * W + W - 1];
  uint32_t danger = 0xff000000u | mp_ui_theme_color(mp_ui_theme_default(), MP_UI_C_DANGER);
  CHECK(draw(ui, 1, MP_UI_STATUS_METER_ALERT, 2, &box) > 0);
  for (int i = 0; i < W * H; ++i)
    CHECK(px[i] == bg || (px[i] | 0xff000000u) == danger);
  CHECK(draw(ui, 2, MP_UI_STATUS_METER_BLANK, 2, &box) == 0);
  CHECK(box.w == 96); /* a blank blink frame keeps its size */
  /* 2.14.1: the meter paints a copy of its props, not the host's: props changed (or gone) after the declaration do
   * not reach the picture, so a compound literal is fine. */
  meter = (mp_ui_battery_meter_props){.size = sizeof meter, .level = 3, .state = MP_UI_STATUS_METER_NORMAL, .scale = 2};
  mp_ui_step(ui, declare, NULL, now += 33333);
  meter.state = MP_UI_STATUS_METER_BLANK;
  mp_ui_target t = {.size = sizeof t, .pixels = px, .width = W, .height = H, .stride = W};
  mp_ui_invalidate(ui);
  CHECK(mp_ui_render(ui, &t, NULL, 0) >= 0);
  int ink = 0;
  for (int i = 0; i < W * H; ++i)
    ink += px[i] != bg;
  CHECK(ink > 0);
  mp_ui_destroy(ui);
  puts("battery-meter ok");
  return 0;
}
