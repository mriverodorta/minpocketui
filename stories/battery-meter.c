/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* BatteryMeter: the tray's battery pixel art on its own, for a screen about the battery. The art is painted at
 * render from the props, so each story keeps them in static storage. */
#include "story.h"

MP_STORY(mp_ui_battery_meter, levels, 640, 160, "Four batteries at the tray's size: 0, 1, 2 and 3 filled bars") {
  static const mp_ui_battery_meter_props levels[4] = {{.level = 0}, {.level = 1}, {.level = 2}, {.level = 3}};
  MP_STORY_FRAME(ui) {
    MP_UI_ROW(ui, "row", .gap = MP_UI_SP_6, .align = MP_UI_ALIGN_CENTER) {
      mp_ui_battery_meter(ui, "b0", &levels[0]);
      mp_ui_battery_meter(ui, "b1", &levels[1]);
      mp_ui_battery_meter(ui, "b2", &levels[2]);
      mp_ui_battery_meter(ui, "b3", &levels[3]);
    }
  }
}

MP_STORY(mp_ui_battery_meter, critical, 480, 160, "A critical battery: all bars in the danger colour, and the blank half of its blink") {
  static const mp_ui_battery_meter_props alert = {.level = 0, .state = MP_UI_STATUS_METER_ALERT};
  static const mp_ui_battery_meter_props blank = {.level = 0, .state = MP_UI_STATUS_METER_BLANK};
  MP_STORY_FRAME(ui) {
    MP_UI_ROW(ui, "row", .gap = MP_UI_SP_6, .align = MP_UI_ALIGN_CENTER) {
      mp_ui_battery_meter(ui, "alert", &alert);
      mp_ui_battery_meter(ui, "blank", &blank);
    }
  }
}

MP_STORY(mp_ui_battery_meter, charging_screen, 960, 480, "Charging screen: the meter at 4 times the size above the percentage and a hint") {
  mp_ui_battery_meter_props meter = {.level = (uint8_t)mp_story_int("level", 2, 0, 3),
                                     .scale = (uint8_t)mp_story_int("scale", 4, 1, 6)};
  MP_STORY_FRAME(ui) {
    MP_UI_COL(ui, "middle", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .gap = MP_UI_SP_3, .align = MP_UI_ALIGN_CENTER,
              .justify = MP_UI_ALIGN_CENTER) {
      mp_ui_battery_meter(ui, "meter", &meter);
      mp_ui_text(ui, "percent", mp_story_text("percent", "64%"), &(mp_ui_style){.type = MP_UI_T_XL});
      mp_ui_text(ui, "hint", mp_story_text("hint", "Charging. About 1 h 10 min to full."),
                 &(mp_ui_style){.fg = MP_UI_C_FG_MUTED});
    }
  }
}
