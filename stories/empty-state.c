/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* EmptyState: an icon, a title and a hint, centred in the space it is given. */
#include "story.h"

MP_STORY(mp_ui_empty_state, default, 640, 320, "An empty folder: icon, title and hint centred") {
  MP_STORY_FRAME(ui) {
    mp_ui_empty_state(ui, "empty",
                      &(mp_ui_empty_state_props){
                          .icon = MP_UI_ICON_FOLDER, .title = mp_story_text("title", "This folder is empty"),
                          .hint = mp_story_text("hint", "Copy games to the memory card to see them here.")});
  }
}

MP_STORY(mp_ui_empty_state, title_only, 480, 240, "A title with no icon and no hint") {
  MP_STORY_FRAME(ui) {
    mp_ui_empty_state(ui, "empty", &(mp_ui_empty_state_props){.title = "No screenshots yet"});
  }
}

MP_STORY(mp_ui_empty_state, longest, 480, 560, "A long title and hint wrap and stay centred") {
  MP_STORY_FRAME(ui) {
    mp_ui_empty_state(ui, "empty",
                      &(mp_ui_empty_state_props){
                          .icon = MP_UI_ICON_SD_CARD, .title = "No memory card found in the card slot",
                          .hint = "Insert a memory card with your games on it, then close and reopen the library. "
                                  "Saves stay on the device until a card is back."});
  }
}
