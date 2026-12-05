/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Headless golden-image test. Renders a synthetic fixture (shapes, every
 * default colour role and Monogram text) and compares it pixel by pixel with
 * the approved image.
 *
 *   test-golden GOLDEN.ppm ACTUAL.ppm
 *
 * On a mismatch the rendered image is written to ACTUAL.ppm for review. To
 * approve a change, run with MP_UI_UPDATE_GOLDEN=1, which rewrites
 * GOLDEN.ppm, then update tests/golden/SHA256SUMS. */
#include <stdio.h>
#include <stdlib.h>

#include "core/canvas.h"
#include "default-tokens.h"

#define C(role) mp_ui__default_color[MP_UI__COLOR_##role]

static void render_fixture(mp_ui__canvas *c) {
  mp_ui__fill_rect(c, 0, 0, c->width, c->height, C(BG));
  mp_ui__fill_rect(c, 8, 8, 240, 80, C(SURFACE));
  mp_ui__stroke_rect(c, 8, 8, 240, 80, 1, C(BORDER));
  mp_ui__fill_rect(c, 8, 8, 4, 80, C(ACCENT));
  mp_ui__draw_text(c, 20, 12, "MinPocket UI", 2, C(FG));
  mp_ui__draw_text(c, 20, 38, "AaBb 0123 \xc3\xa9\xc3\x9f? {}", 1, C(FG_MUTED));
  for (int i = 0; i < MP_UI__COLOR_COUNT; ++i)
    mp_ui__fill_rect(c, 16 + i * 12, 62, 10, 10, mp_ui__default_color[i]);
  mp_ui__stroke_rect(c, 14, 60, 14, 14, 1, C(FOCUS));
}

int main(int argc, char **argv) {
  if (argc != 3) {
    fprintf(stderr, "usage: %s GOLDEN.ppm ACTUAL.ppm\n", argv[0]);
    return 2;
  }
  mp_ui__canvas actual, golden;
  if (mp_ui__canvas_init(&actual, 256, 96) != 0)
    return 1;
  render_fixture(&actual);
  const char *update = getenv("MP_UI_UPDATE_GOLDEN");
  if (update && *update == '1') {
    int status = mp_ui__ppm_write(&actual, argv[1]);
    fprintf(stderr, "updated %s\n", argv[1]);
    return status == 0 ? 0 : 1;
  }
  for (int i = 0; i < actual.width * actual.height; ++i)
    actual.pixels[i] |= 0xff000000u;
  if (mp_ui__ppm_read(&golden, argv[1]) != 0) {
    fprintf(stderr, "cannot read golden %s\n", argv[1]);
    mp_ui__ppm_write(&actual, argv[2]);
    return 1;
  }
  long diff = 0;
  if (golden.width != actual.width || golden.height != actual.height) {
    diff = -1;
  } else {
    for (int i = 0; i < actual.width * actual.height; ++i)
      diff += golden.pixels[i] != actual.pixels[i];
  }
  if (diff != 0) {
    fprintf(stderr, "golden mismatch: %ld pixels differ (-1 = size); wrote %s\n", diff, argv[2]);
    mp_ui__ppm_write(&actual, argv[2]);
  }
  mp_ui__canvas_free(&golden);
  mp_ui__canvas_free(&actual);
  return diff == 0 ? 0 : 1;
}
