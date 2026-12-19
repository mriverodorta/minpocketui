/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* The settings rows: slider, select, switch, nav and value. */
#include "story.h"

static const mp_ui_choice screen_off[] = {{"30 seconds", 30}, {"1 minute", 60}, {"5 minutes", 300},
                                          {"10 minutes", 600}, {"Never", 0}};

/* ---- Slider row ---- */

MP_STORY(mp_ui_slider_row, focused, 960, 200, "A slider row holding focus, followed by one that does not: track and percentage") {
  static int brightness = 70, volume = 5;
  MP_STORY_FRAME(ui) {
    if (mp_ui_slider_row(ui, "brightness", "Brightness", &brightness, 5, 100, 5, NULL))
      mp_story_action("brightness", "changed to %d", brightness);
    if (mp_ui_slider_row(ui, "volume", "Master volume", &volume, 0, 100, 5, NULL))
      mp_story_action("volume", "changed to %d", volume);
  }
}

MP_STORY(mp_ui_slider_row, value_text, 960, 200, "Value text in place of the percentage, and an Info legend when the row has info") {
  static int timeout = 3, level = 2;
  MP_STORY_FRAME(ui) {
    mp_ui_slider_row(ui, "timeout", "Screen timeout", &timeout, 1, 10, 1,
                     &(mp_ui_row_props){.value_text = mp_story_text("value_text", "3 minutes"),
                                        .info = "Turns the screen off after this long."});
    mp_ui_slider_row(ui, "frame-skip", "Frame skip", &level, 0, 3, 1, &(mp_ui_row_props){.value_text = "Auto"});
  }
}

MP_STORY(mp_ui_slider_row, disabled, 960, 200, "A disabled slider row: dimmed, never focused; focus goes to the enabled row below") {
  static int brightness = 40, contrast = 50;
  MP_STORY_FRAME(ui) {
    mp_ui_slider_row(ui, "brightness", "Brightness (automatic)", &brightness, 5, 100, 5,
                     &(mp_ui_row_props){.disabled = true});
    mp_ui_slider_row(ui, "contrast", "Contrast", &contrast, 0, 100, 5, NULL);
  }
}

MP_STORY(mp_ui_slider_row, editor, 960, 720, "Accept opens the slider's editor dialog over the page") {
  static int brightness = 70;
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM, .pb = MP_UI_SP_2) {
    MP_UI_COL(ui, "content", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .pb = MP_UI_SP_4) {
      MP_UI_PAGE(ui, "page", 0, .title = "Display", .icon = MP_UI_ICON_MONITOR) {
        mp_ui_slider_row(ui, "brightness", "Brightness", &brightness, 5, 100, 5, NULL);
      }
    }
    mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
  }
}
MP_STORY_SCRIPT(mp_ui_slider_row, editor) {
  mp_story_press(story, MP_UI_ACT_ACCEPT);
}

/* ---- Select row ---- */

MP_STORY(mp_ui_select_row, focused, 960, 200, "A select row holding focus and one that does not: the chosen label at the right") {
  static int screen = 60, rate = 120;
  static const mp_ui_choice rates[] = {{"60 Hz", 60}, {"120 Hz", 120}};
  MP_STORY_FRAME(ui) {
    if (mp_ui_select_row(ui, "screen-off", "Screen off", &screen, screen_off, 5, NULL))
      mp_story_action("screen-off", "changed to %d", screen);
    if (mp_ui_select_row(ui, "refresh", "Refresh rate", &rate, rates, 2, NULL))
      mp_story_action("refresh", "changed to %d", rate);
  }
}

MP_STORY(mp_ui_select_row, disabled, 960, 200, "A disabled select row: dimmed and skipped by focus") {
  static int output = 0, wifi = 1;
  static const mp_ui_choice outputs[] = {{"Speaker", 0}, {"Headphones", 1}};
  static const mp_ui_choice bands[] = {{"Automatic", 1}, {"2.4 GHz", 2}, {"5 GHz", 3}};
  MP_STORY_FRAME(ui) {
    mp_ui_select_row(ui, "output", "Audio output (headphones unplugged)", &output, outputs, 2,
                     &(mp_ui_row_props){.disabled = true});
    mp_ui_select_row(ui, "band", "Wi-Fi band", &wifi, bands, 3, NULL);
  }
}

MP_STORY(mp_ui_select_row, longest, 960, 200, "A long label with a long chosen text: both stay on the row") {
  static int mode = 2;
  static const mp_ui_choice modes[] = {{"Integer scaling", 1}, {"Keep aspect ratio", 2}};
  MP_STORY_FRAME(ui) {
    mp_ui_select_row(ui, "scaling", mp_story_text("label", "Game picture scaling on the built-in screen"), &mode, modes,
                     2, NULL);
  }
}

MP_STORY(mp_ui_select_row, dialog, 960, 720, "Accept opens the choice dialog on the current choice, over the page") {
  static int screen = 60;
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM, .pb = MP_UI_SP_2) {
    MP_UI_COL(ui, "content", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .pb = MP_UI_SP_4) {
      MP_UI_PAGE(ui, "page", 0, .title = "Display", .icon = MP_UI_ICON_MONITOR) {
        mp_ui_select_row(ui, "screen-off", "Screen off", &screen, screen_off, 5, NULL);
      }
    }
    mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
  }
}
MP_STORY_SCRIPT(mp_ui_select_row, dialog) {
  mp_story_press(story, MP_UI_ACT_ACCEPT);
}

/* ---- Switch row ---- */

MP_STORY(mp_ui_switch_row, on_off, 960, 200, "A switch that is on (focused) and one that is off") {
  static bool wifi = true, airplane = false;
  MP_STORY_FRAME(ui) {
    if (mp_ui_switch_row(ui, "wifi", "Wi-Fi", &wifi, NULL))
      mp_story_action("wifi", "changed to %s", wifi ? "on" : "off");
    if (mp_ui_switch_row(ui, "airplane", "Airplane mode", &airplane, NULL))
      mp_story_action("airplane", "changed to %s", airplane ? "on" : "off");
  }
}

MP_STORY(mp_ui_switch_row, disabled, 960, 260, "A disabled switch, on and off, dimmed and skipped by focus") {
  static bool locked_on = true, locked_off = false, dim = true;
  MP_STORY_FRAME(ui) {
    mp_ui_switch_row(ui, "locked-on", "Managed Wi-Fi", &locked_on, &(mp_ui_row_props){.disabled = true});
    mp_ui_switch_row(ui, "locked-off", "Bluetooth (no adapter)", &locked_off, &(mp_ui_row_props){.disabled = true});
    mp_ui_switch_row(ui, "dim", "Dim before screen off", &dim,
                     &(mp_ui_row_props){.info = "Dims the screen shortly before it turns off."});
  }
}

MP_STORY(mp_ui_switch_row, accept_legend, 960, 200, "A custom Accept legend (props.accept) in place of Toggle") {
  static bool auto_update = false;
  MP_STORY_FRAME(ui) {
    mp_ui_switch_row(ui, "auto", "Check for updates automatically", &auto_update, &(mp_ui_row_props){.accept = "Enable"});
    mp_ui_legend_bar(ui, "legend", NULL);
  }
}

/* ---- Nav row ---- */

MP_STORY(mp_ui_nav_row, with_value, 960, 200, "Nav rows with a value and a chevron: one focused, one not") {
  MP_STORY_FRAME(ui) {
    if (mp_ui_nav_row(ui, "network", "Connected network", "Home-5G", NULL))
      mp_story_action("network", "opened");
    if (mp_ui_nav_row(ui, "storage", "Memory card", "58.2 GB free", NULL))
      mp_story_action("storage", "opened");
  }
}

MP_STORY(mp_ui_nav_row, no_value, 960, 220, "Nav rows without a value (NULL); the focused one shows its custom Accept legend, Next") {
  MP_STORY_FRAME(ui) {
    mp_ui_nav_row(ui, "update", "Install update", NULL, &(mp_ui_row_props){.accept = "Next"});
    mp_ui_nav_row(ui, "reset", "Reset display settings", NULL, NULL);
    mp_ui_legend_bar(ui, "legend", NULL);
  }
}

MP_STORY(mp_ui_nav_row, disabled, 960, 200, "A disabled nav row: dimmed, skipped by focus, Accept ignored") {
  MP_STORY_FRAME(ui) {
    mp_ui_nav_row(ui, "format", "Format memory card", "Not inserted", &(mp_ui_row_props){.disabled = true});
    mp_ui_nav_row(ui, "storage", "Internal storage", "12.4 GB free", NULL);
  }
}

/* ---- Value row ---- */

MP_STORY(mp_ui_value_row, default, 960, 240, "Read-only rows: a label and its value, the first one focused") {
  MP_STORY_FRAME(ui) {
    mp_ui_value_row(ui, "model", "Device model", "MinPocket 1", NULL);
    mp_ui_value_row(ui, "version", "System version", "0.1.0", NULL);
    mp_ui_value_row(ui, "ip", "IP address", "255.255.255.255", NULL);
  }
}

MP_STORY(mp_ui_value_row, info_disabled, 960, 220, "A value row with Info (Y) and a disabled one dimmed and skipped by focus") {
  MP_STORY_FRAME(ui) {
    mp_ui_value_row(ui, "fallback", "Safe display fallback", "Enabled",
                    &(mp_ui_row_props){.info = "Restores a known-good display mode if the screen stays dark."});
    mp_ui_value_row(ui, "serial", "Serial number", "Unavailable", &(mp_ui_row_props){.disabled = true});
    mp_ui_legend_bar(ui, "legend", NULL);
  }
}

MP_STORY(mp_ui_usage_row, default, 960, 400, "Space used: a value row with the amount and a full-width bar under it, the first one focused") {
  MP_STORY_FRAME(ui) {
    mp_ui_usage_row(ui, "games", "Games card", "82.1 of 119 GB", 69, NULL);
    mp_ui_usage_row(ui, "system", "System", "1.9 of 2.0 GB", 95, NULL);
    mp_ui_usage_row(ui, "data", "Data", "0.4 of 5.4 GB", 7, NULL);
    mp_ui_usage_row(ui, "apps", "Apps", "312 of 1024 MB", 30, NULL);
  }
}

MP_STORY(mp_ui_usage_row, edges, 960, 400, "Empty, full, out-of-range values clamped, the longest label and a disabled row") {
  MP_STORY_FRAME(ui) {
    mp_ui_usage_row(ui, "empty", "New card", "0 of 256 GB", 0, NULL);
    mp_ui_usage_row(ui, "full", "Screenshots quota", "500 of 500 MB", 140, NULL);
    mp_ui_usage_row(ui, "long", "Cartridge saves and states on the games card", "118.9 of 119.0 GB", 99,
                    &(mp_ui_row_props){.info = "Saves and states of every game on the card."});
    mp_ui_usage_row(ui, "gone", "Second card", "Not inserted", -1, &(mp_ui_row_props){.disabled = true});
  }
}

MP_STORY(mp_ui_value_row, longest, 960, 160, "The longest label and value: neither overflows the row") {
  MP_STORY_FRAME(ui) {
    mp_ui_value_row(ui, "path", "Cartridge saves and states folder", "/storage/games/saves/states", NULL);
  }
}
