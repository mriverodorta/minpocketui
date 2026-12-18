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
                        .display_name = "Built-in screen",
                        .clock_24h = true, .now = {2026, 12, 10, 14, 5}};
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

/* Date and time (2.4.0): two independent rows, each opening its own picker. The app owns the value and the clock;
 * the pickers only edit their part of it. */
static void system_page(mp_ui *ui, settings_model *m) {
  mp_ui_switch_row(ui, "auto-time", "Set time automatically", &m->auto_time,
                   &(mp_ui_row_props){.info = "Takes the time from the network when connected."});
  mp_ui_datetime_props when = {.size = sizeof(when), .disabled = m->auto_time, .min = {2026, 12, 1, 0, 0},
                               .max = {2099, 12, 31, 23, 59}};
  when.mode = MP_UI_DATETIME_DATE;
  mp_ui_datetime_field(ui, "date", "Date", &m->now, &when);
  when.mode = MP_UI_DATETIME_TIME;
  when.hour12 = !m->clock_24h;
  mp_ui_datetime_field(ui, "time", "Time", &m->now, &when);
  mp_ui_switch_row(ui, "clock-24h", "24-hour clock", &m->clock_24h, NULL);
  if (mp_ui_nav_row(ui, "update", "Install update", NULL, NULL)) {
    m->updating = true;
    m->update_percent = 0;
  }
}

/* The pretend update's work, run by the host loop: an app reports its job's progress the same way, then tells the
 * engine to declare again. */
void settings_tick(mp_ui *ui, settings_model *m) {
  if (m->updating && m->update_percent < 100) {
    m->update_percent++;
    mp_ui_invalidate(ui);
  }
}

/* A long task on a screen of its own (2.5.0): the progress view in the middle, the legends at the bottom. */
static void update_screen(mp_ui *ui, settings_model *m) {
  bool done = m->update_percent >= 100;
  MP_UI_COL(ui, "update", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM) {
    /* mpui-lint: allow MPUI003 -- T165 P3: these spacers keep the device status bar room until the settings page template replaces them */
    mp_ui_open(ui, "tray", 0, &(mp_ui_style){.h = MP_UI_PX(52)}); /* the system status bar on the device */
    mp_ui_close(ui);
    MP_UI_COL(ui, "body", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
      if (done) {
        mp_ui_handles(ui, MP_UI_ACT_BACK, "Done");
        if (mp_ui_took(ui, MP_UI_ACT_BACK))
          m->updating = false;
      }
      if (mp_ui_progress_view(ui, "progress",
                              &(mp_ui_progress_view_props){
                                  .size = sizeof(mp_ui_progress_view_props),
                                  .state = done ? MP_UI_PROGRESS_DONE : MP_UI_PROGRESS_RUNNING,
                                  .title = done ? "Updated" : "Installing update", .subtitle = "Version 2.5.0",
                                  .percent = m->update_percent, .hint = "Keep the device on.",
                                  .message = "Restart to use it.", .action = "Restart now"}))
        m->updating = false;
    }
    mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
    /* mpui-lint: allow MPUI003 -- T165 P3: these spacers keep the device status bar room until the settings page template replaces them */
    mp_ui_open(ui, "bottom", 0, &(mp_ui_style){.h = MP_UI_PX(14)});
    mp_ui_close(ui);
  }
}

void settings_declare(mp_ui *ui, void *user) {
  settings_model *m = user;
  if (m->category >= CATEGORY_COUNT)
    m->category = 0;
  if (m->updating) {
    update_screen(ui, m);
    return;
  }
  MP_UI_COL(ui, "app", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM) {
    mp_ui_handles(ui, MP_UI_ACT_BACK, "Back");
    if (mp_ui_took(ui, MP_UI_ACT_BACK))
      m->quit = true;
    /* mpui-lint: allow MPUI003 -- T165 P3: these spacers keep the device status bar room until the settings page template replaces them */
    /* The system status bar covers the top 52 px on the device. */
    MP_UI_ROW(ui, "title", .w = MP_UI_GROW(1), .h = MP_UI_PX(52), .pl = MP_UI_SP_6, .align = MP_UI_ALIGN_CENTER,
              .fg = MP_UI_C_FG_MUTED) {
      mp_ui_text(ui, "text", "Settings", NULL);
    }
    /* mpui-lint: allow MPUI003 -- T165 P3: these spacers keep the device status bar room until the settings page template replaces them */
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
          else if (m->category == CATEGORY_COUNT - 1)
            system_page(ui, m);
          else
            mp_ui_value_row(ui, "empty", "This example only fills Display and System", NULL, NULL);
        }
      }
    }
    /* mpui-lint: allow MPUI003 -- T165 P3: these spacers keep the device status bar room until the settings page template replaces them */
    mp_ui_open(ui, "gap", 0, &(mp_ui_style){.h = MP_UI_PX(2)});
    mp_ui_close(ui);
    mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
    /* mpui-lint: allow MPUI003 -- T165 P3: these spacers keep the device status bar room until the settings page template replaces them */
    mp_ui_open(ui, "bottom", 0, &(mp_ui_style){.h = MP_UI_PX(14)});
    mp_ui_close(ui);
  }
}
