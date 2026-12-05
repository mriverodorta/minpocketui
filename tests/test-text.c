/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#include <stdio.h>

#include "core/canvas.h"

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);                                         \
      return 1;                                                                                                        \
    }                                                                                                                  \
  } while (0)

int main(void) {
  mp_ui__canvas canvas;
  CHECK(mp_ui__canvas_init(&canvas, 64, 16) == 0);
  CHECK(mp_ui__text_width("", 1) == 0);
  CHECK(mp_ui__text_width("Ab", 1) == 12);
  CHECK(mp_ui__text_width("Ab", 3) == 36);
  CHECK(mp_ui__text_width("\xc3\xa9", 1) == 6);                 /* one code point */
  CHECK(mp_ui__text_width("\xe2\x82", 1) == 12);                /* truncated: two replacement steps */
  CHECK(mp_ui__text_width("\xff\xfe", 1) == 12);                /* invalid bytes advance one by one */
  CHECK(mp_ui__draw_text(&canvas, -10, -5, "clip", 2, 0xffffffffu) == 48); /* clipped, no crash */
  CHECK(mp_ui__draw_text(&canvas, 0, 0, "\xf0\x9f\x99\x82", 1, 0xffffffffu) == 6); /* unknown: '?' */
  int ink = 0;
  for (int i = 0; i < canvas.width * canvas.height; ++i)
    ink += canvas.pixels[i] != 0;
  CHECK(ink > 0);
  mp_ui__canvas_free(&canvas);
  CHECK(mp_ui__canvas_init(&canvas, 0, 10) != 0);
  return 0;
}
