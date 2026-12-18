/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Text field (MP_UI_FEATURE_TEXT_INPUT): a settings row with the text as its value; Accept opens the keyboard. */
#include "story.h"

#include <string.h>

static const char *check_long(void *user, const char *text) {
  (void)user;
  (void)text;
  return "Use 3 to 63 letters, digits or hyphens, starting with a letter and not ending with a hyphen, as other "
         "devices on the network must be able to find it by this name";
}

static const char *check_name(void *user, const char *text) {
  (void)user;
  return strlen(text) < 3 ? "Use at least 3 characters" : NULL;
}

MP_STORY(mp_ui_text_field, closed, 960, 240, "Closed fields: a device name, an empty one with its placeholder, a disabled one") {
  static char name[64] = "Pocket Console";
  static char host[64] = "";
  static char locked[64] = "Managed by setup";
  MP_STORY_FRAME(ui) {
    mp_ui_text_field(ui, "name", "Device name", name, sizeof name, NULL);
    mp_ui_text_field(ui, "host", "Network name", host, sizeof host,
                     &(mp_ui_text_field_props){.size = sizeof(mp_ui_text_field_props), .placeholder = "Not set"});
    mp_ui_text_field(ui, "locked", "Account", locked, sizeof locked,
                     &(mp_ui_text_field_props){.size = sizeof(mp_ui_text_field_props), .disabled = true});
  }
}

MP_STORY(mp_ui_text_field, longest, 960, 160, "The longest value a row should carry: the text is cut with an ellipsis") {
  static char name[128] = "Living room handheld with the extra long name given at first setup";
  MP_STORY_FRAME(ui) {
    mp_ui_text_field(ui, "name", "Device name", name, sizeof name, NULL);
  }
}

MP_STORY(mp_ui_text_field, opened, 960, 720, "Accept opened the keyboard on a device name: title, text panel, keys, Done and Cancel legends") {
  static char name[64] = "Pocket Console";
  MP_STORY_FRAME(ui) {
    mp_ui_text_field(ui, "name", "Device name", name, sizeof name,
                     &(mp_ui_text_field_props){.size = sizeof(mp_ui_text_field_props), .title = "Device name"});
  }
}
MP_STORY_SCRIPT(mp_ui_text_field, opened) { mp_story_press(story, MP_UI_ACT_ACCEPT); }

MP_STORY(mp_ui_text_field, select_all, 960, 720, "Opened with select_all: the whole text is selected, so typing replaces it") {
  static char name[64] = "Pocket Console";
  MP_STORY_FRAME(ui) {
    mp_ui_text_field(ui, "name", "Device name", name, sizeof name,
                     &(mp_ui_text_field_props){.size = sizeof(mp_ui_text_field_props), .select_all = true,
                                               .title = "Device name"});
  }
}
MP_STORY_SCRIPT(mp_ui_text_field, select_all) { mp_story_press(story, MP_UI_ACT_ACCEPT); }

MP_STORY(mp_ui_text_field, password, 960, 720, "A Wi-Fi password, shown as asterisks in the panel, with a confirm legend") {
  static char pass[64] = "harbor-lights-42";
  MP_STORY_FRAME(ui) {
    mp_ui_text_field(ui, "pass", "Password", pass, sizeof pass,
                     &(mp_ui_text_field_props){.size = sizeof(mp_ui_text_field_props), .kind = MP_UI_TEXT_PASSWORD,
                                               .title = "Wi-Fi password", .confirm = "Join"});
  }
}
MP_STORY_SCRIPT(mp_ui_text_field, password) { mp_story_press(story, MP_UI_ACT_ACCEPT); }

MP_STORY(mp_ui_text_field, validation_error, 960, 720, "Start on a too-short name: the keyboard stays open and shows the validate message") {
  static char name[64] = "ab";
  MP_STORY_FRAME(ui) {
    mp_ui_text_field(ui, "name", "Device name", name, sizeof name,
                     &(mp_ui_text_field_props){.size = sizeof(mp_ui_text_field_props), .title = "Device name",
                                               .validate = check_name});
  }
}
MP_STORY_SCRIPT(mp_ui_text_field, validation_error) {
  mp_story_press(story, MP_UI_ACT_ACCEPT);
  mp_story_press(story, MP_UI_ACT_MENU);
}

MP_STORY(mp_ui_text_field, validation_error_longest, 960, 720, "A validate message longer than two lines ends in dots in the panel (2.17.0)") {
  static char name[64] = "-pocket-";
  MP_STORY_FRAME(ui) {
    mp_ui_text_field(ui, "name", "Device name", name, sizeof name,
                     &(mp_ui_text_field_props){.size = sizeof(mp_ui_text_field_props), .title = "Device name",
                                               .validate = check_long});
  }
}
MP_STORY_SCRIPT(mp_ui_text_field, validation_error_longest) {
  mp_story_press(story, MP_UI_ACT_ACCEPT);
  mp_story_press(story, MP_UI_ACT_MENU);
}
