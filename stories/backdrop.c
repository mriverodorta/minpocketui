/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Backdrop and BackdropArt: the blurred screen below a modal, and a picture filling a screen under its content. */
#include "story.h"

enum { SW = 960, SH = 720, AW = 48, AH = 36 };
static uint32_t screen[SW * SH];
static uint32_t art_pixels[AW * AH];

/* A synthetic screen: a gradient with a grid and a dark band on top, so the blur shows. */
static const mp_ui_image *screen_image(void) {
  static mp_ui_image image;
  for (int y = 0; y < SH; y++)
    for (int x = 0; x < SW; x++) {
      uint32_t r = 30u + (uint32_t)(x * 60 / SW), g = 40u + (uint32_t)(y * 50 / SH), b = 70;
      if (x % 80 < 4 || y % 80 < 4)
        r = g = b = 150;
      if (y < 16)
        r = g = b = 0;
      screen[y * SW + x] = r << 16 | g << 8 | b;
    }
  image = (mp_ui_image){.size = sizeof(image), .pixels = screen, .width = SW, .height = SH, .generation = 1};
  return &image;
}

static const mp_ui_image *art_image(void) {
  static mp_ui_image image;
  for (int i = 0; i < AW * AH; ++i)
    art_pixels[i] = (i % AW + i / AW) % 12 < 6 ? 0x00406ad0u : 0x00c08a30u;
  image = (mp_ui_image){.size = sizeof(image), .pixels = art_pixels, .width = AW, .height = AH, .stride = AW, .opaque = 1,
                        .generation = 1};
  return &image;
}

MP_STORY(mp_ui_backdrop, behind_dialog, 960, 720, "The blurred copy of the screen below a dialog, once the fade has settled") {
  mp_ui_backdrop_props backdrop = {.size = sizeof(backdrop), .source = screen_image()};
  MP_UI_STACK(ui, "stack", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
    mp_ui_backdrop(ui, "backdrop", &backdrop);
    MP_UI_COL(ui, "dialog", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .align = MP_UI_ALIGN_CENTER,
              .justify = MP_UI_ALIGN_CENTER) {
      MP_UI_COL(ui, "panel", .bg = MP_UI_C_SURFACE, .p = MP_UI_SP_6, .gap = MP_UI_SP_3) {
        mp_ui_text(ui, "title", "Power", &(mp_ui_style){.type = MP_UI_T_LG});
        mp_ui_text(ui, "message", "Shut down the device?", NULL);
      }
    }
  }
}

MP_STORY(mp_ui_backdrop, strong_blur, 960, 720, "A larger blur radius (24 pixels) on the same screen") {
  mp_ui_backdrop_props backdrop = {.size = sizeof(backdrop), .source = screen_image(), .blur = 24};
  MP_UI_STACK(ui, "stack", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
    mp_ui_backdrop(ui, "backdrop", &backdrop);
  }
}

MP_STORY(mp_ui_backdrop_art, fill, 960, 720, "A game's art filling the screen under a title") {
  MP_UI_STACK(ui, "stack", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG) {
    mp_ui_backdrop_art(ui, "art",
                       &(mp_ui_backdrop_art_props){.size = sizeof(mp_ui_backdrop_art_props), .image = art_image(),
                                                   .fit = MP_UI_FIT_COVER});
    MP_UI_COL(ui, "content", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .p = MP_UI_SP_8, .justify = MP_UI_ALIGN_END) {
      mp_ui_text(ui, "title", "Star Quest", &(mp_ui_style){.type = MP_UI_T_XL});
    }
  }
}

MP_STORY(mp_ui_backdrop_art, curved_mask, 960, 720, "The Home art with its curved mask, fading into the page on the left") {
  MP_UI_STACK(ui, "stack", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG) {
    mp_ui_backdrop_art(ui, "art",
                       &(mp_ui_backdrop_art_props){.size = sizeof(mp_ui_backdrop_art_props), .image = art_image(),
                                                   .mask = MP_UI_MASK_CURVE, .mask_left = 25, .mask_inset = 4});
    MP_UI_COL(ui, "content", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .p = MP_UI_SP_8, .justify = MP_UI_ALIGN_END) {
      mp_ui_text(ui, "title", "Star Quest", &(mp_ui_style){.type = MP_UI_T_XL});
    }
  }
}

MP_STORY(mp_ui_backdrop_art, no_picture, 480, 240, "No picture yet: the art declares nothing and the page colour shows") {
  MP_UI_STACK(ui, "stack", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG) {
    mp_ui_backdrop_art(ui, "art", &(mp_ui_backdrop_art_props){.size = sizeof(mp_ui_backdrop_art_props)});
    MP_UI_COL(ui, "content", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .p = MP_UI_SP_4) {
      mp_ui_text(ui, "title", "Library", NULL);
    }
  }
}
