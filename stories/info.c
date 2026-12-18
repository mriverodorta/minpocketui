/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* InfoSection, InfoField, InfoTitle and InfoFact: rows of facts about one thing, for drawers and details panes. */
#include "story.h"

MP_STORY(mp_ui_info_section, default, 480, 480, "Two sections of fields: a small accent title over a rule, muted labels over their values") {
  MP_STORY_FRAME(ui) {
    mp_ui_info_section(ui, "section", 0, "GAME");
    mp_ui_info_field(ui, "field", 0, "Title", "Harbor Lights");
    mp_ui_info_field(ui, "field", 1, "System", "Handheld");
    mp_ui_info_field(ui, "field", 2, "Last played", "6 Dec 2026, 21:14");
    mp_ui_info_section(ui, "section", 1, "FILE");
    mp_ui_info_field(ui, "field", 3, "Size", "16 MiB");
    mp_ui_info_field(ui, "field", 4, "Location", "Games card");
  }
}

MP_STORY(mp_ui_info_field, longest, 480, 480, "A value too long for one line wraps within the width; an empty value leaves its label alone") {
  MP_STORY_FRAME(ui) {
    mp_ui_info_section(ui, "section", 0, "FILE");
    mp_ui_info_field(ui, "field", 0, mp_story_text("label", "Name"),
                     mp_story_text("value", "Harbor Lights - Director's Cut (Disc 2 of 3) [Rev A] (Region Free) "
                                            "(Translated)"));
    mp_ui_info_field(ui, "field", 1, "Note", "");
  }
}

MP_STORY(mp_ui_info_field, no_spaces, 480, 420, "A path and a code without spaces break between letters inside the width") {
  MP_STORY_FRAME(ui) {
    mp_ui_info_section(ui, "section", 0, "SAVE");
    mp_ui_info_field(ui, "field", 0, "Folder", "/storage/games/saves/states/GameBoyAdvance/HarborLights-DirectorsCut.state.auto");
    mp_ui_info_field(ui, "field", 1, "SHA-1", "9f2c4be1a07d55c3e8b9f01d2a6c7e4b3d8f9a10");
  }
}

MP_STORY(mp_ui_info_title, default, 480, 300, "The compact form: a name in small type, then one-line facts with their punctuation") {
  MP_STORY_FRAME(ui) {
    mp_ui_info_title(ui, "title", 0, "Harbor Lights");
    mp_ui_info_fact(ui, "fact", 0, "System:", "Handheld");
    mp_ui_info_fact(ui, "fact", 1, "Core:", "Generic core");
    mp_ui_info_fact(ui, "fact", 2, "Released:", "2002");
    mp_ui_info_fact(ui, "fact", 3, "Genre:", "Adventure");
  }
}

MP_STORY(mp_ui_info_title, longest, 480, 300, "A title of two lines then cut with an ellipsis, over facts whose long values are ellipsized") {
  MP_STORY_FRAME(ui) {
    mp_ui_info_title(ui, "title", 0, "Harbor Lights - Director's Cut and the Complete Collection of Lantern Stories and Extras");
    mp_ui_info_fact(ui, "fact", 0, "System:", "Handheld");
    mp_ui_info_fact(ui, "fact", 1, "File:", "Harbor_Lights_Directors_Cut_Disc_2_of_3_Rev_A_Region_Free_Translated.bin");
    mp_ui_info_fact(ui, "fact", 2, "Played:", "14 hours 32 minutes in 41 sessions since 6 Dec 2026");
  }
}

MP_STORY(mp_ui_info_fact, sections, 480, 420, "Compact rows grouped by sections, as a drawer that fits without scrolling") {
  MP_STORY_FRAME(ui) {
    mp_ui_info_section(ui, "section", 0, "GAME");
    mp_ui_info_title(ui, "title", 0, "Pixel Orchard");
    mp_ui_info_fact(ui, "fact", 0, "System:", "Home console");
    mp_ui_info_fact(ui, "fact", 1, "Players:", "1 to 2");
    mp_ui_info_section(ui, "section", 1, "PICTURE");
    mp_ui_info_fact(ui, "fact", 2, "Taken:", "6 Dec 2026, 21:14:05");
    mp_ui_info_fact(ui, "fact", 3, "Resolution:", "960 x 720");
    mp_ui_info_fact(ui, "fact", 4, "Size:", "148 KB");
  }
}
