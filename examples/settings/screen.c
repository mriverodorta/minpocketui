/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* A settings screen built only from SDK components: a rail of categories, a
 * page of rows with their dialogs, and the legend bar derived from focus. */
#include "screen.h"

static const mp_ui_rail_item categories[] = {
    {"Display", MP_UI_ICON_MONITOR, "Brightness, refresh rate and screen timeout."},
    {"Sound", MP_UI_ICON_VOLUME, "Volume and audio output."},
    {"Power", MP_UI_ICON_POWER, "Sleep and battery behaviour."},
    {"Network", MP_UI_ICON_WIFI, "Wireless networks."},
    {"Controls", MP_UI_ICON_GAMEPAD, "Buttons and sticks."},
    {"Appearance", MP_UI_ICON_ALBUM, "Theme and colours."},
    {"Library", MP_UI_ICON_BOOK_OPEN, "Where content is found."},
    {"Games", MP_UI_ICON_GRID, "Emulation defaults."},
    {"Apps", MP_UI_ICON_TOOLS, "Installed applications."},
    {"Storage", MP_UI_ICON_FOLDER, "Cards and free space."},
    {"Language", MP_UI_ICON_GLOBE, "Language and region."},
    {"System", MP_UI_ICON_SLIDERS, "Updates and diagnostics."},
};
enum { CATEGORY_COUNT = sizeof(categories) / sizeof(categories[0]) };

static const mp_ui_choice refresh_rates[] = {{"60 Hz", 60}, {"120 Hz", 120}};
static const mp_ui_choice screen_off[] = {{"30 seconds", 30}, {"1 minute", 60}, {"5 minutes", 300},
                                          {"10 minutes", 600}, {"Never", 0}};

void settings_init(settings_model *m) {
  *m = (settings_model){.brightness = 100, .refresh_hz = 60, .screen_off_s = 0, .dim_first = true,
                        .display_name = "Built-in screen"};
}

static void display_page(mp_ui *ui, settings_model *m) {
  mp_ui_slider_row(ui, "brightness", "Brightness", &m->brightness, 5, 100, 5,
                   &(mp_ui_row_props){.info = "Changes the screen backlight."});
  mp_ui_select_row(ui, "refresh", "Refresh rate", &m->refresh_hz, refresh_rates, 2,
                   &(mp_ui_row_props){.info = "How often the screen redraws each second."});
  mp_ui_select_row(ui, "screen-off", "Screen off", &m->screen_off_s, screen_off, 5,
                   &(mp_ui_row_props){.info = "Turns the screen off after this long without input."});
  mp_ui_switch_row(ui, "dim", "Dim before screen off", &m->dim_first,
                   &(mp_ui_row_props){.info = "Dims the screen shortly before it turns off."});
  /* A TextField: Accept opens the keyboard; Start saves, B cancels. */
  mp_ui_text_field(ui, "name", "Display name", m->display_name, sizeof(m->display_name),
                   &(mp_ui_text_field_props){.title = "Rename display", .confirm = "Save",
                                             .info = "The name shown for this screen."});
  if (mp_ui_nav_row(ui, "reset", "Reset display settings", NULL, NULL))
    m->confirm_reset = true;
  mp_ui_value_row(ui, "fallback", "Safe display fallback", "Enabled",
                  &(mp_ui_row_props){.info = "Restores a known-good display mode if the screen stays dark."});
  if (mp_ui_confirm_dialog(ui, "confirm-reset", &m->confirm_reset, "Reset display settings?",
                           "Brightness, refresh rate and screen timeout return to their defaults.", "Reset")) {
    bool quit = m->quit;
    unsigned category = m->category;
    settings_init(m);
    m->quit = quit;
    m->category = category;
  }
}

void settings_declare(mp_ui *ui, void *user) {
  settings_model *m = user;
  if (m->category >= CATEGORY_COUNT)
    m->category = 0;
  MP_UI_COL(ui, "app", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM) {
    mp_ui_handles(ui, MP_UI_ACT_BACK, "Back");
    if (mp_ui_took(ui, MP_UI_ACT_BACK))
      m->quit = true;
    /* The system status bar covers the top 52 px on the device. */
    MP_UI_ROW(ui, "title", .w = MP_UI_GROW(1), .h = MP_UI_PX(52), .pl = MP_UI_SP_6, .align = MP_UI_ALIGN_CENTER,
              .fg = MP_UI_C_FG_MUTED) {
      mp_ui_text(ui, "text", "Settings", NULL);
    }
    mp_ui_open(ui, "top", 0, &(mp_ui_style){.h = MP_UI_PX(26)});
    mp_ui_close(ui);
    MP_UI_ROW(ui, "main", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
      mp_ui_id page = mp_ui_id_child(mp_ui_id_of(ui, "content", 0), "page", 0);
      mp_ui_id rail = mp_ui_id_of(ui, "rail", 0);
      mp_ui_rail(ui, "rail", &m->category, categories, CATEGORY_COUNT, page);
      MP_UI_COL(ui, "content", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .pb = MP_UI_SP_4) {
        const mp_ui_rail_item *c = &categories[m->category];
        MP_UI_PAGE(ui, "page", rail, .title = c->label, .icon = c->icon) {
          if (m->category == 0)
            display_page(ui, m);
          else
            mp_ui_value_row(ui, "empty", "This example only fills Display", NULL, NULL);
        }
      }
    }
    mp_ui_open(ui, "gap", 0, &(mp_ui_style){.h = MP_UI_PX(2)});
    mp_ui_close(ui);
    mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
    mp_ui_open(ui, "bottom", 0, &(mp_ui_style){.h = MP_UI_PX(14)});
    mp_ui_close(ui);
  }
}
