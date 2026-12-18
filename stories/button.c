/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Button (2.5.0): one action that stands on its own. */
#include "story.h"

MP_STORY(mp_ui_button, focused, 480, 120, "A button holding focus: the row focus colours, Accept's legend is its label") {
  MP_STORY_FRAME(ui) {
    if (mp_ui_button(ui, "restart", mp_story_text("label", "Restart now"), NULL))
      mp_story_action("restart", "pressed");
  }
}

MP_STORY(mp_ui_button, unfocused, 480, 160, "Two buttons: the second, not focused, is the surface colour with a border") {
  MP_STORY_FRAME(ui) {
    mp_ui_button(ui, "restart", "Restart now", NULL);
    mp_ui_button(ui, "later", "Later", NULL);
  }
}

MP_STORY(mp_ui_button, disabled, 480, 160, "A disabled button: muted, never focused, Accept ignored") {
  MP_STORY_FRAME(ui) {
    mp_ui_button(ui, "restart", "Restart now", NULL);
    mp_ui_button(ui, "update", "Install update", &(mp_ui_row_props){.disabled = mp_story_bool("disabled", true)});
  }
}

MP_STORY(mp_ui_button, longest, 960, 120, "The longest label a button should carry: as wide as its text") {
  MP_STORY_FRAME(ui) {
    mp_ui_button(ui, "restore", "Restore the backup and restart the device", NULL);
  }
}
