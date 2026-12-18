/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Progress bar, progress view and spinner: a task that is running, done or failed. */
#include "story.h"

MP_STORY(mp_ui_progress, amounts, 480, 280, "Bars at 0, 35, 80 and 100 percent") {
  MP_STORY_FRAME(ui) {
    mp_ui_progress(ui, "p0", 0, NULL);
    mp_ui_progress(ui, "p35", 35, NULL);
    mp_ui_progress(ui, "p80", 80, NULL);
    mp_ui_progress(ui, "p100", 100, NULL);
  }
}

MP_STORY(mp_ui_progress, busy, 480, 120, "A busy bar for an unknown amount: a segment sweeping back and forth") {
  MP_STORY_FRAME(ui) {
    mp_ui_progress(ui, "busy", -1, NULL);
  }
}

MP_STORY(mp_ui_spinner, default, 240, 120, "The spinner: eight cells, one lit cell going round") {
  MP_STORY_FRAME(ui) {
    mp_ui_spinner(ui, "spinner", NULL);
  }
}

MP_STORY(mp_ui_spinner, success_colour, 240, 120, "A spinner whose lit cell takes the success colour") {
  MP_STORY_FRAME(ui) {
    mp_ui_spinner(ui, "spinner", &(mp_ui_style){.fg = MP_UI_C_SUCCESS});
  }
}

MP_STORY(mp_ui_progress_view, running, 960, 720, "A restore running at 62 percent: picture, step, bar, percentage and hint") {
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
    mp_ui_progress_view(ui, "progress",
                        &(mp_ui_progress_view_props){.size = sizeof(mp_ui_progress_view_props),
                                                     .state = MP_UI_PROGRESS_RUNNING,
                                                     .title = mp_story_text("title", "Writing system"),
                                                     .subtitle = mp_story_text("subtitle", "Version 0.1.0"),
                                                     .percent = mp_story_int("percent", 62, -1, 100),
                                                     .hint = mp_story_text("hint", "Keep the device on.")});
  }
}

MP_STORY(mp_ui_progress_view, busy, 960, 720, "A task of unknown length: the busy bar and no percentage") {
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
    mp_ui_progress_view(ui, "progress",
                        &(mp_ui_progress_view_props){.size = sizeof(mp_ui_progress_view_props),
                                                     .state = MP_UI_PROGRESS_RUNNING, .title = "Checking the card",
                                                     .subtitle = "This can take a minute", .percent = -1,
                                                     .hint = "Keep the device on."});
  }
}

MP_STORY(mp_ui_progress_view, done, 960, 720, "The task finished: result title, message and a button") {
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
    mp_ui_progress_view(ui, "progress",
                        &(mp_ui_progress_view_props){.size = sizeof(mp_ui_progress_view_props),
                                                     .state = MP_UI_PROGRESS_DONE,
                                                     .title = "Restored", .subtitle = "Version 0.1.0",
                                                     .message = "Restart to use it.", .action = "Restart now"});
  }
}

MP_STORY(mp_ui_progress_view, failed, 960, 720, "A failure: the message in the danger colour above its button") {
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
    mp_ui_progress_view(
        ui, "progress",
        &(mp_ui_progress_view_props){
            .size = sizeof(mp_ui_progress_view_props), .state = MP_UI_PROGRESS_FAILED,
            .title = "Not restored", .subtitle = "Version 0.1.0",
            .message = "Could not write the system: the card was removed. Nothing was changed.",
            .action = "Back to recovery"});
  }
}

MP_STORY(mp_ui_progress_view, failed_longest, 960, 720, "A failure message longer than six lines ends in dots above its button (2.17.0)") {
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
    mp_ui_progress_view(
        ui, "progress",
        &(mp_ui_progress_view_props){
            .size = sizeof(mp_ui_progress_view_props), .state = MP_UI_PROGRESS_FAILED,
            .title = "Artwork not downloaded", .subtitle = "Stopped at game 124 of 2000",
            .message = "The connection to the artwork service was lost three times in a row while downloading. The 123 games "
                       "already done keep their artwork and nothing else on the card was changed. Check that Wi-Fi "
                       "is on and the network reaches the internet, then start the download again from the "
                       "library; it continues where it stopped. If it keeps failing, the service may be busy: try "
                       "again later today, or switch to another network that is not behind a captive portal.",
            .action = "Back to the library"});
  }
}
