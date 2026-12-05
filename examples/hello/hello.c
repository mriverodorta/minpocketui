/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* mp-ui-hello: shows the loaded library version in a desktop window, or
 * writes the same screen to a PPM file with --headless.
 *
 * The screen is declared with the public engine API (tokens, block macros,
 * text) and painted with mp_ui_step() + mp_ui_render(). Only the output
 * window and the PPM writer still use internal helpers; public backends
 * arrive with the input and focus work. */
#include <minpocket/ui/ui.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/canvas.h"
#ifdef MP_UI_HAVE_SDL
#include "backend/sdl.h"
#endif

enum { WIDTH = 960, HEIGHT = 720 };

static void declare(mp_ui *ui, void *user) {
  (void)user;
  char line[96];
  bool engine = mp_ui_has(MP_UI_FEATURE_ENGINE);
  MP_UI_COL(ui, "page", .p = MP_UI_SP_8, .bg = MP_UI_C_BG) {
    MP_UI_ROW(ui, "card", .w = MP_UI_GROW(1), .bg = MP_UI_C_SURFACE, .border = MP_UI_B_2) {
      MP_UI_BOX(ui, "accent", .px = MP_UI_SP_1, .h = MP_UI_GROW(1), .bg = MP_UI_C_ACCENT) {}
      MP_UI_COL(ui, "body", .px = MP_UI_SP_8, .py = MP_UI_SP_6, .gap = MP_UI_SP_2) {
        mp_ui_text(ui, "title", "MinPocket UI", &(mp_ui_style){.type = MP_UI_T_XL, .pb = MP_UI_SP_2});
        snprintf(line, sizeof(line), "Library %s", mp_ui_version());
        mp_ui_text(ui, "library", line, &(mp_ui_style){.fg = MP_UI_C_ACCENT});
        snprintf(line, sizeof(line), "Headers %s", MP_UI_VERSION_STRING);
        mp_ui_text(ui, "headers", line, &(mp_ui_style){.type = MP_UI_T_SM, .fg = MP_UI_C_FG_MUTED});
        snprintf(line, sizeof(line), "Engine feature: %s", engine ? "yes" : "no");
        mp_ui_text(ui, "engine", line,
                   &(mp_ui_style){.type = MP_UI_T_SM, .fg = engine ? MP_UI_C_SUCCESS : MP_UI_C_DANGER});
      }
    }
    mp_ui_spacer(ui, "fill");
    MP_UI_ROW(ui, "legend", .w = MP_UI_GROW(1), .justify = MP_UI_ALIGN_END) {
      mp_ui_text(ui, "quit", "Esc Quit", &(mp_ui_style){.type = MP_UI_T_SM, .fg = MP_UI_C_FG_MUTED});
    }
  }
}

int main(int argc, char **argv) {
  const char *headless = NULL;
  int scale = 1, frames = 0;
  bool hud = false;
  for (int i = 1; i < argc; ++i) {
    if (!strcmp(argv[i], "--headless") && i + 1 < argc)
      headless = argv[++i];
    else if (!strcmp(argv[i], "--scale") && i + 1 < argc)
      scale = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--hud"))
      hud = true;
    else if (!strcmp(argv[i], "--frames") && i + 1 < argc)
      frames = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--version")) {
      printf("%s\n", mp_ui_version());
      return 0;
    } else {
      fprintf(stderr, "usage: %s [--headless OUT.ppm] [--scale N] [--frames N] [--hud] [--version]\n", argv[0]);
      return 2;
    }
  }
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = WIDTH, .height = HEIGHT});
  mp_ui__canvas canvas;
  if (!ui || mp_ui__canvas_init(&canvas, WIDTH, HEIGHT) != 0)
    return 1;
  mp_ui_set_perf_hud(ui, hud);
  mp_ui_step(ui, declare, NULL, 0);
  mp_ui_target target = {.size = sizeof(mp_ui_target), .pixels = canvas.pixels, .width = WIDTH, .height = HEIGHT,
                         .stride = WIDTH, .age = 0};
  if (mp_ui_last_error(ui) != 0 || mp_ui_render(ui, &target, NULL, 0) < 1) {
    fprintf(stderr, "mp-ui-hello: engine error %d\n", mp_ui_last_error(ui));
    return 1;
  }
  mp_ui_destroy(ui);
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
