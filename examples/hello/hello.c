/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* mp-ui-hello: shows the loaded library version in a desktop window, or
 * writes the same screen to a PPM file with --headless.
 *
 * The version and feature query use the public API from the shared library.
 * The drawing still uses the internal canvas and SDL stub, because the public
 * component API arrives in a later pre-release. */
#include <minpocket/ui/ui.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/canvas.h"
#include "default-tokens.h"
#ifdef MP_UI_HAVE_SDL
#include "backend/sdl.h"
#endif

#define C(role) mp_ui__default_color[MP_UI__COLOR_##role]
#define SP(step) mp_ui__default_space[MP_UI__SPACE_##step]
#define T(name) mp_ui__default_type_scale[MP_UI__TYPE_##name]

static void draw(mp_ui__canvas *c) {
  char line[96];
  const int margin = SP(8);
  mp_ui__fill_rect(c, 0, 0, c->width, c->height, C(BG));
  mp_ui__fill_rect(c, margin, margin, c->width - 2 * margin, 360, C(SURFACE));
  mp_ui__stroke_rect(c, margin, margin, c->width - 2 * margin, 360, 2, C(BORDER));
  mp_ui__fill_rect(c, margin, margin, SP(2), 360, C(ACCENT));
  int x = margin + SP(8);
  int y = margin + SP(6);
  mp_ui__draw_text(c, x, y, "MinPocket UI", T(XL), C(FG));
  y += 12 * T(XL) + SP(4);
  snprintf(line, sizeof(line), "Library %s", mp_ui_version());
  mp_ui__draw_text(c, x, y, line, T(MD), C(ACCENT));
  y += 12 * T(MD) + SP(2);
  snprintf(line, sizeof(line), "Headers %s", MP_UI_VERSION_STRING);
  mp_ui__draw_text(c, x, y, line, T(SM), C(FG_MUTED));
  y += 12 * T(SM) + SP(1);
  snprintf(line, sizeof(line), "Core feature: %s", mp_ui_has(MP_UI_FEATURE_CORE) ? "yes" : "no");
  mp_ui__draw_text(c, x, y, line, T(SM), mp_ui_has(MP_UI_FEATURE_CORE) ? C(SUCCESS) : C(DANGER));
  const char *legend = "Esc Quit";
  int legend_scale = T(SM);
  mp_ui__draw_text(c, c->width - SP(6) - mp_ui__text_width(legend, legend_scale),
                   c->height - SP(6) - 12 * legend_scale, legend, legend_scale, C(FG_MUTED));
}

int main(int argc, char **argv) {
  const char *headless = NULL;
  int scale = 1, frames = 0;
  for (int i = 1; i < argc; ++i) {
    if (!strcmp(argv[i], "--headless") && i + 1 < argc)
      headless = argv[++i];
    else if (!strcmp(argv[i], "--scale") && i + 1 < argc)
      scale = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--frames") && i + 1 < argc)
      frames = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--version")) {
      printf("%s\n", mp_ui_version());
      return 0;
    } else {
      fprintf(stderr, "usage: %s [--headless OUT.ppm] [--scale N] [--frames N] [--version]\n", argv[0]);
      return 2;
    }
  }
  mp_ui__canvas canvas;
  if (mp_ui__canvas_init(&canvas, 960, 720) != 0)
    return 1;
  draw(&canvas);
  int status;
  if (headless) {
    status = mp_ui__ppm_write(&canvas, headless);
  } else {
#ifdef MP_UI_HAVE_SDL
    status = mp_ui__sdl_show(&canvas, "MinPocket UI", scale, frames);
#else
    (void)scale;
    (void)frames;
    fprintf(stderr, "mp-ui-hello: built without SDL; use --headless OUT.ppm\n");
    status = 1;
#endif
  }
  mp_ui__canvas_free(&canvas);
  return status == 0 ? 0 : 1;
}
