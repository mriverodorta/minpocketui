/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Canvas through the public API: the box is laid out like any element and the paint callback draws in it, relative to
 * its top left, clipped to it; an unchanged revision repaints nothing, a new one repaints only the canvas; the UI scale
 * multiplies what is painted; circles, discs, frames and text land on the expected pixels; theme colours resolve. */
#include <minpocket/ui/ui.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);                                         \
      return 1;                                                                                                        \
    }                                                                                                                  \
  } while (0)

enum { W = 320, H = 240 };
#define RED 0xffff0000u
#define GREEN 0xff00ff00u

typedef struct model {
  uint32_t revision;
  int x, paints, width, height;
  uint32_t accent;
} model;

static void paint(mp_ui_painter *p, int width, int height, void *user) {
  model *m = user;
  m->paints++;
  m->width = width, m->height = height;
  m->accent = mp_ui_paint_color(p, MP_UI_C_ACCENT);
  mp_ui_paint_fill(p, m->x, 0, 4, 4, RED);
  mp_ui_paint_fill(p, -10, 50, 400, 2, GREEN); /* wider than the box: clipped to it */
  mp_ui_paint_frame(p, 20, 20, 10, 10, 2, RED);
  mp_ui_paint_disc(p, 60, 30, 5, GREEN);
  mp_ui_paint_circle(p, 90, 30, 5, RED);
  mp_ui_paint_text(p, 0, 60, "Hi", 1, RED);
}

static void declare(mp_ui *ui, void *user) {
  model *m = user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .p = MP_UI_SP_4) { /* 16 px padding */
    mp_ui_canvas(ui, "canvas", &(mp_ui_canvas_props){.paint = paint, .user = m, .revision = m->revision},
                 &(mp_ui_style){.size = sizeof(mp_ui_style), .w = MP_UI_PX(120), .h = MP_UI_PX(80)});
  }
}

static uint32_t at(const uint32_t *px, int stride, int x, int y) { return px[y * stride + x] | 0xff000000u; }

int main(void) {
  CHECK(mp_ui_has(MP_UI_FEATURE_CANVAS));
  CHECK(mp_ui_paint_text_width("Hi", 1) == 12 && mp_ui_paint_text_width("Hi", 2) == 24);
  CHECK(mp_ui_paint_text_width(NULL, 1) == 0 && mp_ui_paint_text_width("Hi", 0) == 0);
  mp_ui_paint_fill(NULL, 0, 0, 1, 1, RED); /* ignored */

  for (int scale = 1; scale <= 2; ++scale) {
    mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = W, .height = H, .scale = scale});
    CHECK(ui);
    int ow = W * scale, oh = H * scale;
    uint32_t *px = calloc((size_t)ow * (size_t)oh, sizeof(uint32_t));
    CHECK(px);
    mp_ui_target target = {sizeof(mp_ui_target), px, ow, oh, 0, 1, 0, 0};
    model m = {.revision = 1, .x = 0};
    mp_ui_rect rects[MP_UI_MAX_DAMAGE_RECTS];
    mp_ui_step(ui, declare, &m, 0);
    CHECK(mp_ui_render(ui, &target, rects, MP_UI_MAX_DAMAGE_RECTS) > 0);
    CHECK(m.paints >= 1 && m.width == 120 && m.height == 80);
    CHECK(m.accent == (mp_ui_theme_color(mp_ui_theme_default(), MP_UI_C_ACCENT) | 0xff000000u));
    const uint32_t bg = at(px, ow, 0, 0);
    int o = 16 * scale; /* the canvas box's origin in output pixels */
    CHECK(at(px, ow, o, o) == RED && at(px, ow, o + 4 * scale - 1, o + 4 * scale - 1) == RED);
    CHECK(at(px, ow, o + 4 * scale, o) != RED);
    CHECK(at(px, ow, o - 1, o + 50 * scale) == bg); /* the green line stays inside the box */
    CHECK(at(px, ow, o, o + 50 * scale) == GREEN);
    CHECK(at(px, ow, o + 120 * scale - 1, o + 50 * scale) == GREEN);
    CHECK(at(px, ow, o + 120 * scale, o + 50 * scale) == bg);
    CHECK(at(px, ow, o + 20 * scale, o + 20 * scale) == RED);   /* frame edge */
    CHECK(at(px, ow, o + 25 * scale, o + 25 * scale) == bg);    /* frame inside */
    CHECK(at(px, ow, o + 60 * scale, o + 30 * scale) == GREEN); /* disc centre */
    CHECK(at(px, ow, o + 65 * scale, o + 30 * scale) == GREEN); /* disc edge */
    CHECK(at(px, ow, o + 95 * scale, o + 30 * scale) == RED);   /* circle edge */
    CHECK(at(px, ow, o + 90 * scale, o + 30 * scale) == bg);    /* circle inside */
    int text = 0;
    for (int y = o + 60 * scale; y < o + 72 * scale; ++y)
      for (int x = o; x < o + 12 * scale; ++x)
        text += at(px, ow, x, y) == RED;
    CHECK(text > 0);

    /* The same revision: nothing to repaint and no paint call. */
    int paints = m.paints;
    mp_ui_invalidate(ui);
    mp_ui_step(ui, declare, &m, 1000);
    CHECK(mp_ui_render(ui, &target, rects, MP_UI_MAX_DAMAGE_RECTS) == 0);
    CHECK(m.paints == paints);

    /* A new revision: the canvas alone is repainted, and the old drawing is gone. */
    m.revision = 2, m.x = 8;
    mp_ui_invalidate(ui);
    mp_ui_step(ui, declare, &m, 2000);
    int n = mp_ui_render(ui, &target, rects, MP_UI_MAX_DAMAGE_RECTS);
    CHECK(n >= 1 && m.paints > paints);
    for (int i = 0; i < n; ++i)
      CHECK(rects[i].x >= o && rects[i].y >= o && rects[i].x + rects[i].w <= o + 120 * scale &&
            rects[i].y + rects[i].h <= o + 80 * scale);
    CHECK(at(px, ow, o, o) != RED && at(px, ow, o + 8 * scale, o) == RED);

    free(px);
    mp_ui_destroy(ui);
  }
  puts("paint ok");
  return 0;
}
