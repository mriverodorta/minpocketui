/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* StatusBar: the system tray of battery, Wi-Fi and clock plus extra items, drawn from meters and glyphs. */
#include "story.h"

MP_STORY(mp_ui_status_bar, default, 960, 80, "The usual tray: battery meter with its percentage, Wi-Fi meter and the clock") {
  /* The items stay valid until the next declaration (the meters are painted from them at render): static, filled
   * each frame from the inputs. */
  static mp_ui_status_item items[3];
  items[0] = (mp_ui_status_item){.key = "battery", .text = mp_story_text("battery", "78%"), .reserve = "100%",
                                 .reserved = 1, .visible = 1, .meter = MP_UI_STATUS_METER_BATTERY,
                                 .meter_level = (uint8_t)mp_story_int("battery_level", 3, 0, 3)};
  items[1] = (mp_ui_status_item){.key = "wifi", .reserved = 1, .visible = 1, .meter = MP_UI_STATUS_METER_WIFI,
                                 .meter_level = (uint8_t)mp_story_int("wifi_level", 3, 0, 3)};
  items[2] = (mp_ui_status_item){.key = "clock", .text = mp_story_text("clock", "12:34"), .reserved = 1, .visible = 1};
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
    mp_ui_status_bar(ui, "tray", items, sizeof(items) / sizeof(items[0]),
                     &(mp_ui_status_bar_props){.reduced_motion = 1, .glyph_size = 42, .gap = 12});
  }
}

MP_STORY(mp_ui_status_bar, low_battery, 960, 80, "Critical battery in the alert tone with Wi-Fi offline") {
  static const mp_ui_status_item items[] = {
      {.key = "battery", .text = "4%", .reserve = "100%", .tone = MP_UI_STATUS_TONE_ALERT, .reserved = 1,
       .visible = 1, .meter = MP_UI_STATUS_METER_BATTERY, .meter_level = 0, .meter_state = MP_UI_STATUS_METER_ALERT},
      {.key = "wifi", .reserved = 1, .visible = 1, .meter = MP_UI_STATUS_METER_WIFI,
       .meter_state = MP_UI_STATUS_METER_OFFLINE},
      {.key = "clock", .text = "23:58", .reserved = 1, .visible = 1},
  };
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
    mp_ui_status_bar(ui, "tray", items, sizeof(items) / sizeof(items[0]),
                     &(mp_ui_status_bar_props){.reduced_motion = 1, .glyph_size = 42, .gap = 12});
  }
}

MP_STORY(mp_ui_status_bar, busy_tasks, 960, 80, "Extra items left of the reserved ones: a copy task, a download and headphones") {
  static const mp_ui_status_item items[] = {
      {.key = "battery", .text = "52%", .reserve = "100%", .reserved = 1, .visible = 1,
       .meter = MP_UI_STATUS_METER_BATTERY, .meter_level = 2},
      {.key = "wifi", .reserved = 1, .visible = 1, .meter = MP_UI_STATUS_METER_WIFI, .meter_level = 2},
      {.key = "clock", .text = "9:05", .reserved = 1, .visible = 1},
      {.key = "task", .text = "Copying 3/9", .glyph = MP_UI_ICON_TASK, .visible = 1},
      {.key = "download", .text = "42%", .glyph = MP_UI_ICON_DOWNLOAD, .visible = 1},
      {.key = "headphone", .glyph = MP_UI_ICON_HEADPHONE, .visible = 1},
  };
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
    mp_ui_status_bar(ui, "tray", items, sizeof(items) / sizeof(items[0]),
                     &(mp_ui_status_bar_props){.reduced_motion = 1, .glyph_size = 42, .gap = 12, .max_width = 940});
  }
}

MP_STORY(mp_ui_status_bar, crowded, 960, 80, "More extras than the row budget: short items first, then the ones that no longer fit wait hidden") {
  static const mp_ui_status_item items[] = {
      {.key = "battery", .text = "100%", .reserve = "100%", .reserved = 1, .visible = 1,
       .meter = MP_UI_STATUS_METER_BATTERY, .meter_level = 3},
      {.key = "wifi", .reserved = 1, .visible = 1, .meter = MP_UI_STATUS_METER_WIFI, .meter_level = 1},
      {.key = "clock", .text = "12:34", .reserved = 1, .visible = 1},
      {.key = "mute", .glyph = MP_UI_ICON_VOLUME_X, .tone = MP_UI_STATUS_TONE_SELECTED, .visible = 1},
      {.key = "headphone", .glyph = MP_UI_ICON_HEADPHONE, .visible = 1},
      {.key = "warning", .glyph = MP_UI_ICON_WARNING, .tone = MP_UI_STATUS_TONE_ALERT, .visible = 1},
      {.key = "task", .text = "Restoring backup 12/40", .glyph = MP_UI_ICON_TASK, .visible = 1},
      {.key = "download", .text = "Downloading update 87%", .glyph = MP_UI_ICON_DOWNLOAD, .visible = 1},
  };
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
    mp_ui_status_bar(ui, "tray", items, sizeof(items) / sizeof(items[0]),
                     &(mp_ui_status_bar_props){.reduced_motion = 1, .glyph_size = 42, .gap = 12, .max_width = 700});
  }
}
