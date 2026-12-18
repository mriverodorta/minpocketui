/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* One synthetic golden image per layout primitive, rendered through the
 * public API (declare, step, render) with the default tokens.
 *
 *   test-goldens SCENE GOLDEN.ppm ACTUAL.ppm
 *
 * MP_UI_UPDATE_GOLDEN=1 rewrites GOLDEN.ppm; then update tests/golden/SHA256SUMS. */
#include <minpocket/ui/ui.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/canvas.h"
#include "markup-host.h"

static int W = 192, H = 128; /* per scene */

/* A synthetic 8x6 image: four colour quadrants and a white diagonal. */
static uint32_t image_pixels[6 * 8];
static const mp_ui_image test_image = {sizeof(mp_ui_image), image_pixels, 8, 6, 8, 1, 0};

static uint32_t shot[16 * 12];
static const mp_ui_image shot_image = {sizeof(mp_ui_image), shot, 16, 12, 16, 1, 1};

static void make_image(void) {
  for (unsigned i = 0; i < 16 * 12; ++i) /* XRGB bands, alpha 0 */
    shot[i] = (i % 16 < 8 ? 0x007aa2f7u : 0x00e0af68u) ^ (i / 16 < 6 ? 0 : 0x00303030u);
  static const uint32_t quad[4] = {0xfff7768eu, 0xff9ece6au, 0xff7aa2f7u, 0xffe0af68u};
  for (int y = 0; y < 6; ++y)
    for (int x = 0; x < 8; ++x)
      image_pixels[y * 8 + x] = x == y ? 0xffffffffu : quad[(y >= 3) * 2 + (x >= 4)];
}

static void scene_box(mp_ui *ui, void *user) {
  (void)user;
  MP_UI_COL(ui, "root", .p = MP_UI_SP_2, .gap = MP_UI_SP_2, .bg = MP_UI_C_BG) {
    MP_UI_BOX(ui, "outer", .w = MP_UI_GROW(1), .p = MP_UI_SP_2, .bg = MP_UI_C_SURFACE, .border = MP_UI_B_1) {
      MP_UI_BOX(ui, "inner", .w = MP_UI_GROW(1), .h = MP_UI_FIXED(MP_UI_SZ_ICON_SM), .bg = MP_UI_C_SURFACE_2,
                .border = MP_UI_B_3, .border_color = MP_UI_C_FOCUS) {}
    }
    MP_UI_ROW(ui, "swatches", .gap = MP_UI_SP_1) {
      static const uint8_t roles[] = {MP_UI_C_ACCENT, MP_UI_C_SELECTION, MP_UI_C_INFO, MP_UI_C_DANGER,
                                      MP_UI_C_WARNING, MP_UI_C_SUCCESS};
      for (unsigned i = 0; i < sizeof(roles); ++i) {
        mp_ui_open(ui, "swatch", i, &(mp_ui_style){.w = MP_UI_FIXED(MP_UI_SZ_LEGEND), .h = MP_UI_FIXED(MP_UI_SZ_LEGEND),
                                                   .bg = roles[i]});
        mp_ui_close(ui);
      }
    }
  }
}

static void scene_row(mp_ui *ui, void *user) {
  (void)user;
  static const uint8_t justify[] = {MP_UI_ALIGN_START, MP_UI_ALIGN_CENTER, MP_UI_ALIGN_END};
  MP_UI_COL(ui, "root", .p = MP_UI_SP_1, .gap = MP_UI_SP_1, .bg = MP_UI_C_BG) {
    for (unsigned i = 0; i < 3; ++i) {
      mp_ui_open(ui, "row", i, &(mp_ui_style){.dir = MP_UI_DIR_ROW, .w = MP_UI_GROW(1), .h = MP_UI_FIXED(MP_UI_SZ_ICON_SM),
                                              .gap = MP_UI_SP_1, .justify = justify[i], .align = justify[i],
                                              .bg = MP_UI_C_SURFACE});
      mp_ui_text(ui, "a", "Row", &(mp_ui_style){.type = MP_UI_T_XS, .bg = MP_UI_C_SELECTION});
      MP_UI_BOX(ui, "dot", .w = MP_UI_FIXED(MP_UI_SZ_LEGEND), .h = MP_UI_FIXED(MP_UI_SZ_LEGEND), .bg = MP_UI_C_ACCENT) {}
      mp_ui_close(ui);
    }
    MP_UI_ROW(ui, "grow", .w = MP_UI_GROW(1), .gap = MP_UI_SP_1) {
      MP_UI_BOX(ui, "left", .w = MP_UI_GROW(1), .h = MP_UI_FIXED(MP_UI_SZ_LEGEND), .bg = MP_UI_C_INFO) {}
      MP_UI_BOX(ui, "fixed", .w = MP_UI_FIXED(MP_UI_SZ_ICON_SM), .h = MP_UI_FIXED(MP_UI_SZ_LEGEND), .bg = MP_UI_C_FG) {}
      MP_UI_BOX(ui, "right", .w = MP_UI_GROW(1), .h = MP_UI_FIXED(MP_UI_SZ_LEGEND), .bg = MP_UI_C_SUCCESS) {}
    }
  }
}

static void scene_col(mp_ui *ui, void *user) {
  (void)user;
  MP_UI_ROW(ui, "root", .p = MP_UI_SP_1, .gap = MP_UI_SP_1, .bg = MP_UI_C_BG) {
    MP_UI_COL(ui, "pct", .w = MP_UI_PCT(50), .h = MP_UI_GROW(1), .gap = MP_UI_SP_1, .p = MP_UI_SP_1,
              .bg = MP_UI_C_SURFACE) {
      for (unsigned i = 0; i < 4; ++i) {
        mp_ui_open(ui, "bar", i, &(mp_ui_style){.w = MP_UI_PCT((uint16_t)(25 * (i + 1))), .h = MP_UI_FIXED(MP_UI_SZ_LEGEND),
                                                .bg = MP_UI_C_ACCENT});
        mp_ui_close(ui);
      }
    }
    MP_UI_COL(ui, "aligned", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .align = MP_UI_ALIGN_CENTER,
              .justify = MP_UI_ALIGN_END, .gap = MP_UI_SP_1, .bg = MP_UI_C_SURFACE_2) {
      mp_ui_text(ui, "one", "Col", &(mp_ui_style){.type = MP_UI_T_SM});
      mp_ui_text(ui, "two", "end", &(mp_ui_style){.type = MP_UI_T_XS, .fg = MP_UI_C_FG_SUBTLE});
    }
  }
}

static void scene_stack(mp_ui *ui, void *user) {
  (void)user;
  MP_UI_COL(ui, "root", .p = MP_UI_SP_2, .bg = MP_UI_C_BG) {
    MP_UI_STACK(ui, "card", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
      mp_ui_image_element(ui, "art", &test_image, MP_UI_FIT_COVER,
                          &(mp_ui_style){.w = MP_UI_GROW(1), .h = MP_UI_GROW(1)});
      MP_UI_COL(ui, "shade", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .justify = MP_UI_ALIGN_END, .p = MP_UI_SP_2) {
        MP_UI_BOX(ui, "caption", .w = MP_UI_GROW(1), .px = MP_UI_SP_2, .py = MP_UI_SP_1, .bg = MP_UI_C_SURFACE_2) {
          mp_ui_text(ui, "title", "On top", &(mp_ui_style){.type = MP_UI_T_SM});
        }
      }
      MP_UI_BOX(ui, "badge", .p = MP_UI_SP_1, .bg = MP_UI_C_ACCENT) {
        mp_ui_text(ui, "n", "3", &(mp_ui_style){.type = MP_UI_T_XS, .fg = MP_UI_C_FOCUS_FG});
      }
    }
  }
}

static void scene_text(mp_ui *ui, void *user) {
  (void)user;
  MP_UI_COL(ui, "root", .p = MP_UI_SP_1, .gap = MP_UI_SP_1, .bg = MP_UI_C_BG, .type = MP_UI_T_XS) {
    MP_UI_BOX(ui, "wrap", .w = MP_UI_GROW(1), .bg = MP_UI_C_SURFACE) {
      mp_ui_text(ui, "t", "Words wrap inside the box", NULL);
    }
    MP_UI_ROW(ui, "single", .w = MP_UI_PCT(60), .bg = MP_UI_C_SURFACE, .clip = 1) {
      mp_ui_text(ui, "t", "Ellipsis cuts this long line",
                 &(mp_ui_style){.lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS, .fg = MP_UI_C_FG_MUTED});
    }
    MP_UI_BOX(ui, "capped", .w = MP_UI_GROW(1), .bg = MP_UI_C_SURFACE) {
      /* clipped on purpose (.clip): the scene shows the line limit itself */
      mp_ui_text(ui, "t", "At most two lines of text here", &(mp_ui_style){.lines = 2, .clip = 1, .fg = MP_UI_C_INFO});
    }
    MP_UI_BOX(ui, "center", .w = MP_UI_GROW(1), .align = MP_UI_ALIGN_CENTER, .bg = MP_UI_C_FOCUS_BG) {
      mp_ui_text(ui, "t", "\xc3\xa9t\xc3\xa9 SM", &(mp_ui_style){.type = MP_UI_T_SM, .fg = MP_UI_C_FOCUS_FG});
    }
  }
}

static void scene_image(mp_ui *ui, void *user) {
  (void)user;
  static const mp_ui_fit fits[] = {MP_UI_FIT_STRETCH, MP_UI_FIT_CONTAIN, MP_UI_FIT_COVER};
  MP_UI_COL(ui, "root", .p = MP_UI_SP_1, .gap = MP_UI_SP_1, .bg = MP_UI_C_BG) {
    MP_UI_ROW(ui, "fits", .w = MP_UI_GROW(1), .gap = MP_UI_SP_1) {
      for (unsigned i = 0; i < 3; ++i) {
        mp_ui_open(ui, "cell", i, &(mp_ui_style){.w = MP_UI_GROW(1), .h = MP_UI_FIXED(MP_UI_SZ_ROW_LG),
                                                 .bg = MP_UI_C_SURFACE});
        mp_ui_image_element(ui, "img", &test_image, fits[i], &(mp_ui_style){.w = MP_UI_GROW(1), .h = MP_UI_GROW(1)});
        mp_ui_close(ui);
      }
    }
    MP_UI_ROW(ui, "natural", .gap = MP_UI_SP_1) {
      mp_ui_image_element(ui, "img", &test_image, MP_UI_FIT_STRETCH, NULL); /* own size */
      mp_ui_image_element(ui, "big", &test_image, MP_UI_FIT_STRETCH,
                          &(mp_ui_style){.w = MP_UI_FIXED(MP_UI_SZ_ICON_SM), .h = MP_UI_FIXED(MP_UI_SZ_LEGEND)});
    }
  }
}

/* Settings components: a rail, a page of rows and the legend bar, with the
 * first category and the first row focused as on the first frame. */
static void scene_settings(mp_ui *ui, void *user) {
  (void)user;
  static const mp_ui_rail_item items[] = {
      {"Display", MP_UI_ICON_MONITOR, NULL}, {"Sound", MP_UI_ICON_VOLUME, NULL}, {"Network", MP_UI_ICON_WIFI, NULL}};
  static const mp_ui_choice rates[] = {{"60 Hz", 60}, {"120 Hz", 120}};
  static unsigned category = 0;
  static int brightness = 70, rate = 60;
  static bool dim = true;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM) {
    MP_UI_ROW(ui, "main", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .pt = MP_UI_SP_2) {
      mp_ui_id page = mp_ui_id_of(ui, "page", 0);
      mp_ui_rail(ui, "rail", &category, items, 3, page);
      MP_UI_PAGE(ui, "page", mp_ui_id_of(ui, "rail", 0), .title = "Display", .icon = MP_UI_ICON_MONITOR) {
        mp_ui_slider_row(ui, "brightness", "Brightness", &brightness, 0, 100, 5, NULL);
        mp_ui_select_row(ui, "rate", "Refresh rate", &rate, rates, 2, NULL);
        mp_ui_switch_row(ui, "dim", "Dim first", &dim, NULL);
        mp_ui_nav_row(ui, "reset", "Reset", NULL, NULL);
        mp_ui_value_row(ui, "safe", "Fallback", "On", &(mp_ui_row_props){.disabled = true});
      }
    }
    mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
    mp_ui_open(ui, "bottom", 0, &(mp_ui_style){.h = MP_UI_PX(8)}); /* 2.15.0: the bar holds its line (was 16, the bar 32) */
    mp_ui_close(ui);
  }
}

/* A choice dialog over its scrim. */
static void scene_dialog(mp_ui *ui, void *user) {
  (void)user;
  static const mp_ui_choice rates[] = {{"60 Hz", 60}, {"90 Hz", 90}, {"120 Hz", 120}};
  static int rate = 90;
  static bool open = true;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM) {
    mp_ui_text(ui, "behind", "Behind the scrim", NULL);
    mp_ui_choice_dialog(ui, "rate", &open, "Refresh rate", &rate, rates, 3);
  }
}


/* 2.4.0: the date and time pickers (proposal 0010) over a page; 720x360 keeps the goldens under the 1 MiB limit. */
static void datetime_scene(mp_ui *ui, uint8_t mode, bool hour12) {
  static mp_ui_datetime value = {2026, 12, 10, 14, 5};
  static bool open = true;
  open = true;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG) {
    mp_ui_text(ui, "behind", "Date & Time", NULL);
    mp_ui_datetime_dialog(ui, "picker", &open, &value,
                          &(mp_ui_datetime_props){.size = sizeof(mp_ui_datetime_props), .mode = mode, .hour12 = hour12,
                                                  .min = {2026, 12, 1, 0, 0}, .max = {2099, 12, 31, 23, 59}});
  }
}
/* 2.5.0: the progress view (proposal 0011) running, done and failed, with a 32x32 picture; 640x420 (2.11.0: 400 was 2 px short of the running view). */
static uint32_t mark_pixels[32 * 32];
static void progress_scene(uint8_t state, mp_ui *ui) {
  static mp_ui_image mark;
  if (!mark.pixels) {
    for (int y = 0; y < 32; ++y)
      for (int x = 0; x < 32; ++x)
        mark_pixels[y * 32 + x] = (x < 4 || x > 27 || y < 4 || y > 27) ? 0 : ((x / 4 + y / 4) % 2 ? 0xff7c6cf0u : 0xff22e5eeu);
    mark = (mp_ui_image){.size = sizeof(mark), .pixels = mark_pixels, .width = 32, .height = 32, .stride = 32,
                         .generation = 1};
  }
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM) {
    mp_ui_progress_view(ui, "progress",
                        &(mp_ui_progress_view_props){
                            .size = sizeof(mp_ui_progress_view_props), .state = state, .image = &mark,
                            .title = state == MP_UI_PROGRESS_RUNNING ? "Writing system"
                                     : state == MP_UI_PROGRESS_DONE  ? "Restored"
                                                                     : "Not restored",
                            .subtitle = "Version 0.1.0", .percent = 62, .hint = "Keep the device on.",
                            .message = state == MP_UI_PROGRESS_DONE ? "Restart to use it."
                                                                    : "Could not write the system. Nothing was changed.",
                            .action = state == MP_UI_PROGRESS_DONE ? "Restart now" : "Back to recovery"});
    mp_ui_legend_bar(ui, "legend", NULL);
    mp_ui_open(ui, "bottom", 0, &(mp_ui_style){.h = MP_UI_PX(8)});
    mp_ui_close(ui);
  }
}
static void scene_progress_running(mp_ui *ui, void *user) { (void)user; progress_scene(MP_UI_PROGRESS_RUNNING, ui); }
static void scene_progress_done(mp_ui *ui, void *user) { (void)user; progress_scene(MP_UI_PROGRESS_DONE, ui); }
static void scene_progress_failed(mp_ui *ui, void *user) { (void)user; progress_scene(MP_UI_PROGRESS_FAILED, ui); }

/* 2.9.0: step dots (proposal 0015), 480x240: busy dots centred under a title, and a footer with five step dots (the
 * third lit) left of the legend bar, as the first-run wizard uses them. */
static void scene_step_dots(mp_ui *ui, void *user) {
  (void)user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM) {
    MP_UI_COL(ui, "middle", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .gap = MP_UI_SP_3, .align = MP_UI_ALIGN_CENTER,
              .justify = MP_UI_ALIGN_CENTER) {
      mp_ui_text(ui, "title", "First-time setup", &(mp_ui_style){.type = MP_UI_T_MD});
      mp_ui_step_dots(ui, "busy", &(mp_ui_step_dots_props){.mode = MP_UI_STEP_DOTS_BUSY});
    }
    /* 2.15.0: the legend bar is 40 px (was 32 with 8 below it): 8 less padding, dots centred on its first 32 */
    MP_UI_ROW(ui, "footer", .w = MP_UI_GROW(1), .px = MP_UI_SP_6, .pb = MP_UI_SP_2, .align = MP_UI_ALIGN_START,
              .focus = MP_UI_FOCUSABLE) {
      mp_ui_handles(ui, MP_UI_ACT_BACK, "Back");
      mp_ui_handles(ui, MP_UI_ACT_ACCEPT, "Next");
      MP_UI_ROW(ui, "dots", .h = MP_UI_PX(32), .align = MP_UI_ALIGN_CENTER) {
        mp_ui_step_dots(ui, "steps", &(mp_ui_step_dots_props){.count = 5, .current = 2});
      }
      mp_ui_open(ui, "space", 0, &(mp_ui_style){.w = MP_UI_GROW(1)});
      mp_ui_close(ui);
      mp_ui_legend_bar(ui, "legend", NULL);
    }
  }
}

/* 2.10.0 (proposal 0017): the step page with settings rows (two disabled, skipped; the last row's A legend "Next"),
 * with choice cards (the second disabled), and centred with no body. */
static void scene_step_page_rows(mp_ui *ui, void *user) {
  (void)user;
  static const mp_ui_step_line lines[] = {{"Getting the time from the network", MP_UI_T_SM, 0}};
  mp_ui_step_event ev;
  MP_UI_STEP_PAGE(ui, "page", ev, .title = "Date & time", .icon = MP_UI_ICON_GLOBE, .busy = true, .lines = lines,
                  .line_count = 1, .body = true, .steps = 4, .step = 1, .back = "Back") {
    MP_UI_COL(ui, "rows", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
      bool on = true;
      mp_ui_id first = mp_ui_id_of(ui, "auto", 0);
      mp_ui_switch_row(ui, "auto", "Set time automatically", &on, NULL);
      const mp_ui_row_props off = {.size = sizeof off, .disabled = true};
      mp_ui_nav_row(ui, "date", "Date", "2026-12-17", &off);
      mp_ui_nav_row(ui, "time", "Time", "10:04 PM", &off);
      mp_ui_id next = mp_ui_id_of(ui, "next", 0);
      mp_ui_nav_row(ui, "next", "Next", NULL, &(mp_ui_row_props){.size = sizeof(mp_ui_row_props), .accept = "Next"});
      if (mp_ui_focused(ui) == first) /* show the Next row focused, with its own legend */
        mp_ui_focus(ui, next);
    }
  }
  (void)ev;
}

/* 2.11.0: the step page's worst case on the 960x720 screen: header, clock and date side by side, busy dots, a note,
 * and more rows than fit, the last one focused: the body scrolls it into view and the footer stays at the bottom. */
static void scene_step_page_worst(mp_ui *ui, void *user) {
  (void)user;
  static const mp_ui_step_line lines[] = {{"10:42 PM", MP_UI_T_MD, MP_UI_C_FG},
                                          {"2026-12-17", MP_UI_T_MD, MP_UI_C_INFO},
                                          {"Not connected: turn this off to set the time by hand", MP_UI_T_SM,
                                           MP_UI_C_FG_MUTED}};
  mp_ui_step_event ev;
  MP_UI_STEP_PAGE(ui, "page", ev, .title = "Date & time", .icon = MP_UI_ICON_GLOBE, .busy = true, .lines = lines,
                  .line_count = 3, .lines_beside = 2, .body = true, .steps = 4, .step = 1, .back = "Back") {
    bool on = false;
    mp_ui_id first = mp_ui_id_of(ui, "auto", 0);
    mp_ui_switch_row(ui, "auto", "Set time automatically", &on, NULL);
    static const char *const names[] = {"Date", "Time", "Timezone", "Clock display", "Region", "Format", "First day",
                                        "Week numbers"};
    for (unsigned i = 0; i < 8; ++i)
      mp_ui_nav_row(ui, names[i], names[i], "a value", NULL);
    mp_ui_id next = mp_ui_id_of(ui, "next", 0);
    mp_ui_nav_row(ui, "next", "Next", NULL, &(mp_ui_row_props){.size = sizeof(mp_ui_row_props), .accept = "Next"});
    if (mp_ui_focused(ui) == first)
      mp_ui_focus(ui, next);
  }
  (void)ev;
}

static unsigned step_card = 0;
static void scene_step_page_cards(mp_ui *ui, void *user) {
  (void)user;
  /* one line each: the 720x480 scene is shorter than the device's 960x720, where the wizard's two lines fit */
  static const mp_ui_choice_card cards[] = {
      {.icon = MP_UI_ICON_SD_CARD, .title = "Run from card", .lines = {"Device unchanged"}, .tag = "Recommended"},
      {.icon = MP_UI_ICON_HANDHELD, .title = "Install", .lines = {"Backup first"}, .tag = "Coming soon",
       .disabled = true}};
  mp_ui_step_event ev;
  MP_UI_STEP_PAGE(ui, "page", ev, .title = "Where to run", .icon = MP_UI_ICON_GAMEPAD, .body = true, .steps = 4,
                  .step = 3, .back = "Back") {
    mp_ui_choice_cards(ui, "cards", cards, 2, &step_card, NULL);
  }
  (void)ev;
}

static void scene_step_page_centred(mp_ui *ui, void *user) {
  (void)user;
  static const mp_ui_step_line lines[] = {{"No update available", MP_UI_T_MD, 0},
                                          {"MinPocket is up to date", MP_UI_T_SM, MP_UI_C_INFO}};
  mp_ui_step_event ev;
  MP_UI_STEP_PAGE(ui, "page", ev, .title = "Updates", .icon = MP_UI_ICON_DOWNLOAD, .lines = lines, .line_count = 2,
                  .status = "Checked just now", .steps = 4, .step = 2, .accept = "Next", .back = "Back") {}
  (void)ev;
}

/* 2.7.0: the search screen (proposal 0013) at 720x480 under the 1 MiB limit: search-typing with the floating keyboard
 * over the results, search-results with the second row focused, its matches drawn, and search-empty. */
static uint32_t search_thumb_px[64 * 64], search_back_px[160 * 90];
static mp_ui_image search_thumb, search_back;
static const mp_ui_media_tag search_tags[] = {{MP_UI_ICON_HANDHELD, MP_UI_C_ACCENT, "On device"},
                                              {MP_UI_ICON_SD_CARD, 0, "SD card"}};
static const uint16_t search_matches[][2] = {{0, 1}, {4, 6}};
static void search_row(mp_ui *ui, unsigned index, mp_ui_media_row *r, void *user) {
  (void)ui, (void)user;
  static const char *const titles[] = {"Tiny Knight", "Tower Defense Club and the Long Night of the Seven Moons",
                                       "Tea Time Tactics", "The Lost Tower", "Night Market"};
  r->title = titles[index % 5];
  r->detail = "2025 / Example / Puzzle";
  r->brief = index % 2 ? "GBA / 2025" : NULL;
  r->heading = index == 1 ? "Tower Defense Club\nThe Long Night of the Seven Moons" : NULL;
  r->tags = &search_tags[index % 2];
  r->tag_count = 1;
  r->thumb = index == 2 ? NULL : &search_thumb;
  r->backdrop = index == 2 ? NULL : &search_back;
  r->matches = search_matches;
  r->match_count = 2;
}
static void search_scene(mp_ui *ui, bool typing, unsigned count) {
  if (!search_thumb.pixels) {
    for (int i = 0; i < 64 * 64; ++i)
      search_thumb_px[i] = ((i % 64) / 8 + (i / 64) / 8) % 2 ? 0xff3c8c50u : 0xff1e4628u;
    for (int i = 0; i < 160 * 90; ++i)
      search_back_px[i] = 0xff000000u | (uint32_t)((i % 160) * 255 / 160) << 16 | (uint32_t)((i / 160) * 255 / 90) << 8 | 0x80u;
    search_thumb = (mp_ui_image){.size = sizeof(mp_ui_image), .pixels = search_thumb_px, .width = 64, .height = 64,
                                 .generation = 1, .opaque = 1};
    search_back = (mp_ui_image){.size = sizeof(mp_ui_image), .pixels = search_back_px, .width = 160, .height = 90,
                                .generation = 1, .opaque = 1};
  }
  static bool shown;
  static unsigned focused = 1;
  static bool once;
  if (!once) {
    shown = typing;
    once = true;
  }
  /* pb: the legend's glyphs hang below its bar; without room under it they were cut by the edge (2.11.0 check) */
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .pb = MP_UI_SP_2, .bg = MP_UI_C_BG, .fg = MP_UI_C_FG) {
    MP_UI_COL(ui, "top", .w = MP_UI_GROW(1), .px = MP_UI_SP_6, .pt = MP_UI_SP_3, .pb = MP_UI_SP_2) {
      mp_ui_search_input(ui, "input", count ? "t" : "",
                         &(mp_ui_search_input_props){.size = sizeof(mp_ui_search_input_props), .active = typing,
                                                     .count = (int)count});
    }
    mp_ui_id list = mp_ui_id_of(ui, "results", 0);
    mp_ui_media_list(ui, "results", count, &focused, search_row, NULL,
                     &(mp_ui_media_list_props){.size = sizeof(mp_ui_media_list_props), .accept = "Play",
                                               .show_matches = !typing,
                                               .empty = &(mp_ui_empty_state_props){
                                                   .size = sizeof(mp_ui_empty_state_props), .title = "Type a game title"}});
    if (!typing) {
      mp_ui_legend_bar(ui, "legend", NULL);
      mp_ui_focus(ui, list);
    }
    char query[8] = "t";
    if (!count)
      query[0] = 0;
    mp_ui_keyboard(ui, "keyboard", &shown, query, sizeof(query),
                   &(mp_ui_keyboard_props){.size = sizeof(mp_ui_keyboard_props), .confirm = "Results",
                                            .cancel = "Back"});
  }
}
static void scene_search_typing(mp_ui *ui, void *user) { (void)user; search_scene(ui, true, 5); }
static void scene_search_results(mp_ui *ui, void *user) { (void)user; search_scene(ui, false, 5); }
static void scene_search_empty(mp_ui *ui, void *user) { (void)user; search_scene(ui, true, 0); }

static void scene_datetime_date(mp_ui *ui, void *user) { (void)user; datetime_scene(ui, MP_UI_DATETIME_DATE, false); }
static void scene_datetime_time(mp_ui *ui, void *user) { (void)user; datetime_scene(ui, MP_UI_DATETIME_TIME, false); }
static void scene_datetime_time12(mp_ui *ui, void *user) { (void)user; datetime_scene(ui, MP_UI_DATETIME_TIME, true); }


/* Toasts over a page: three shown (glyph, icon, long wrapped text) below a 46 px status area, a fourth queued. */
/* Each engine a scene runs in (the CPU render, then the composed one) counts as a run: one-time setup is per run. */
static int golden_run = 1;

static void scene_toasts(mp_ui *ui, void *user) {
  (void)user;
  static int posted;
  if (posted != golden_run) {
    static uint8_t icon[MP_UI_TOAST_ICON_SIZE * MP_UI_TOAST_ICON_SIZE];
    for (int i = 0; i < MP_UI_TOAST_ICON_SIZE * MP_UI_TOAST_ICON_SIZE; ++i)
      icon[i] = (uint8_t)((i / MP_UI_TOAST_ICON_SIZE + i % MP_UI_TOAST_ICON_SIZE) % 8 < 4 ? 255 : 96);
    mp_ui_toast_post(ui, "toasts", &(mp_ui_toast){.type = MP_UI_TOAST_INFO, .message = "Screenshot saved."});
    mp_ui_toast_post(ui, "toasts", &(mp_ui_toast){.type = MP_UI_TOAST_ERROR, .message = "Could not copy.", .icon = icon});
    mp_ui_toast_post(ui, "toasts",
                     &(mp_ui_toast){.type = MP_UI_TOAST_WARNING,
                                    .message = "Battery low: 10% left. Connect the charger soon to keep playing."});
    mp_ui_toast_post(ui, "toasts", &(mp_ui_toast){.type = MP_UI_TOAST_NEUTRAL, .message = "Queued"});
    posted = golden_run;
  }
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM, .p = MP_UI_SP_4) {
    mp_ui_text(ui, "behind", "Page under the toasts", NULL);
    mp_ui_toast_stack(ui, "toasts", &(mp_ui_toast_stack_props){.size = sizeof(mp_ui_toast_stack_props), .top = 46});
  }
}


/* The volume Hud fully shown at 40 % over a page (it appears at once on the first frame). */
static void scene_level_hud(mp_ui *ui, void *user) {
  (void)user;
  static bool visible = true;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM, .p = MP_UI_SP_4) {
    mp_ui_text(ui, "behind", "Page under the HUD", NULL);
    mp_ui_hud(ui, "volume", &visible,
              &(mp_ui_hud_props){.kind = MP_UI_HUD_VOLUME, .value = 40, .minimum = 0, .maximum = 100});
  }
}

/* The status bar (2.0.0-pre.26) over a page: an extra item, then battery (alert tone), Wi-Fi and clock, settled
 * (reduced motion, so the first frame shows them). Icons are synthetic: a frame and a filled square. */
static uint32_t tray_frame[30 * 30], tray_fill[30 * 30];
static void scene_status_bar(mp_ui *ui, void *user) {
  (void)user;
  for (int y = 0; y < 30; y++)
    for (int x = 0; x < 30; x++) {
      bool edge = x < 3 || y < 3 || x >= 27 || y >= 27;
      tray_frame[y * 30 + x] = edge ? 0xffe8e8e8u : 0;
      tray_fill[y * 30 + x] = (x >= 6 && x < 24 && y >= 6 && y < 24) ? 0xff4cc9f0u : 0;
    }
  static const mp_ui_image frame = {.pixels = tray_frame, .width = 30, .height = 30};
  static const mp_ui_image fill = {.pixels = tray_fill, .width = 30, .height = 30};
  const mp_ui_status_item items[] = {
      {.key = "battery", .text = "7%", .reserve = "100%", .icon = &frame, .tone = MP_UI_STATUS_TONE_ALERT,
       .reserved = 1, .visible = 1},
      {.key = "wifi", .icon = &fill, .reserved = 1, .visible = 1},
      {.key = "clock", .text = "12:34", .reserved = 1, .visible = 1},
      {.key = "task", .text = "Copying 3/9", .visible = 1},
  };
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG) {
    mp_ui_status_bar(ui, "tray", items, 4, &(mp_ui_status_bar_props){.reduced_motion = 1});
  }
}

/* Tray glyph items (2.0.0-pre.27): task progress, a download, a warning, headphones and muted audio, in tone colours. */
static void scene_status_glyphs(mp_ui *ui, void *user) {
  (void)user;
  const mp_ui_status_item items[] = {
      {.key = "clock", .text = "12:34", .reserved = 1, .visible = 1},
      {.key = "task", .text = "42%", .glyph = MP_UI_ICON_TASK, .visible = 1},
      {.key = "download", .text = "7%", .glyph = MP_UI_ICON_DOWNLOAD, .visible = 1},
      {.key = "warning", .glyph = MP_UI_ICON_WARNING, .tone = MP_UI_STATUS_TONE_ALERT, .visible = 1},
      {.key = "headphone", .glyph = MP_UI_ICON_HEADPHONE, .visible = 1},
      {.key = "mute", .glyph = MP_UI_ICON_VOLUME_X, .tone = MP_UI_STATUS_TONE_SELECTED, .visible = 1},
  };
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG) {
    mp_ui_status_bar(ui, "tray", items, 6, &(mp_ui_status_bar_props){.reduced_motion = 1});
  }
}

/* Status meters (2.0.0-pre.30) at the MinPocket tray's 42 px: batteries 0-3 bars, a critical and a blank one; Wi-Fi
 * 0-3 arcs, joining (arc 2 at fade step 2) and offline. Static: meters are painted from the items at render. */
static void scene_status_meters(mp_ui *ui, void *user) {
  (void)user;
  static const mp_ui_status_item items[] = {
      {.key = "b0", .reserved = 1, .visible = 1, .meter = MP_UI_STATUS_METER_BATTERY, .meter_level = 0},
      {.key = "b1", .reserved = 1, .visible = 1, .meter = MP_UI_STATUS_METER_BATTERY, .meter_level = 1},
      {.key = "b2", .reserved = 1, .visible = 1, .meter = MP_UI_STATUS_METER_BATTERY, .meter_level = 2},
      {.key = "b3", .text = "100%", .reserved = 1, .visible = 1, .meter = MP_UI_STATUS_METER_BATTERY,
       .meter_level = 3},
      {.key = "alert", .reserved = 1, .visible = 1, .meter = MP_UI_STATUS_METER_BATTERY, .meter_level = 0,
       .meter_state = MP_UI_STATUS_METER_ALERT},
      {.key = "blank", .reserved = 1, .visible = 1, .meter = MP_UI_STATUS_METER_BATTERY,
       .meter_state = MP_UI_STATUS_METER_BLANK},
      {.key = "w0", .reserved = 1, .visible = 1, .meter = MP_UI_STATUS_METER_WIFI, .meter_level = 0},
      {.key = "w1", .reserved = 1, .visible = 1, .meter = MP_UI_STATUS_METER_WIFI, .meter_level = 1},
      {.key = "w3", .reserved = 1, .visible = 1, .meter = MP_UI_STATUS_METER_WIFI, .meter_level = 3},
      {.key = "join", .reserved = 1, .visible = 1, .meter = MP_UI_STATUS_METER_WIFI, .meter_level = 2,
       .meter_state = MP_UI_STATUS_METER_JOINING, .meter_stage = 2},
      {.key = "off", .reserved = 1, .visible = 1, .meter = MP_UI_STATUS_METER_WIFI,
       .meter_state = MP_UI_STATUS_METER_OFFLINE},
  };
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG) {
    mp_ui_status_bar(ui, "tray", items, 11,
                     &(mp_ui_status_bar_props){.reduced_motion = 1, .glyph_size = 42, .gap = 12, .max_width = 940});
  }
}

/* Setting rows (2.0.0-pre.28): each kind as a markup host draws it, the second one focused. */
static void scene_setting_rows(mp_ui *ui, void *user) {
  (void)user;
  static const mp_ui_setting_row_props props[6] = {
      {.kind = MP_UI_SETTING_ROW_SLIDER, .value = 50, .minimum = 0, .maximum = 100},
      {.kind = MP_UI_SETTING_ROW_SELECT, .value_text = "60 Hz", .focused = true},
      {.kind = MP_UI_SETTING_ROW_SWITCH, .on = true},
      {.kind = MP_UI_SETTING_ROW_NAV, .value_text = "Never"},
      {.kind = MP_UI_SETTING_ROW_VALUE, .value_text = "5.10.226", .disabled = true},
      {.kind = MP_UI_SETTING_ROW_SWITCH, .on = false, .note = "Running", .note_rgb = 0x9ece6a},
  };
  static const char *labels[6] = {"Brightness", "Refresh rate", "Dim before off", "Screen off", "Kernel", "SSH"};
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG, .gap = MP_UI_SP_1) {
    for (int i = 0; i < 6; ++i)
      MP_UI_BOX(ui, labels[i], .w = MP_UI_GROW(1), .h = MP_UI_PX(54))
        mp_ui_setting_row(ui, "row", labels[i], &props[i]);
  }
}

/* A synthetic screen for the overlay backdrops: a gradient with a grid, so the blur shows. */
static uint32_t screen[800 * 400];
static const mp_ui_image *backdrop_source(void) {
  static mp_ui_image image;
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      uint32_t r = 30u + (uint32_t)(x * 60 / W), g = 40u + (uint32_t)(y * 50 / H), b = 70;
      if (x % 80 < 4 || y % 80 < 4)
        r = g = b = 150;
      if (y < 16) /* a black band (like a status bar): keeps NUL bytes at the start of the golden, so the audit
                   * sees a binary image, not text */
        r = g = b = 0;
      screen[y * W + x] = r << 16 | g << 8 | b;
    }
  image = (mp_ui_image){.size = sizeof(image), .pixels = screen, .width = W, .height = H, .generation = 1};
  return &image;
}

/* The power dialog over a Backdrop (the MinPocket power dialog). */
static void scene_power(mp_ui *ui, void *user) {
  (void)user;
  static bool open = true;
  mp_ui_backdrop_props backdrop = {.size = sizeof(backdrop), .source = backdrop_source()};
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG) {
    mp_ui_action_dialog(ui, "power", &open,
                        &(mp_ui_action_dialog_props){.title = "Power", .message = "Choose a power action.",
                                                     .accept = "Power off", .alternate = "Restart", .back = "Cancel",
                                                     .backdrop = &backdrop});
  }
}

/* The task switcher with task-manager actions over a Backdrop, the last task selected. */
static void scene_switcher(mp_ui *ui, void *user) {
  (void)user;
  static bool open = true;
  static unsigned selected = 3;
  static const mp_ui_task tasks[] = {
      {.title = "MinPocket"},
      {.title = "File Manager", .flags = MP_UI_TASK_CLOSABLE},
      {.title = "Settings", .flags = MP_UI_TASK_CLOSABLE},
      {.title = "Scraper", .status = "45%", .flags = MP_UI_TASK_CLOSABLE | MP_UI_TASK_STOPPABLE},
  };
  mp_ui_backdrop_props backdrop = {.size = sizeof(backdrop), .source = backdrop_source()};
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG) {
    mp_ui_task_switcher(ui, "switcher", &open, &selected, tasks, 4,
                        &(mp_ui_task_switcher_props){.title = "Open applications", .accept = "Switch",
                                                     .close = "Close", .stop = "Stop job", .force = "Force close",
                                                     .back = "Back", .backdrop = &backdrop});
  }
}

/* Collections: a long list with icons, details, a marked row and its scrollbar, an empty list, a progress bar, a
 * busy bar and a spinner. */
static const char *const names[] = {"Apps", "Bios", "Palettes", "Roms", "Saves", "Screenshots", "States", "System"};

static void list_row(mp_ui *ui, unsigned index, void *user) {
  (void)user;
  char detail[16];
  snprintf(detail, sizeof(detail), "%u KiB", index * 37 % 900 + 4);
  mp_ui_list_item(ui, &(mp_ui_list_item_props){.size = sizeof(mp_ui_list_item_props),
                                                .icon = index < 8 ? MP_UI_ICON_FOLDER : MP_UI_ICON_BOOK_OPEN,
                                                .title = index < 8 ? names[index] : "A rather long file name.txt",
                                                .detail = index < 8 ? NULL : detail, .selected = index == 2});
}

static void scene_collections(mp_ui *ui, void *user) {
  (void)user;
  static unsigned focused = 9, other = 0;
  MP_UI_ROW(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .p = MP_UI_SP_2, .gap = MP_UI_SP_4, .bg = MP_UI_C_BG,
            .fg = MP_UI_C_FG, .type = MP_UI_T_SM) {
    MP_UI_COL(ui, "left", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
      mp_ui_list(ui, "files", 40, &focused, list_row, NULL,
                 &(mp_ui_list_props){.size = sizeof(mp_ui_list_props), .accept = "Open"});
    }
    MP_UI_COL(ui, "right", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .gap = MP_UI_SP_4) {
      MP_UI_COL(ui, "empty", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_SURFACE) {
        mp_ui_list(ui, "none", 0, &other, list_row, NULL,
                   &(mp_ui_list_props){.size = sizeof(mp_ui_list_props),
                                       .empty = &(mp_ui_empty_state_props){
                                           .size = sizeof(mp_ui_empty_state_props), .icon = MP_UI_ICON_FOLDER,
                                           .title = "Empty folder", .hint = "Copy files here from the other side."}});
      }
      mp_ui_progress(ui, "copy", 40, NULL);
      mp_ui_progress(ui, "busy", -1, NULL);
      mp_ui_spinner(ui, "spinner", NULL);
    }
  }
}

/* A two-pane browser as the MinPocket file manager lays it out: Screen, two Panes with striped Lists (sizes in a
 * fixed column, a marked row), the status line and the legends. */
static const char *const folders[] = {".ssh", "Apps", "Bios", "Palettes", "Roms", "Saves", "Screenshots", "States"};

static void pane_row(mp_ui *ui, unsigned index, void *user) {
  (void)user;
  bool folder = index < 8;
  char name[48], size[16];
  snprintf(name, sizeof(name), "%s", folder ? folders[index] : "save-file-with-a-long-name.srm");
  snprintf(size, sizeof(size), "%u KiB", index * 13 + 32);
  mp_ui_list_item(ui, &(mp_ui_list_item_props){.size = sizeof(mp_ui_list_item_props),
                                                .icon = folder ? MP_UI_ICON_FOLDER : MP_UI_ICON_FILE, .title = name,
                                                .detail = folder ? NULL : size, .detail_width = 126,
                                                .selected = index == 3});
}

static void browser_actions(mp_ui *ui, unsigned focused, void *user) {
  (void)focused;
  (void)user;
  mp_ui_handles(ui, MP_UI_ACT_SECONDARY, "Mark");
  mp_ui_handles(ui, MP_UI_ACT_INFO, "Actions");
}

static void scene_two_pane(mp_ui *ui, void *user) {
  (void)user;
  static unsigned left = 1, right = 0;
  mp_ui_screen_begin(ui, "screen", &(mp_ui_screen_props){.size = sizeof(mp_ui_screen_props), .title = "File Manager"});
  mp_ui_handles(ui, MP_UI_ACT_MENU, "Exit");
  mp_ui_handles(ui, MP_UI_ACT_BACK, "Back");
  mp_ui_pane_begin(ui, "left", &(mp_ui_pane_props){.size = sizeof(mp_ui_pane_props), .title = "Primary storage",
                                                  .glyph = MP_UI_GLYPH_L, .active = true});
  mp_ui_list(ui, "list", 30, &left, pane_row, NULL,
             &(mp_ui_list_props){.size = sizeof(mp_ui_list_props), .accept = "Open", .stripes = true,
                                 .actions = browser_actions});
  mp_ui_pane_end(ui, "30 items   2 GiB free");
  mp_ui_pane_begin(ui, "right", &(mp_ui_pane_props){.size = sizeof(mp_ui_pane_props), .title = "Second SD card",
                                                   .glyph = MP_UI_GLYPH_R});
  mp_ui_list(ui, "list", 0, &right, pane_row, NULL,
             &(mp_ui_list_props){.size = sizeof(mp_ui_list_props), .stripes = true,
                                 .empty = &(mp_ui_empty_state_props){.size = sizeof(mp_ui_empty_state_props),
                                                                     .title = "This folder is empty."}});
  mp_ui_pane_end(ui, "0 items");
  mp_ui_screen_end(ui, "Primary storage / Saves");
}

/* The Screenshots app's grid: Screen with a detail, a 4 x 3 Grid of tiles (pictures, one loading, one that cannot
 * open), the focused one framed and the scrollbar; and its viewer over it, with the strips and the Browse legend. */

static void shot_cell(mp_ui *ui, unsigned index, void *user) {
  (void)user;
  static const char *const when[] = {"6 Dec 18:58", "6 Dec 18:57", "5 Dec 09:12", "4 Dec 21:40"};
  mp_ui_grid_tile(ui, &(mp_ui_grid_tile_props){.size = sizeof(mp_ui_grid_tile_props),
                                                .image = index == 3 ? NULL : &shot_image, .caption = when[index % 4],
                                                .failed = index == 6});
}

static void shot_actions(mp_ui *ui, unsigned focused, void *user) {
  (void)focused;
  (void)user;
  mp_ui_handles(ui, MP_UI_ACT_SECONDARY, "Delete");
}

static void viewer_over(mp_ui *ui);

static void scene_gallery(mp_ui *ui, void *user) {
  static unsigned focused = 5;
  mp_ui_screen_begin(ui, "screen", &(mp_ui_screen_props){.size = sizeof(mp_ui_screen_props), .title = "Home",
                                                          .detail = "6 of 15"});
  mp_ui_handles(ui, MP_UI_ACT_BACK, "Back");
  mp_ui_grid(ui, "grid", 15, &focused, shot_cell, NULL,
             &(mp_ui_grid_props){.size = sizeof(mp_ui_grid_props), .accept = "View", .actions = shot_actions});
  if (user)
    viewer_over(ui);
  mp_ui_screen_end(ui, "6 Dec 2026 18:57");
}

static void shot_shown(mp_ui *ui, unsigned index, mp_ui_viewer_image *out, void *user) {
  (void)ui;
  (void)index;
  (void)user;
  out->image = &shot_image;
  out->caption = "Home";
  out->detail = "6 Dec 2026 18:57";
}

static void viewer_over(mp_ui *ui) {
  static bool open = true;
  static unsigned index = 5;
  mp_ui_image_viewer(ui, "viewer", &open, 15, &index, shot_shown, NULL,
                     &(mp_ui_image_viewer_props){.size = sizeof(mp_ui_image_viewer_props), .actions = shot_actions});
}

static void scene_viewer(mp_ui *ui, void *user) {
  (void)user;
  static int with_viewer;
  scene_gallery(ui, &with_viewer);
}

/* 2.0.0-pre.8: the redesigned Screenshots app: a compact Screen ("Gallery" in the tray's row) over a flow Grid of
 * three columns, the third row in part; and its viewer with the strips shown and the information drawer open. */
static void flow_cell(mp_ui *ui, unsigned index, void *user) {
  (void)user;
  mp_ui_grid_tile(ui, &(mp_ui_grid_tile_props){.size = sizeof(mp_ui_grid_tile_props),
                                                .image = index == 4 ? NULL : &shot_image, .failed = index == 5});
}

static void flow_info(mp_ui *ui, unsigned index, void *user) {
  (void)index;
  (void)user;
  mp_ui_handles(ui, MP_UI_ACT_ACCEPT, "Play");
  mp_ui_info_section(ui, "section", 0, "GAME");
  mp_ui_info_field(ui, "field", 0, "Title", "Metroid Fusion");
  mp_ui_info_field(ui, "field", 1, "System", "Game Boy Advance");
  mp_ui_info_section(ui, "section", 1, "PICTURE");
  mp_ui_info_field(ui, "field", 2, "Taken", "6 Dec 2026, 21:14:05");
  mp_ui_info_field(ui, "field", 3, "Size", "148 KB");
}

/* 2.0.0-pre.9: the owner's compact drawer (round 5): a two-line title cut with "...", then one-line facts. */
static void flow_info_compact(mp_ui *ui, unsigned index, void *user) {
  (void)index;
  (void)user;
  mp_ui_handles(ui, MP_UI_ACT_ACCEPT, "Play");
  mp_ui_info_section(ui, "section", 0, "GAME");
  mp_ui_info_title(ui, "title", 0, "The Legend of Zelda : A Link to the Past & Four Swords");
  mp_ui_info_fact(ui, "fact", 0, "System:", "GBA");
  mp_ui_info_fact(ui, "fact", 1, "Core:", "mGBA");
  mp_ui_info_fact(ui, "fact", 2, "Released:", "2002");
  mp_ui_info_fact(ui, "fact", 3, "Genre:", "Action Adventure");
  mp_ui_info_section(ui, "section", 1, "PICTURE");
  mp_ui_info_fact(ui, "fact", 4, "Taken:", "6 Dec 2026, 21:14:05");
  mp_ui_info_fact(ui, "fact", 5, "Resolution:", "960 x 720");
  mp_ui_info_fact(ui, "fact", 6, "Size:", "148 KB");
}

static mp_ui_viewer_info_fn flow_info_fn = flow_info;

static void flow_scene(mp_ui *ui, bool viewer) {
  static unsigned focused = 1, index = 1;
  static bool open = true, hidden, info = true;
  mp_ui_screen_begin(ui, "screen", &(mp_ui_screen_props){.size = sizeof(mp_ui_screen_props), .title = "Gallery",
                                                          .compact = true});
  mp_ui_handles(ui, MP_UI_ACT_BACK, "Back");
  mp_ui_grid(ui, "grid", 12, &focused, flow_cell, NULL,
             &(mp_ui_grid_props){.size = sizeof(mp_ui_grid_props), .columns = 3, .layout = MP_UI_GRID_FLOW,
                                 .accept = "View", .actions = shot_actions});
  if (viewer)
    mp_ui_image_viewer(ui, "viewer", &open, 12, &index, shot_shown, NULL,
                       &(mp_ui_image_viewer_props){.size = sizeof(mp_ui_image_viewer_props), .hidden = &hidden,
                                                   .actions = shot_actions, .info = flow_info_fn, .info_open = &info});
  mp_ui_screen_end(ui, NULL);
}

static void scene_gallery_flow(mp_ui *ui, void *user) {
  (void)user;
  flow_scene(ui, false);
}

/* 2.0.0-pre.8: the flow grid's empty state wraps its hint inside the screen (the cells clip only with tiles). */
static void scene_gallery_flow_empty(mp_ui *ui, void *user) {
  (void)user;
  static unsigned focused;
  mp_ui_screen_begin(ui, "screen", &(mp_ui_screen_props){.size = sizeof(mp_ui_screen_props), .title = "Gallery",
                                                          .compact = true});
  mp_ui_handles(ui, MP_UI_ACT_BACK, "Back");
  mp_ui_grid(ui, "grid", 0, &focused, flow_cell, NULL,
             &(mp_ui_grid_props){.size = sizeof(mp_ui_grid_props), .columns = 3, .layout = MP_UI_GRID_FLOW,
                                 .empty = &(mp_ui_empty_state_props){
                                     .size = sizeof(mp_ui_empty_state_props), .title = "No screenshots yet",
                                     .hint = "Press M + R1 to save the screen. Your screenshots appear here."}});
  mp_ui_screen_end(ui, NULL);
}

static void scene_drawer(mp_ui *ui, void *user) {
  (void)user;
  flow_info_fn = flow_info;
  flow_scene(ui, true);
}

static void scene_drawer_compact(mp_ui *ui, void *user) {
  (void)user;
  flow_info_fn = flow_info_compact;
  flow_scene(ui, true);
}

/* 2.0.0-pre.10: Canvas, a stick plot painted by hand inside a flex panel (frame, axes, circle, trail, point, text). */
static void paint_plot(mp_ui_painter *p, int width, int height, void *user) {
  (void)user;
  uint32_t line = mp_ui_paint_color(p, MP_UI_C_BORDER_STRONG), point = mp_ui_paint_color(p, MP_UI_C_ACCENT);
  int r = (width < height ? width : height) / 2 - 8, cx = width / 2, cy = height / 2;
  mp_ui_paint_frame(p, cx - r, cy - r, 2 * r + 1, 2 * r + 1, 1, line);
  mp_ui_paint_fill(p, cx - r, cy, 2 * r + 1, 1, line);
  mp_ui_paint_fill(p, cx, cy - r, 1, 2 * r + 1, line);
  mp_ui_paint_circle(p, cx, cy, r, line);
  for (int i = 0; i < 12; ++i) /* a trail along the edge */
    mp_ui_paint_fill(p, cx + (r - 2) * (i - 6) / 6 - 1, cy - r / 2 + i * 3, 3, 3, mp_ui_paint_color(p, MP_UI_C_INFO));
  mp_ui_paint_disc(p, cx + r / 3, cy - r / 4, 4, point);
  const char *label = "Stick";
  mp_ui_paint_text(p, cx - mp_ui_paint_text_width(label, 1) / 2, cy + r / 2, label, 1, mp_ui_paint_color(p, MP_UI_C_FG));
}

static void scene_canvas(mp_ui *ui, void *user) {
  (void)user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .p = MP_UI_SP_2, .gap = MP_UI_SP_1, .bg = MP_UI_C_BG) {
    mp_ui_text(ui, "title", "Canvas", &(mp_ui_style){.size = sizeof(mp_ui_style), .fg = MP_UI_C_ACCENT, .type = MP_UI_T_SM});
    MP_UI_ROW(ui, "panel", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_SURFACE, .p = MP_UI_SP_1) {
      mp_ui_canvas(ui, "plot", &(mp_ui_canvas_props){.paint = paint_plot, .revision = 1},
                   &(mp_ui_style){.size = sizeof(mp_ui_style), .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)});
    }
  }
}

/* 2.0.0-pre.11: Picker over a screen, in a folder with folders, files (one dimmed) and the location. */
static const char *const picker_names[] = {"GBA", "NES", "Advance Wars.gba", "Metroid Fusion.gba", "notes.txt"};

static void picker_entry(unsigned index, mp_ui_picker_entry *out, void *user) {
  (void)user;
  out->name = picker_names[index];
  out->kind = index < 2 ? MP_UI_PICKER_ENTRY_FOLDER : MP_UI_PICKER_ENTRY_FILE;
  out->detail = index < 2 ? NULL : index == 4 ? "1 KiB" : "16 MiB";
  out->disabled = index == 4;
}

static void scene_picker(mp_ui *ui, void *user) {
  (void)user;
  static bool open = true;
  static unsigned focused = 3, place = 0;
  static const char *const places[] = {"Primary storage", "Games card"};
  open = true;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG) {
    mp_ui_text(ui, "behind", "Behind the picker", &(mp_ui_style){.size = sizeof(mp_ui_style)});
    mp_ui_file_picker(ui, "picker", &open, &focused,
                      &(mp_ui_picker_props){.size = sizeof(mp_ui_picker_props), .title = "Choose a game",
                                            .location = "Games / Roms", .count = 5, .entry = picker_entry,
                                            .can_go_up = true, .places = places, .place_count = 2, .place = &place});
  }
}

/* 2.0.0-pre.13: a settings screen with a long username in a TextField (value up to MP_UI_SZ_FIELD) and an error
 * in the danger tone on the status line. */
static void scene_screen_tone(mp_ui *ui, void *user) {
  (void)user;
  static char name[64] = "pocket.player.2026";
  static char word[32] = "secret";
  mp_ui_screen_begin(ui, "screen", &(mp_ui_screen_props){.size = sizeof(mp_ui_screen_props), .title = "Account"});
  mp_ui_handles(ui, MP_UI_ACT_BACK, "Back");
  MP_UI_COL(ui, "rows", .w = MP_UI_GROW(1)) {
    mp_ui_text_field(ui, "user", "Username", name, sizeof(name), NULL);
    mp_ui_text_field(ui, "pass", "Password", word, sizeof(word),
                     &(mp_ui_text_field_props){.size = sizeof(mp_ui_text_field_props), .kind = MP_UI_TEXT_PASSWORD});
  }
  mp_ui_screen_end_tone(ui, "Wrong username or password.", MP_UI_TONE_DANGER);
}

/* 2.0.0-pre.15: Home. Synthetic art behind the curved mask, the shelf (focused first card grown and framed, the
 * captions of the others), the closed rail; home-drawer: the rail open with the second item selected; home-shortcuts:
 * the shortcut legend on the closed rail. */
static uint32_t art_pixels[48 * 36];
static const mp_ui_image art_image = {sizeof(mp_ui_image), art_pixels, 48, 36, 48, 1, 1};

static void home_card(mp_ui *ui, const mp_ui_shelf_card *card, void *user) {
  (void)user;
  static const char *const titles[] = {"Star Quest", "Pixel Rally", "Moon Garden", "Deep Caves", "Sky Post"};
  mp_ui_shelf_card_view(ui, card,
                        &(mp_ui_shelf_card_props){.size = sizeof(mp_ui_shelf_card_props),
                                                  .image = card->index % 2 ? &shot_image : &test_image,
                                                  .caption = titles[card->index % 5]});
}

static void home_scene(mp_ui *ui, int mode) {
  static const mp_ui_nav_item items[] = {{"Search", MP_UI_ICON_INFO, MP_UI_GLYPH_X},
                                         {"Library", MP_UI_ICON_GRID, MP_UI_GLYPH_A},
                                         {"Files", MP_UI_ICON_FOLDER, MP_UI_GLYPH_Y},
                                         {"Settings", MP_UI_ICON_SLIDERS, MP_UI_GLYPH_START}};
  static unsigned focused, selected = 1;
  static int focused_rail;
  for (int i = 0; i < 48 * 36; ++i) /* a diagonal blend from blue to amber with darker bands */
    art_pixels[i] = (i % 48 + i / 48) % 12 < 6 ? 0x00406ad0u : 0x00c08a30u;
  MP_UI_STACK(ui, "home", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG) {
    mp_ui_backdrop_art(ui, "art",
                       &(mp_ui_backdrop_art_props){.size = sizeof(mp_ui_backdrop_art_props), .image = &art_image,
                                                   .mask = MP_UI_MASK_CURVE, .mask_left = 25, .mask_inset = 4});
    mp_ui_id shelf = 0;
    MP_UI_COL(ui, "content", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .pl = MP_UI_SP_12, .pb = MP_UI_SP_8,
              .justify = MP_UI_ALIGN_END, .gap = MP_UI_SP_3) {
      mp_ui_text(ui, "title", "Star Quest", &(mp_ui_style){.size = sizeof(mp_ui_style), .type = MP_UI_T_XL});
      shelf = mp_ui_id_of(ui, "games", 0);
      mp_ui_shelf(ui, "games", 5, &focused, home_card, NULL,
                  &(mp_ui_shelf_props){.size = sizeof(mp_ui_shelf_props), .card_width = 160, .card_height = 112});
    }
    mp_ui_id rail = mp_ui_id_of(ui, "rail", 0);
    mp_ui_nav_rail(ui, "rail", &selected, items, 4,
                   &(mp_ui_nav_rail_props){.size = sizeof(mp_ui_nav_rail_props), .content = shelf,
                                           .show_shortcuts = mode == 2});
    if (focused_rail != golden_run) {
      mp_ui_focus(ui, mode == 1 ? rail : shelf);
      focused_rail = golden_run;
    }
  }
}

static void scene_home(mp_ui *ui, void *user) {
  (void)user;
  home_scene(ui, 0);
}

static void scene_home_drawer(mp_ui *ui, void *user) {
  (void)user;
  home_scene(ui, 1);
}

static void scene_home_shortcuts(mp_ui *ui, void *user) {
  (void)user;
  home_scene(ui, 2);
}

/* Markup (2.0.0-pre.16): tests/markup/fixture.json, compiled at build time, with the synthetic host model. */
static mp_ui_markup *golden_markup;
static markup_host golden_host = {.games = 11, .consoles = 5, .menu_items = 30};
static void scene_markup(mp_ui *ui, void *user) {
  (void)user;
  mp_ui_markup_bindings b = host_bindings(&golden_host);
  mp_ui_markup_declare(ui, golden_markup, &b);
}

static const struct {
  const char *name;
  mp_ui_declare_fn declare;
  int width, height;
} scenes[] = {{"box", scene_box, 192, 128},        {"row", scene_row, 192, 136},
              {"col", scene_col, 192, 128},        {"stack", scene_stack, 192, 128},
              {"text", scene_text, 192, 176},      {"image", scene_image, 192, 128},
              {"settings", scene_settings, 720, 448}, {"dialog", scene_dialog, 640, 400},
              {"toasts", scene_toasts, 800, 300}, {"level-hud", scene_level_hud, 560, 120},
              {"status-bar", scene_status_bar, 960, 60}, {"status-glyphs", scene_status_glyphs, 960, 60},
              {"status-meters", scene_status_meters, 960, 70},
              {"setting-rows", scene_setting_rows, 640, 360},
              {"power", scene_power, 640, 400},     {"switcher", scene_switcher, 800, 300},
              {"collections", scene_collections, 720, 448}, {"two-pane", scene_two_pane, 720, 480},
              {"gallery", scene_gallery, 720, 480}, {"viewer", scene_viewer, 720, 480},
              {"gallery-flow", scene_gallery_flow, 640, 480}, {"drawer", scene_drawer, 640, 480},
              {"gallery-flow-empty", scene_gallery_flow_empty, 640, 480},
              {"drawer-compact", scene_drawer_compact, 640, 480}, {"canvas", scene_canvas, 240, 200},
              {"picker", scene_picker, 640, 480}, {"screen-tone", scene_screen_tone, 640, 480},
              {"home", scene_home, 640, 480}, {"home-drawer", scene_home_drawer, 640, 480},
              {"home-shortcuts", scene_home_shortcuts, 640, 480}, {"markup-home", scene_markup, 640, 480},
              {"markup-menu", scene_markup, 640, 480},
              {"datetime-date", scene_datetime_date, 720, 360}, {"datetime-time", scene_datetime_time, 720, 360},
              {"datetime-time12", scene_datetime_time12, 720, 360},
              {"progress-running", scene_progress_running, 640, 420},
              {"progress-done", scene_progress_done, 640, 420},
              {"progress-failed", scene_progress_failed, 640, 420},
              {"search-typing", scene_search_typing, 720, 480},
              {"search-results", scene_search_results, 720, 480},
              {"search-empty", scene_search_empty, 720, 480},
              {"step-dots", scene_step_dots, 480, 240},
              {"step-page-rows", scene_step_page_rows, 720, 480},
              {"step-page-worst", scene_step_page_worst, 720, 480}, {"step-page-cards", scene_step_page_cards, 720, 480},
              {"step-page-centred", scene_step_page_centred, 720, 480}};

/* 2.8.0: the scene again with images composed as a host would (MP_UI_EXTERNAL_* with levels): the theme background,
 * then per level its pictures and fills (drawn here with the software primitives) and its UI. Returns the pixels that
 * differ from the CPU render by more than 3 in a channel, or -1. */
static long composed_differs(mp_ui_declare_fn declare, const mp_ui__canvas *cpu, int *levels_out) {
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = W, .height = H});
  if (!ui)
    return -1;
  mp_ui_set_external(ui, MP_UI_EXTERNAL_PICTURES | MP_UI_EXTERNAL_IMAGES | MP_UI_EXTERNAL_LEVELS);
  uint64_t now = 0;
  int64_t due = mp_ui_step(ui, declare, NULL, now);
  for (int i = 0; i < 200 && due != MP_UI_IDLE && due < 500000; ++i)
    due = mp_ui_step(ui, declare, NULL, now += (uint64_t)(due > 0 ? due : 1));
  mp_ui__canvas out, layer;
  if (mp_ui__canvas_init(&out, W, H) != 0 || mp_ui__canvas_init(&layer, W, H) != 0)
    return -1;
  mp_ui__fill_rect(&out, 0, 0, W, H, mp_ui_theme_color(mp_ui_theme_default(), MP_UI_C_BG) | 0xff000000u);
  int levels = mp_ui_levels(ui);
  *levels_out = levels;
  static mp_ui_placed_picture pics[256];
  for (int l = 0; l < levels; ++l) {
    int n = mp_ui_level_pictures(ui, l, pics, 256);
    for (int k = 0; k < n && k < 256; ++k) {
      const mp_ui_placed_picture *p = &pics[k];
      if (!p->image.pixels)
        continue;
      mp_ui__canvas_clip(&out, p->clip.x, p->clip.y, p->clip.w, p->clip.h);
      int stride = p->image.stride ? p->image.stride : p->image.width;
      if (p->image.width == 1 && p->image.height == 1 && !p->handle) {
        mp_ui__fill_rect(&out, p->box.x, p->box.y, p->box.w, p->box.h,
                         (p->image.pixels[0] & 0xffffffu) | (uint32_t)p->alpha << 24);
      } else if (p->mask || p->fade[0] || p->fade[1] || p->fade[2] || p->fade[3]) {
        mp_ui__picture_shape shape = {p->mask, p->mask_left, p->mask_inset, {p->fade[0], p->fade[1], p->fade[2], p->fade[3]}};
        mp_ui__blit_picture(&out, p->box.x, p->box.y, p->box.w, p->box.h, p->image.pixels, p->image.width,
                            p->image.height, stride, p->fit, p->alpha, p->image.opaque != 0, &shape);
      } else {
        mp_ui__blit_image(&out, p->box.x, p->box.y, p->box.w, p->box.h, p->image.pixels, p->image.width,
                          p->image.height, stride, p->fit, p->alpha, p->image.opaque != 0);
      }
    }
    memset(layer.pixels, 0, (size_t)W * H * 4);
    mp_ui_target t = {.size = sizeof(mp_ui_target), .pixels = layer.pixels, .width = W, .height = H, .stride = W};
    if (mp_ui_render_level(ui, l, &t, NULL, 0) < 0)
      return -1;
    layer.alpha = 1;
    mp_ui__canvas_clip(&out, 0, 0, W, H);
    mp_ui__canvas_composite(&out, &layer, 0, 0, 0, 0, W, H, 255);
  }
  long bad = 0;
  for (int i = 0; i < W * H; ++i)
    for (int sh = 0; sh < 24; sh += 8) {
      int d = (int)(out.pixels[i] >> sh & 255) - (int)(cpu->pixels[i] >> sh & 255);
      if (d > 3 || d < -3) {
        bad++;
        break;
      }
    }
  mp_ui__canvas_free(&out);
  mp_ui__canvas_free(&layer);
  mp_ui_destroy(ui);
  return bad;
}

/* The markup and its host model, fresh for each run (the markup keeps focus state). */
static int markup_setup(int argc, char **argv) {
  static const markup_host fresh = {.games = 11, .consoles = 5, .menu_items = 30};
  size_t bytes = 0;
  void *data = argc == 5 ? host_read(argv[4], &bytes) : NULL;
  if (golden_markup)
    mp_ui_markup_free(golden_markup);
  golden_markup = data ? mp_ui_markup_load(data, bytes, NULL) : NULL;
  free(data);
  if (!golden_markup) {
    fprintf(stderr, "cannot load markup %s\n", argc == 5 ? argv[4] : "(none)");
    return 1;
  }
  golden_host = fresh;
  host_images();
  if (!strcmp(argv[1], "markup-menu")) {
    mp_ui_markup_show(golden_markup, "menu");
    golden_host.selected_menu = 3;
  }
  return 0;
}

int main(int argc, char **argv) {
  if (argc != 4 && !(argc == 5 && !strncmp(argv[1], "markup-", 7))) {
    fprintf(stderr, "usage: %s SCENE GOLDEN.ppm ACTUAL.ppm [MARKUP.mpl for markup-* scenes]\n", argv[0]);
    return 2;
  }
  if (!strncmp(argv[1], "markup-", 7) && markup_setup(argc, argv) != 0)
    return 1;
  mp_ui_declare_fn declare = NULL;
  for (size_t i = 0; i < sizeof(scenes) / sizeof(scenes[0]); ++i)
    if (!strcmp(argv[1], scenes[i].name)) {
      declare = scenes[i].declare;
      W = scenes[i].width;
      H = scenes[i].height;
    }
  if (!declare) {
    fprintf(stderr, "unknown scene %s\n", argv[1]);
    return 2;
  }
  make_image();
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = W, .height = H});
  mp_ui__canvas actual, golden;
  if (!ui || mp_ui__canvas_init(&actual, W, H) != 0)
    return 1;
  /* Settle: the first frame mounts without motion, but work deferred from it (the Backdrop's blur, which then
   * fades in) runs in later steps. */
  uint64_t now = 0;
  int64_t due = mp_ui_step(ui, declare, NULL, now);
  for (int i = 0; i < 200 && due != MP_UI_IDLE && due < 500000; ++i)
    due = mp_ui_step(ui, declare, NULL, now += (uint64_t)(due > 0 ? due : 1));
  if (mp_ui_last_error(ui) != 0) {
    fprintf(stderr, "scene %s: engine error %d\n", argv[1], mp_ui_last_error(ui));
    return 1;
  }
  /* 2.11.0: no scene may put anything outside its parent or the output (the layout check) */
  mp_ui_layout_issue issues[8];
  int issue_count = mp_ui_layout_issues(ui, issues, 8);
  for (int i = 0; i < issue_count && i < 8; ++i)
    fprintf(stderr, "scene %s: layout: %s %s box %d,%d %dx%d in %d,%d %dx%d\n", argv[1],
            issues[i].kind == MP_UI_LAYOUT_OUTSIDE_PARENT   ? "outside-parent"
            : issues[i].kind == MP_UI_LAYOUT_OUTSIDE_SCREEN ? "outside-screen"
            : issues[i].kind == MP_UI_LAYOUT_ICON_TEXT      ? "icon-text"
            : issues[i].kind == MP_UI_LAYOUT_TEXT_CUT       ? "text-cut"
                                                            : "overlap",
            issues[i].path,
            issues[i].box.x, issues[i].box.y, issues[i].box.w, issues[i].box.h, issues[i].room.x, issues[i].room.y,
            issues[i].room.w, issues[i].room.h);
  mp_ui_target target = {.size = sizeof(mp_ui_target), .pixels = actual.pixels, .width = W, .height = H,
                         .stride = W, .age = 0};
  if (mp_ui_render(ui, &target, NULL, 0) != 1)
    return 1;
  mp_ui_destroy(ui);
  const char *update = getenv("MP_UI_UPDATE_GOLDEN");
  if (update && *update == '1') {
    int status = mp_ui__ppm_write(&actual, argv[2]);
    fprintf(stderr, "updated %s\n", argv[2]);
    return status == 0 ? 0 : 1;
  }
  if (mp_ui__ppm_read(&golden, argv[2]) != 0) {
    fprintf(stderr, "cannot read golden %s\n", argv[2]);
    mp_ui__ppm_write(&actual, argv[3]);
    return 1;
  }
  long diff = 0;
  if (golden.width != W || golden.height != H)
    diff = -1;
  else
    for (int i = 0; i < W * H; ++i)
      diff += golden.pixels[i] != (actual.pixels[i] | 0xff000000u);
  if (diff != 0) {
    fprintf(stderr, "scene %s: %ld pixels differ (-1 = size); wrote %s\n", argv[1], diff, argv[3]);
    mp_ui__ppm_write(&actual, argv[3]);
  }
  int levels = 0;
  golden_run++;
  if (!strncmp(argv[1], "markup-", 7) && markup_setup(argc, argv) != 0)
    return 1;
  long composed = composed_differs(declare, &actual, &levels);
  if (composed != 0) {
    fprintf(stderr, "scene %s: composed with %d levels, %ld pixels differ from the CPU render\n", argv[1], levels,
            composed);
    diff = diff ? diff : 1;
  }
  mp_ui__canvas_free(&golden);
  mp_ui__canvas_free(&actual);
  return diff == 0 && issue_count == 0 ? 0 : 1;
}
