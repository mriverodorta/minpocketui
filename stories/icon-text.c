/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* IconText: an icon and one line of text, the icon as tall as the text's capitals. */
#include "story.h"

MP_STORY(mp_ui_icon_text, default, 480, 120, "An icon beside a title in the default type") {
  MP_STORY_FRAME(ui) {
    mp_ui_icon_text(ui, "title", MP_UI_ICON_WIFI, mp_story_text("text", "Wi-Fi"), NULL);
  }
}

MP_STORY(mp_ui_icon_text, sizes, 480, 340, "The same pair at four type sizes: the icon follows the capitals") {
  MP_STORY_FRAME(ui) {
    mp_ui_icon_text(ui, "sm", MP_UI_ICON_FOLDER, "Games", &(mp_ui_icon_text_props){.type = MP_UI_T_SM});
    mp_ui_icon_text(ui, "md", MP_UI_ICON_FOLDER, "Games", &(mp_ui_icon_text_props){.type = MP_UI_T_MD});
    mp_ui_icon_text(ui, "lg", MP_UI_ICON_FOLDER, "Games", &(mp_ui_icon_text_props){.type = MP_UI_T_LG});
    mp_ui_icon_text(ui, "xl", MP_UI_ICON_FOLDER, "Games", &(mp_ui_icon_text_props){.type = MP_UI_T_XL});
  }
}

MP_STORY(mp_ui_icon_text, colours, 640, 200, "A warning pair with its own icon colour, and a muted one") {
  MP_STORY_FRAME(ui) {
    mp_ui_icon_text(ui, "warn", MP_UI_ICON_WARNING, "Battery is low",
                    &(mp_ui_icon_text_props){.icon_fg = MP_UI_C_DANGER});
    mp_ui_icon_text(ui, "muted", MP_UI_ICON_INFO, "Saves stay on device",
                    &(mp_ui_icon_text_props){.fg = MP_UI_C_FG_MUTED});
  }
}

MP_STORY(mp_ui_icon_text, longest, 480, 160, "A growing row with text too long for its width: cut with an ellipsis") {
  MP_STORY_FRAME(ui) {
    mp_ui_icon_text(ui, "long", MP_UI_ICON_FILE,
                    "Backup of the whole system before the update to version 0.2.0 finished yesterday evening",
                    &(mp_ui_icon_text_props){.grow = true});
  }
}
