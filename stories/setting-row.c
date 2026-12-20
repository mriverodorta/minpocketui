/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Setting row: a row of the settings family drawn from a given state, for hosts that handle input themselves. */
#include "story.h"

/* The row in a box of the settings row height: it fills its box. */
static void boxed(mp_ui *ui, const char *key, const char *label, const mp_ui_setting_row_props *props) {
  MP_UI_ROW(ui, key, .w = MP_UI_GROW(1), .h = MP_UI_FIXED(MP_UI_SZ_ROW_SETTING)) {
    mp_ui_setting_row(ui, "row", label, props);
  }
}

MP_STORY(mp_ui_setting_row, kinds, 960, 400, "The five kinds from one list: value, nav, switch, slider and select, none focused") {
  MP_STORY_FRAME(ui) {
    boxed(ui, "value", mp_story_text("label", "Device model"),
          &(mp_ui_setting_row_props){.size = sizeof(mp_ui_setting_row_props), .kind = MP_UI_SETTING_ROW_VALUE,
                                     .value_text = mp_story_text("value", "MinPocket 1")});
    boxed(ui, "nav", "Connected network",
          &(mp_ui_setting_row_props){.size = sizeof(mp_ui_setting_row_props), .kind = MP_UI_SETTING_ROW_NAV,
                                     .value_text = mp_story_text("network", "Home-5G")});
    boxed(ui, "switch", "Wi-Fi",
          &(mp_ui_setting_row_props){.size = sizeof(mp_ui_setting_row_props), .kind = MP_UI_SETTING_ROW_SWITCH,
                                     .on = mp_story_bool("wifi", true)});
    boxed(ui, "slider", "Master volume",
          &(mp_ui_setting_row_props){.size = sizeof(mp_ui_setting_row_props), .kind = MP_UI_SETTING_ROW_SLIDER,
                                     .value = mp_story_int("volume", 35, 0, 100), .minimum = 0, .maximum = 100});
    boxed(ui, "select", "Screen off",
          &(mp_ui_setting_row_props){.size = sizeof(mp_ui_setting_row_props), .kind = MP_UI_SETTING_ROW_SELECT,
                                     .value_text = "1 minute"});
  }
}

MP_STORY(mp_ui_setting_row, focused, 960, 400, "The same kinds with the slider and the nav row drawn focused (the host's collection holds focus)") {
  MP_STORY_FRAME(ui) {
    boxed(ui, "switch", "Wi-Fi",
          &(mp_ui_setting_row_props){.size = sizeof(mp_ui_setting_row_props), .kind = MP_UI_SETTING_ROW_SWITCH,
                                     .on = true});
    boxed(ui, "slider", "Master volume",
          &(mp_ui_setting_row_props){.size = sizeof(mp_ui_setting_row_props), .kind = MP_UI_SETTING_ROW_SLIDER,
                                     .focused = true, .value = 35, .minimum = 0, .maximum = 100});
    boxed(ui, "select", "Screen off",
          &(mp_ui_setting_row_props){.size = sizeof(mp_ui_setting_row_props), .kind = MP_UI_SETTING_ROW_SELECT,
                                     .value_text = "1 minute"});
    boxed(ui, "nav", "Connected network",
          &(mp_ui_setting_row_props){.size = sizeof(mp_ui_setting_row_props), .kind = MP_UI_SETTING_ROW_NAV,
                                     .focused = true, .value_text = "Home-5G"});
  }
}

MP_STORY(mp_ui_setting_row, disabled, 960, 300, "Disabled rows are dimmed: a switch that is off, a select and a nav row") {
  MP_STORY_FRAME(ui) {
    boxed(ui, "switch", "Bluetooth",
          &(mp_ui_setting_row_props){.size = sizeof(mp_ui_setting_row_props), .kind = MP_UI_SETTING_ROW_SWITCH,
                                     .disabled = true});
    boxed(ui, "select", "Audio output",
          &(mp_ui_setting_row_props){.size = sizeof(mp_ui_setting_row_props), .kind = MP_UI_SETTING_ROW_SELECT,
                                     .disabled = true, .value_text = "Speaker"});
    boxed(ui, "nav", "Format memory card",
          &(mp_ui_setting_row_props){.size = sizeof(mp_ui_setting_row_props), .kind = MP_UI_SETTING_ROW_NAV,
                                     .disabled = true, .value_text = "Not inserted"});
  }
}

MP_STORY(mp_ui_setting_row, note_and_glyph, 960, 300, "A note before the value (Running) and a button glyph as the value of a select row") {
  MP_STORY_FRAME(ui) {
    boxed(ui, "service", "Network service",
          &(mp_ui_setting_row_props){.size = sizeof(mp_ui_setting_row_props), .kind = MP_UI_SETTING_ROW_VALUE,
                                     .note = "Running", .value_text = "Home-5G"});
    boxed(ui, "assign", "Quick menu button",
          &(mp_ui_setting_row_props){.size = sizeof(mp_ui_setting_row_props), .kind = MP_UI_SETTING_ROW_SELECT,
                                     .value_glyph = MP_UI_GLYPH_L2});
    boxed(ui, "assign-focused", "Screenshot button",
          &(mp_ui_setting_row_props){.size = sizeof(mp_ui_setting_row_props), .kind = MP_UI_SETTING_ROW_SELECT,
                                     .focused = true, .value_glyph = MP_UI_GLYPH_R2});
  }
}

MP_STORY(mp_ui_setting_row, longest, 960, 200, "The longest label and value a row should carry, unfocused and focused") {
  MP_STORY_FRAME(ui) {
    boxed(ui, "long", "Wireless network used for system updates",
          &(mp_ui_setting_row_props){.size = sizeof(mp_ui_setting_row_props), .kind = MP_UI_SETTING_ROW_NAV,
                                     .value_text = "Home-5G Guest Network"});
    boxed(ui, "long-focused", "Wireless network used for system updates",
          &(mp_ui_setting_row_props){.size = sizeof(mp_ui_setting_row_props), .kind = MP_UI_SETTING_ROW_NAV,
                                     .focused = true, .value_text = "Home-5G Guest Network"});
  }
}

MP_STORY(mp_ui_setting_row, too_long, 960, 200, "Values longer than the row (a 32-letter network, a 63-letter name): label and value end in dots") {
  MP_STORY_FRAME(ui) {
    boxed(ui, "network", "Available networks",
          &(mp_ui_setting_row_props){.size = sizeof(mp_ui_setting_row_props), .kind = MP_UI_SETTING_ROW_NAV,
                                     .value_text = "Thirty-two characters long SSID!"});
    boxed(ui, "name", "Device name",
          &(mp_ui_setting_row_props){.size = sizeof(mp_ui_setting_row_props), .kind = MP_UI_SETTING_ROW_VALUE,
                                     .value_text = "a-device-name-of-sixty-three-letters-digits-and-hyphens-x12345"});
  }
}

/* 2.21.0: the comets highlight (mp_ui_set_selection_motion). The script stops half a second in, mid-breath. */
MP_STORY(mp_ui_setting_row, comets, 960, 300, "The focused row with the comets highlight: a breathing fill, a drifting light and two comets on its edge, under the text") {
  mp_ui_set_selection_motion(ui, mp_story_choice("motion", 0, "comets|plain") == 0 ? MP_UI_SELECTION_COMETS
                                                                                     : MP_UI_SELECTION_PLAIN);
  MP_STORY_FRAME(ui) {
    boxed(ui, "brightness", "Brightness",
          &(mp_ui_setting_row_props){.size = sizeof(mp_ui_setting_row_props), .kind = MP_UI_SETTING_ROW_SLIDER,
                                     .focused = true, .value = 38, .minimum = 0, .maximum = 100});
    boxed(ui, "rate", "Refresh rate",
          &(mp_ui_setting_row_props){.size = sizeof(mp_ui_setting_row_props), .kind = MP_UI_SETTING_ROW_VALUE,
                                     .value_text = "60 Hz"});
    boxed(ui, "off", "Screen off",
          &(mp_ui_setting_row_props){.size = sizeof(mp_ui_setting_row_props), .kind = MP_UI_SETTING_ROW_SELECT,
                                     .value_text = "Never"});
  }
}
MP_STORY_SCRIPT(mp_ui_setting_row, comets) { mp_story_wait(story, 500); }
