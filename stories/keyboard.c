/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Floating keyboard (2.7.0): the PocketKeys keys alone, over a screen that shows the text itself. */
#include "story.h"

MP_STORY(mp_ui_keyboard, empty, 960, 720, "The floating keyboard at the bottom over a search screen with empty text") {
  static bool shown = true;
  static char text[64] = "";
  MP_STORY_FRAME(ui) {
    mp_ui_search_input(ui, "input", text,
                       &(mp_ui_search_input_props){.size = sizeof(mp_ui_search_input_props),
                                                   .placeholder = "Search the library", .active = shown});
    mp_story_event("keyboard", mp_ui_keyboard(ui, "keyboard", &shown, text, sizeof text, NULL),
                   "changed|confirmed|cancelled");
  }
}

MP_STORY(mp_ui_keyboard, typed, 960, 720, "Typing: Accept types the first key: the input above shows it, suggestions open around the key, custom legends") {
  static bool shown = true;
  static char text[64] = "";
  MP_STORY_FRAME(ui) {
    mp_ui_search_input(ui, "input", text,
                       &(mp_ui_search_input_props){.size = sizeof(mp_ui_search_input_props),
                                                   .placeholder = "Search the library", .active = shown});
    int event = mp_ui_keyboard(ui, "keyboard", &shown, text, sizeof text,
                               &(mp_ui_keyboard_props){.size = sizeof(mp_ui_keyboard_props),
                                                       .confirm = mp_story_text("confirm", "Results"),
                                                       .cancel = mp_story_text("cancel", "Close")});
    if (mp_story_event("keyboard", event, "changed|confirmed|cancelled"))
      mp_story_action("text", "%s", text);
  }
}
MP_STORY_SCRIPT(mp_ui_keyboard, typed) {
  mp_story_press(story, MP_UI_ACT_ACCEPT);
  mp_story_wait(story, 1000);
}
