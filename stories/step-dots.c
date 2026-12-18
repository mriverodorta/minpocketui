/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* StepDots: where a screen is in a short sequence, or that something is working. */
#include "story.h"

MP_STORY(mp_ui_step_dots, steps, 480, 120, "Five step dots with the third lit, in the footer row left of the legend bar") {
  MP_STORY_FRAME(ui) {
    MP_UI_ROW(ui, "footer", .w = MP_UI_GROW(1), .align = MP_UI_ALIGN_CENTER) {
      mp_ui_step_dots(ui, "steps", &(mp_ui_step_dots_props){.count = (unsigned)mp_story_int("count", 5, 1, 10),
                                                            .current = (unsigned)mp_story_int("current", 2, 0, 9)});
      mp_ui_open(ui, "space", 0, &(mp_ui_style){.w = MP_UI_GROW(1)});
      mp_ui_close(ui);
      mp_ui_legend_bar(ui, "legend", NULL);
    }
  }
}

MP_STORY(mp_ui_step_dots, first_and_last, 480, 160, "The first step lit, and below it the last of eight") {
  MP_STORY_FRAME(ui) {
    mp_ui_step_dots(ui, "first", &(mp_ui_step_dots_props){.count = 4, .current = 0});
    mp_ui_step_dots(ui, "last", &(mp_ui_step_dots_props){.count = 8, .current = 7});
  }
}

MP_STORY(mp_ui_step_dots, busy, 640, 160, "Busy dots centred under a title: three dots, the lit one moving") {
  MP_STORY_FRAME(ui) {
    MP_UI_COL(ui, "middle", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .gap = MP_UI_SP_3, .align = MP_UI_ALIGN_CENTER,
              .justify = MP_UI_ALIGN_CENTER) {
      mp_ui_text(ui, "title", "Checking for updates", &(mp_ui_style){.type = MP_UI_T_MD});
      mp_ui_step_dots(ui, "busy", &(mp_ui_step_dots_props){.mode = MP_UI_STEP_DOTS_BUSY});
    }
  }
}
