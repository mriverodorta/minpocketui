/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Date and time picker (2.4.0): settings rows with the formatted value and the picker dialog. */
#include "story.h"

static const char *no_past(void *user, const mp_ui_datetime *value) {
  (void)user;
  return value->year < 2026 ? "The year must be 2026 or later" : NULL;
}

MP_STORY(mp_ui_datetime_field, rows, 960, 320, "Date and time rows: 24-hour, 12-hour with AM/PM, and a disabled date") {
  static mp_ui_datetime date = {2026, 12, 17, 22, 4};
  static mp_ui_datetime time24 = {2026, 12, 17, 22, 4};
  static mp_ui_datetime time12 = {2026, 12, 17, 22, 4};
  MP_STORY_FRAME(ui) {
    mp_ui_datetime_field(ui, "date", "Date", &date, NULL);
    mp_ui_datetime_field(ui, "time24", "Time", &time24,
                         &(mp_ui_datetime_props){.size = sizeof(mp_ui_datetime_props), .mode = MP_UI_DATETIME_TIME});
    mp_ui_datetime_field(ui, "time12", "Alarm", &time12,
                         &(mp_ui_datetime_props){.size = sizeof(mp_ui_datetime_props), .mode = MP_UI_DATETIME_TIME,
                                                 .hour12 = true});
    mp_ui_datetime_field(ui, "locked", "Date set by the network", &date,
                         &(mp_ui_datetime_props){.size = sizeof(mp_ui_datetime_props), .disabled = true});
  }
}

MP_STORY(mp_ui_datetime_field, date_open, 960, 720, "Accept opened the date picker: year, month and day fields, the year focused") {
  static mp_ui_datetime date = {2026, 12, 17, 22, 4};
  MP_STORY_FRAME(ui) {
    mp_ui_datetime_field(ui, "date", "Date", &date,
                         &(mp_ui_datetime_props){.size = sizeof(mp_ui_datetime_props), .title = "Set the date"});
  }
}
MP_STORY_SCRIPT(mp_ui_datetime_field, date_open) { mp_story_press(story, MP_UI_ACT_ACCEPT); }

MP_STORY(mp_ui_datetime_field, time12_open, 960, 720, "The time picker in 12-hour mode after stepping the hour: hour, minute and AM/PM fields") {
  static mp_ui_datetime time = {2026, 12, 17, 22, 4};
  MP_STORY_FRAME(ui) {
    mp_ui_datetime_field(ui, "time", "Time", &time,
                         &(mp_ui_datetime_props){.size = sizeof(mp_ui_datetime_props), .mode = MP_UI_DATETIME_TIME,
                                                 .hour12 = true, .title = "Set the time"});
  }
}
MP_STORY_SCRIPT(mp_ui_datetime_field, time12_open) {
  mp_story_press(story, MP_UI_ACT_ACCEPT);
  mp_story_press(story, MP_UI_ACT_UP);
}

MP_STORY(mp_ui_datetime_dialog, error, 960, 720, "The dialog on its own: a date before the minimum, A refused with the validate message") {
  static bool open = true;
  static mp_ui_datetime date = {2025, 3, 9, 8, 30};
  MP_STORY_FRAME(ui) {
    mp_ui_text(ui, "hint", "Clock check", NULL);
    mp_ui_datetime_dialog(ui, "dialog", &open, &date,
                          &(mp_ui_datetime_props){.size = sizeof(mp_ui_datetime_props), .title = "Set the date",
                                                  .validate = no_past});
  }
}
MP_STORY_SCRIPT(mp_ui_datetime_dialog, error) { mp_story_press(story, MP_UI_ACT_ACCEPT); }

MP_STORY(mp_ui_datetime_dialog, custom_legend, 960, 720, "Time picker with a custom title and Save legend, the minute field focused") {
  static bool open = true;
  static mp_ui_datetime value = {2028, 2, 29, 6, 45};
  MP_STORY_FRAME(ui) {
    mp_ui_datetime_dialog(ui, "dialog", &open, &value,
                          &(mp_ui_datetime_props){.size = sizeof(mp_ui_datetime_props), .mode = MP_UI_DATETIME_TIME,
                                                  .title = "Wake-up time", .confirm = "Save"});
  }
}
MP_STORY_SCRIPT(mp_ui_datetime_dialog, custom_legend) { mp_story_press(story, MP_UI_ACT_RIGHT); }
