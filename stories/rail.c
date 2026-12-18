/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Rail: the category list on the left of a settings screen. */
#include "story.h"

static const mp_ui_rail_item categories[] = {
    {"Display", MP_UI_ICON_MONITOR, "Brightness and refresh rate."},
    {"Sound", MP_UI_ICON_VOLUME, "Volume and audio output."},
    {"Power", MP_UI_ICON_POWER, "Sleep and battery behaviour."},
    {"Network", MP_UI_ICON_WIFI, "Wireless networks."},
    {"Controls", MP_UI_ICON_GAMEPAD, "Buttons and sticks."},
    {"Storage", MP_UI_ICON_SD_CARD, "Cards and free space."},
    {"Language", MP_UI_ICON_GLOBE, "Language and region."},
    {"System", MP_UI_ICON_SLIDERS, "Updates and diagnostics."},
};

/* The rail beside the page it controls, as every settings screen declares it. */
static void settings_screen(mp_ui *ui, const mp_ui_rail_item *items, unsigned count, unsigned *selected,
                            const mp_ui_rail_props *props) {
  static int volume = 5;
  static bool mute = false;
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM, .pb = MP_UI_SP_2) {
    MP_UI_ROW(ui, "main", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .pt = MP_UI_SP_2) {
      mp_ui_id page = mp_ui_id_of(ui, "page", 0);
      mp_ui_rail_with(ui, "rail", selected, items, count, page, props);
      MP_UI_PAGE(ui, "page", mp_ui_id_of(ui, "rail", 0), .title = items[*selected].label,
                 .icon = items[*selected].icon) {
        mp_ui_slider_row(ui, "volume", "Master volume", &volume, 0, 100, 5, NULL);
        mp_ui_switch_row(ui, "mute", "Mute", &mute, NULL);
      }
    }
    mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
  }
}

MP_STORY(mp_ui_rail, focused, 960, 720, "The rail holding focus: labels shown, eight categories sharing its height, Display selected") {
  static unsigned selected = 0;
  settings_screen(ui, categories, 8, &selected, NULL);
}

MP_STORY(mp_ui_rail, selected_sound, 960, 720, "Down selects Sound and the page follows; the focused item is the highlighted one") {
  static unsigned selected = 0;
  settings_screen(ui, categories, 8, &selected, NULL);
}
MP_STORY_SCRIPT(mp_ui_rail, selected_sound) {
  mp_story_press(story, MP_UI_ACT_DOWN);
}

MP_STORY(mp_ui_rail, collapsed, 960, 720, "Focus moved on to the page (Right): the rail shrinks to icons, Sound stays selected") {
  static unsigned selected = 0;
  settings_screen(ui, categories, 8, &selected, NULL);
}
MP_STORY_SCRIPT(mp_ui_rail, collapsed) {
  mp_story_press(story, MP_UI_ACT_DOWN);
  mp_story_press(story, MP_UI_ACT_RIGHT);
}

MP_STORY(mp_ui_rail_with, list, 960, 720, "Three categories as a plain list from the top, one item's height each (props.list)") {
  static unsigned selected = 1;
  settings_screen(ui, categories, 3, &selected, &(mp_ui_rail_props){.size = sizeof(mp_ui_rail_props), .list = true});
}
