/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Toast stack: short messages over the screen, posted once and shown with their type's accent. */
#include "story.h"

MP_STORY(mp_ui_toast_stack, info, 640, 160, "One info toast under the status area") {
  static bool posted;
  if (!posted) {
    mp_ui_toast_post(ui, "toasts", &(mp_ui_toast){.type = MP_UI_TOAST_INFO, .message = "Screenshot saved."});
    posted = true;
  }
  MP_STORY_FRAME(ui) {
    mp_ui_text(ui, "behind", "Page", NULL);
    mp_ui_toast_stack(ui, "toasts", &(mp_ui_toast_stack_props){.top = 46});
  }
}

MP_STORY(mp_ui_toast_stack, types, 640, 320, "Three toasts, the most that show at once: neutral, alert and error (the types' accents and glyphs)") {
  static bool posted;
  if (!posted) {
    mp_ui_toast_post(ui, "toasts", &(mp_ui_toast){.type = MP_UI_TOAST_NEUTRAL, .message = "Volume locked."});
    mp_ui_toast_post(ui, "toasts", &(mp_ui_toast){.type = MP_UI_TOAST_ALERT, .message = "Game saved."});
    mp_ui_toast_post(ui, "toasts", &(mp_ui_toast){.type = MP_UI_TOAST_ERROR, .message = "Could not copy the file."});
    posted = true;
  }
  MP_STORY_FRAME(ui) {
    mp_ui_text(ui, "behind", "Page", NULL);
    mp_ui_toast_stack(ui, "toasts", &(mp_ui_toast_stack_props){.top = 46});
  }
}

MP_STORY(mp_ui_toast_stack, longest, 800, 300, "A message of the longest realistic length wraps inside its toast") {
  static bool posted;
  if (!posted) {
    mp_ui_toast_post(ui, "toasts",
                     &(mp_ui_toast){.type = MP_UI_TOAST_WARNING,
                                    .message = "The memory card is almost full: only 120 MB are left. Delete "
                                               "screenshots or old saves to keep recording your progress."});
    posted = true;
  }
  MP_STORY_FRAME(ui) {
    mp_ui_text(ui, "behind", "Page under the toast", NULL);
    mp_ui_toast_stack(ui, "toasts", &(mp_ui_toast_stack_props){.top = 46});
  }
}

MP_STORY(mp_ui_toast_stack, queued, 800, 400, "Five toasts posted at once: three show, the rest wait their turn") {
  static bool posted;
  if (!posted) {
    mp_ui_toast_post(ui, "toasts", &(mp_ui_toast){.type = MP_UI_TOAST_ALERT, .message = "Update downloaded."});
    mp_ui_toast_post(ui, "toasts", &(mp_ui_toast){.type = MP_UI_TOAST_INFO, .message = "Wi-Fi connected."});
    mp_ui_toast_post(ui, "toasts", &(mp_ui_toast){.type = MP_UI_TOAST_WARNING, .message = "Controller battery low."});
    mp_ui_toast_post(ui, "toasts", &(mp_ui_toast){.type = MP_UI_TOAST_ERROR, .message = "Cloud sync failed."});
    mp_ui_toast_post(ui, "toasts", &(mp_ui_toast){.type = MP_UI_TOAST_NEUTRAL, .message = "Queued"});
    posted = true;
  }
  MP_STORY_FRAME(ui) {
    mp_ui_text(ui, "behind", "Page", NULL);
    mp_ui_toast_stack(ui, "toasts", &(mp_ui_toast_stack_props){.top = 46});
  }
}

MP_STORY(mp_ui_toast_stack, overlong, 800, 400, "A message of the longest length a toast takes (384 bytes) runs past six lines and ends in dots (2.17.0)") {
  static bool posted;
  if (!posted) {
    mp_ui_toast_post(ui, "toasts", &(mp_ui_toast){.type = MP_UI_TOAST_WARNING, .message = "The artwork download stopped: the connection was lost three times in a row. The 123 games done keep "
                                                                     "their art and nothing else was changed. Check that Wi-Fi is on and reaches the internet, then start "
                                                                     "the download again from the library; it goes on where it stopped. If it keeps failing the service ma"
                                                                     "y be busy, so try again later or use another network."});
    posted = true;
  }
  MP_STORY_FRAME(ui) {
    mp_ui_text(ui, "behind", "Page under the toast", NULL);
    mp_ui_toast_stack(ui, "toasts", &(mp_ui_toast_stack_props){.top = 46});
  }
}
