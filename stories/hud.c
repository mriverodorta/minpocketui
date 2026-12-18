/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Hud: the volume or brightness level indicator that slides down from the top edge. */
#include "story.h"

MP_STORY(mp_ui_hud, volume, 560, 120, "The volume Hud shown at 40 percent over a page") {
  static bool visible = true;
  MP_STORY_FRAME(ui) {
    mp_ui_text(ui, "behind", "Page under the HUD", NULL);
    mp_ui_hud(ui, "volume", &visible,
              &(mp_ui_hud_props){.kind = MP_UI_HUD_VOLUME, .value = 40, .minimum = 0, .maximum = 100});
  }
}

MP_STORY(mp_ui_hud, brightness_full, 560, 120, "The brightness Hud at its maximum: the track full, 100 percent") {
  static bool visible = true;
  MP_STORY_FRAME(ui) {
    mp_ui_text(ui, "behind", "Page under the HUD", NULL);
    mp_ui_hud(ui, "brightness", &visible,
              &(mp_ui_hud_props){.kind = MP_UI_HUD_BRIGHTNESS, .value = 100, .minimum = 0, .maximum = 100});
  }
}

MP_STORY(mp_ui_hud, muted, 560, 120, "The volume Hud at its minimum: an empty track, 0 percent") {
  static bool visible = true;
  MP_STORY_FRAME(ui) {
    mp_ui_text(ui, "behind", "Page under the HUD", NULL);
    mp_ui_hud(ui, "volume", &visible,
              &(mp_ui_hud_props){.kind = MP_UI_HUD_VOLUME, .value = 0, .minimum = 0, .maximum = 100});
  }
}

MP_STORY(mp_ui_hud, stepped, 960, 120, "The brightness Hud on a small scale (level 3 of 10), moved right of the usual place") {
  static bool visible = true;
  MP_STORY_FRAME(ui) {
    mp_ui_text(ui, "behind", "Page under the HUD", NULL);
    mp_ui_hud(ui, "brightness", &visible,
              &(mp_ui_hud_props){.kind = MP_UI_HUD_BRIGHTNESS, .value = 3, .minimum = 0, .maximum = 10, .x = 400});
  }
}
