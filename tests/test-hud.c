/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Frame statistics and the perf HUD: values, damage (an idle screen stays
 * idle with the HUD on), hiding it restores the pixels, and a golden image
 * with fixed timings.
 *
 *   test-hud GOLDEN.ppm ACTUAL.ppm    (MP_UI_UPDATE_GOLDEN=1 rewrites GOLDEN.ppm) */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/canvas.h"
#include "internal.h"

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);                                         \
      return 1;                                                                                                        \
    }                                                                                                                  \
  } while (0)

enum { W = 320, H = 240 };
static uint32_t pixels[W * H], reference[W * H];

static void declare(mp_ui *ui, void *user) {
  (void)user;
  MP_UI_COL(ui, "root", .p = MP_UI_SP_4, .gap = MP_UI_SP_2, .bg = MP_UI_C_BG) {
    mp_ui_text(ui, "title", "Display", &(mp_ui_style){.size = sizeof(mp_ui_style), .type = MP_UI_T_LG});
    for (unsigned i = 0; i < 4; ++i) {
      MP_UI__BLOCK(ui, mp_ui_open(ui, "row", i,
                                  &(mp_ui_style){.size = sizeof(mp_ui_style), .w = MP_UI_GROW(1), .p = MP_UI_SP_2,
                                                 .bg = MP_UI_C_SURFACE})) {
        mp_ui_text(ui, "label", "Setting", &(mp_ui_style){.size = sizeof(mp_ui_style), .type = MP_UI_T_XS});
      }
    }
  }
}

static int render(mp_ui *ui, uint32_t *px, unsigned age, mp_ui_rect *rects) {
  mp_ui_target target = {.size = sizeof(mp_ui_target), .pixels = px, .width = W, .height = H,
                         .stride = W, .age = age};
  return mp_ui_render(ui, &target, rects, MP_UI_MAX_DAMAGE_RECTS);
}

int main(int argc, char **argv) {
  if (argc != 3) {
    fprintf(stderr, "usage: %s GOLDEN.ppm ACTUAL.ppm\n", argv[0]);
    return 2;
  }
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = W, .height = H});
  CHECK(ui);
  mp_ui_rect rects[MP_UI_MAX_DAMAGE_RECTS];
  mp_ui_stats st;

  /* Statistics without the HUD. */
  mp_ui_step(ui, declare, NULL, 0);
  CHECK(render(ui, pixels, 0, rects) == 1);
  memset(&st, 0, sizeof(st));
  CHECK(mp_ui_stats_get(ui, &st) == 0 && st.size == sizeof(st));
  CHECK(st.frames == 1 && st.declares == 1 && st.idle_steps == 0);
  CHECK(st.elements == 10 && st.commands > 0);
  CHECK(st.damage_rects == 1 && st.damage_px == W * H && st.painted_px == W * H);
  CHECK(mp_ui_stats_get(NULL, &st) == -1 && mp_ui_stats_get(ui, NULL) == -1);

  /* A shorter struct (an older app): only its fields are written. */
  unsigned char raw[sizeof(mp_ui_stats) + 8];
  memset(raw, 0xab, sizeof(raw));
  mp_ui_stats *older = (mp_ui_stats *)(void *)raw;
  older->size = (uint32_t)offsetof(mp_ui_stats, damage_px);
  CHECK(mp_ui_stats_get(ui, older) == 0 && older->frames == 1 && older->size == offsetof(mp_ui_stats, damage_px));
  CHECK(raw[offsetof(mp_ui_stats, damage_px)] == 0xab);

  /* Idle step: no damage, counted. */
  mp_ui_step(ui, declare, NULL, 0);
  CHECK(render(ui, pixels, 1, rects) == 0);
  mp_ui_stats_get(ui, &st);
  CHECK(st.frames == 2 && st.idle_steps == 1 && st.damage_px == 0);

  /* Showing the HUD repaints only its corner. */
  mp_ui_rect hud = mp_ui__hud_rect(ui);
  CHECK(hud.x == 20 && hud.y == 4 && hud.w == 296 && hud.h == 128);
  mp_ui_set_perf_hud(ui, true);
  mp_ui_step(ui, declare, NULL, 0);
  CHECK(render(ui, pixels, 1, rects) == 1);
  CHECK(rects[0].x == hud.x && rects[0].y == hud.y && rects[0].w == hud.w && rects[0].h == hud.h);
  /* With the HUD on, an idle step is still idle. */
  mp_ui_step(ui, declare, NULL, 0);
  CHECK(render(ui, pixels, 1, rects) == 0);
  /* A declaration with no change damages only the HUD (its numbers change). */
  mp_ui_invalidate(ui);
  mp_ui_step(ui, declare, NULL, 0);
  CHECK(render(ui, pixels, 1, rects) == 1 && rects[0].x == hud.x && rects[0].w == hud.w);

  /* Golden with fixed timings (frame counts are deterministic). */
  ui->stats.declare_us = 123;
  ui->stats.layout_us = 4567;
  ui->stats.diff_us = 8;
  ui->stats.render_us = 1999;
  CHECK(render(ui, pixels, 0, rects) == 1);
  mp_ui__canvas actual = {0}, golden = {0};
  CHECK(mp_ui__canvas_init(&actual, W, H) == 0);
  memcpy(actual.pixels, pixels, sizeof(pixels));
  const char *update = getenv("MP_UI_UPDATE_GOLDEN");
  if (update && *update == '1') {
    CHECK(mp_ui__ppm_write(&actual, argv[1]) == 0);
    fprintf(stderr, "updated %s\n", argv[1]);
  } else {
    if (mp_ui__ppm_read(&golden, argv[1]) != 0 || golden.width != W || golden.height != H) {
      mp_ui__ppm_write(&actual, argv[2]);
      fprintf(stderr, "cannot read golden %s; wrote %s\n", argv[1], argv[2]);
      return 1;
    }
    long diff = 0;
    for (int i = 0; i < W * H; ++i)
      diff += golden.pixels[i] != (actual.pixels[i] | 0xff000000u);
    if (diff) {
      mp_ui__ppm_write(&actual, argv[2]);
      fprintf(stderr, "%ld pixels differ; wrote %s\n", diff, argv[2]);
      return 1;
    }
    mp_ui__canvas_free(&golden);
  }
  mp_ui__canvas_free(&actual);

  /* Hiding it repaints the corner back to the screen without it. */
  mp_ui_set_perf_hud(ui, false);
  mp_ui_step(ui, declare, NULL, 0);
  CHECK(render(ui, pixels, 1, rects) == 1 && rects[0].x == hud.x && rects[0].h == hud.h);
  CHECK(render(ui, reference, 0, rects) == 1);
  CHECK(memcmp(pixels, reference, sizeof(pixels)) == 0);

  mp_ui_destroy(ui);
  return 0;
}
