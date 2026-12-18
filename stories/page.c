/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Page: a header (icon and title) over a scrolling column of rows. */
#include "story.h"

static const mp_ui_choice refresh_rates[] = {{"60 Hz", 60}, {"120 Hz", 120}};

MP_STORY(mp_ui_page_begin, display, 960, 720, "The Display page: header, rows in the scrolling body, the legend bar fixed at the bottom") {
  static int brightness = 70;
  static int refresh = 60;
  static bool dim = true;
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG, .type = MP_UI_T_SM, .pb = MP_UI_SP_2) {
    MP_UI_COL(ui, "content", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .pb = MP_UI_SP_4) {
      MP_UI_PAGE(ui, "page", 0, .title = "Display", .icon = MP_UI_ICON_MONITOR) {
        if (mp_ui_slider_row(ui, "brightness", "Brightness", &brightness, 5, 100, 5, NULL))
          mp_story_action("brightness", "changed to %d", brightness);
        if (mp_ui_select_row(ui, "refresh", "Refresh rate", &refresh, refresh_rates, 2, NULL))
          mp_story_action("refresh", "changed to %d Hz", refresh);
        if (mp_ui_switch_row(ui, "dim", "Dim before screen off", &dim, NULL))
          mp_story_action("dim", "changed to %s", dim ? "on" : "off");
        mp_ui_value_row(ui, "panel", "Panel", "Built-in screen", NULL);
      }
    }
    mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
  }
}

MP_STORY(mp_ui_page_begin, empty, 960, 720, "A page with one read-only row: the header and the legend stay put") {
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG, .type = MP_UI_T_SM, .pb = MP_UI_SP_2) {
    MP_UI_COL(ui, "content", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .pb = MP_UI_SP_4) {
      MP_UI_PAGE(ui, "page", 0, .title = "Storage", .icon = MP_UI_ICON_SD_CARD) {
        mp_ui_value_row(ui, "none", "No memory card inserted", NULL, NULL);
      }
    }
    mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
  }
}

MP_STORY(mp_ui_page_begin, scrolling, 960, 720, "Twenty-four Wi-Fi networks, focus on the last: the body scrolls, header and legend do not") {
  static const char *names[] = {"Home-5G", "Home-2G", "Guest", "Kitchen", "Garage", "Office", "Studio", "Attic",
                                "Cellar", "Garden", "Porch", "Hall", "Lobby", "Annex", "Loft", "Den",
                                "Library-Wifi", "Workshop", "Balcony", "Terrace", "Shed", "Cabin", "Dock", "Tower"};
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG, .type = MP_UI_T_SM, .pb = MP_UI_SP_2) {
    MP_UI_COL(ui, "content", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .pb = MP_UI_SP_4) {
      MP_UI_PAGE(ui, "page", 0, .title = "Wi-Fi networks", .icon = MP_UI_ICON_WIFI) {
        for (unsigned i = 0; i < 24; i++)
          mp_ui_nav_row(ui, names[i], names[i], i % 3 == 0 ? "Saved" : "WPA2", NULL);
      }
    }
    mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
  }
}
MP_STORY_SCRIPT(mp_ui_page_begin, scrolling) {
  for (int i = 0; i < 23; i++)
    mp_story_press(story, MP_UI_ACT_DOWN);
}
