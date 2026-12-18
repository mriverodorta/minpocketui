/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* ImageViewer: one picture of a collection over the whole output, with a caption strip and a legend strip. */
#include "story.h"

#include <stdio.h>

/* A synthetic 64x48 picture (a sky over hills), made on first use, and a 16x12 thumbnail of it. */
static uint32_t big_pixels[64 * 48], thumb_pixels[16 * 12];
static mp_ui_image big_image, thumb_image;

static void make_pictures(void) {
  if (big_image.pixels)
    return;
  for (int y = 0; y < 48; ++y)
    for (int x = 0; x < 64; ++x) {
      int hill = 32 + (x * 7 % 13) - (x > 32 ? (x - 32) / 3 : (32 - x) / 3);
      uint32_t sky = 0x00406ad0u + (uint32_t)(y * 2) * 0x00010100u;
      big_pixels[y * 64 + x] = y > hill ? (0x00407a40u + (uint32_t)((y - hill) * 3) * 0x00000100u) : sky;
    }
  for (int y = 0; y < 12; ++y)
    for (int x = 0; x < 16; ++x)
      thumb_pixels[y * 16 + x] = big_pixels[(y * 4) * 64 + x * 4];
  big_image = (mp_ui_image){sizeof(mp_ui_image), big_pixels, 64, 48, 64, 1, 1};
  thumb_image = (mp_ui_image){sizeof(mp_ui_image), thumb_pixels, 16, 12, 16, 1, 1};
}

static void shown(mp_ui *ui, unsigned index, mp_ui_viewer_image *out, void *user) {
  (void)ui;
  (void)user;
  static char caption[64];
  make_pictures();
  snprintf(caption, sizeof(caption), "Harbor Lights %u", index + 1);
  out->image = &big_image;
  out->caption = caption;
  out->detail = "6 Dec 2026 18:57";
}

static void delete_action(mp_ui *ui, unsigned focused, void *user) {
  (void)focused;
  (void)user;
  mp_ui_handles(ui, MP_UI_ACT_SECONDARY, "Delete");
}

/* The screen behind the viewer, so the viewer is declared inside a screen as an app does. */
static void behind(mp_ui *ui) {
  mp_ui_text(ui, "behind", "Behind the viewer", &(mp_ui_style){.size = sizeof(mp_ui_style)});
}

MP_STORY(mp_ui_image_viewer, default, 960, 720, "The third of twelve pictures: caption and date on top, position and legends below, Delete from the screen") {
  static bool open = true;
  static unsigned index = 2;
  mp_ui_screen_begin(ui, "screen", &(mp_ui_screen_props){.size = sizeof(mp_ui_screen_props), .title = "Gallery"});
  behind(ui);
  mp_ui_image_viewer(ui, "viewer", &open, 12, &index, shown, NULL,
                     &(mp_ui_image_viewer_props){.size = sizeof(mp_ui_image_viewer_props), .actions = delete_action});
  mp_ui_screen_end(ui, NULL);
}

static void shown_long(mp_ui *ui, unsigned index, mp_ui_viewer_image *out, void *user) {
  shown(ui, index, out, user);
  out->caption = "Harbor Lights - Director's Cut and the Complete Collection of Lantern Stories and Extras";
  out->detail = "6 Dec 2026 18:57";
}

MP_STORY(mp_ui_image_viewer, longest_caption, 960, 720, "The last of 340 pictures with a caption and detail too long for the top strip") {
  static bool open = true;
  static unsigned index = 339;
  mp_ui_screen_begin(ui, "screen", &(mp_ui_screen_props){.size = sizeof(mp_ui_screen_props), .title = "Gallery"});
  behind(ui);
  mp_ui_image_viewer(ui, "viewer", &open, 340, &index, shown_long, NULL,
                     &(mp_ui_image_viewer_props){.size = sizeof(mp_ui_image_viewer_props)});
  mp_ui_screen_end(ui, NULL);
}

static void shown_long_detail(mp_ui *ui, unsigned index, mp_ui_viewer_image *out, void *user) {
  shown(ui, index, out, user);
  out->caption = "Harbor Lights";
  out->detail = "Captured on 6 December 2026 at 18:57 with the screenshot button, 960 x 720";
}

MP_STORY(mp_ui_image_viewer, long_detail, 960, 720, "A detail line longer than the strip: it ends in dots beside the caption") {
  static bool open = true;
  static unsigned index = 3;
  mp_ui_screen_begin(ui, "screen", &(mp_ui_screen_props){.size = sizeof(mp_ui_screen_props), .title = "Gallery"});
  behind(ui);
  mp_ui_image_viewer(ui, "viewer", &open, 340, &index, shown_long_detail, NULL,
                     &(mp_ui_image_viewer_props){.size = sizeof(mp_ui_image_viewer_props)});
  mp_ui_screen_end(ui, NULL);
}

static void shown_failed(mp_ui *ui, unsigned index, mp_ui_viewer_image *out, void *user) {
  shown(ui, index, out, user);
  out->image = NULL;
  out->failed = true;
}

MP_STORY(mp_ui_image_viewer, failed, 960, 720, "A picture that cannot be opened shows the failure notice in the middle") {
  static bool open = true;
  static unsigned index = 4;
  mp_ui_screen_begin(ui, "screen", &(mp_ui_screen_props){.size = sizeof(mp_ui_screen_props), .title = "Gallery"});
  behind(ui);
  mp_ui_image_viewer(ui, "viewer", &open, 12, &index, shown_failed, NULL,
                     &(mp_ui_image_viewer_props){.size = sizeof(mp_ui_image_viewer_props)});
  mp_ui_screen_end(ui, NULL);
}

static void shown_loading(mp_ui *ui, unsigned index, mp_ui_viewer_image *out, void *user) {
  shown(ui, index, out, user);
  out->image = NULL;
  out->preview = &thumb_image;
}

MP_STORY(mp_ui_image_viewer, loading, 960, 720, "The full picture still loading: the grid's thumbnail drawn enlarged in its place") {
  static bool open = true;
  static unsigned index = 1;
  mp_ui_screen_begin(ui, "screen", &(mp_ui_screen_props){.size = sizeof(mp_ui_screen_props), .title = "Gallery"});
  behind(ui);
  mp_ui_image_viewer(ui, "viewer", &open, 12, &index, shown_loading, NULL,
                     &(mp_ui_image_viewer_props){.size = sizeof(mp_ui_image_viewer_props)});
  mp_ui_screen_end(ui, NULL);
}

static void info_rows(mp_ui *ui, unsigned index, void *user) {
  (void)index;
  (void)user;
  mp_ui_info_section(ui, "section", 0, "GAME");
  mp_ui_info_title(ui, "title", 0, "Harbor Lights");
  mp_ui_info_fact(ui, "fact", 0, "System:", "Handheld");
  mp_ui_info_section(ui, "section", 1, "PICTURE");
  mp_ui_info_fact(ui, "fact", 1, "Taken:", "6 Dec 2026, 18:57:12");
  mp_ui_info_fact(ui, "fact", 2, "Resolution:", "960 x 720");
  mp_ui_info_fact(ui, "fact", 3, "Size:", "148 KB");
}

MP_STORY(mp_ui_image_viewer, info_drawer, 960, 720, "The information drawer open for the shown picture, the bottom strip's legends hidden while it is") {
  static bool open = true, info = true;
  static unsigned index = 2;
  mp_ui_screen_begin(ui, "screen", &(mp_ui_screen_props){.size = sizeof(mp_ui_screen_props), .title = "Gallery"});
  behind(ui);
  mp_ui_image_viewer(ui, "viewer", &open, 12, &index, shown, NULL,
                     &(mp_ui_image_viewer_props){.size = sizeof(mp_ui_image_viewer_props), .info = info_rows,
                                                 .info_open = &info});
  mp_ui_screen_end(ui, NULL);
}
