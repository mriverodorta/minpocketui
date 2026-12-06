/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Frame statistics and the perf HUD overlay. */
#include <stdio.h>
#include <string.h>

#include "core/canvas.h"
#include "internal.h"

enum { HUD_LINES = 5, HUD_COLUMNS = 24 };

static int hud_scale(const mp_ui *ui) { return mp_ui__type_scale(ui, MP_UI_T_XS); }

mp_ui_rect mp_ui__hud_rect(const mp_ui *ui) {
  int s = hud_scale(ui), pad = 2 * s, margin = 4 * ui->scale;
  int w = HUD_COLUMNS * MP_UI__GLYPH_ADVANCE * s + 2 * pad;
  int h = HUD_LINES * MP_UI__GLYPH_HEIGHT * s + 2 * pad;
  int out_w = ui->width * ui->scale, out_h = ui->height * ui->scale;
  mp_ui_rect r = {out_w - w - margin, margin, w, h};
  return mp_ui__rect_intersect(r, (mp_ui_rect){0, 0, out_w, out_h});
}

/* "12.34" milliseconds from microseconds. */
static void ms(char *out, size_t cap, uint32_t us) {
  snprintf(out, cap, "%u.%02u", (unsigned)(us / 1000u), (unsigned)((us % 1000u) / 10u));
}

void mp_ui__hud_paint(const mp_ui *ui, mp_ui__canvas *canvas) {
  const mp_ui_stats *st = &ui->stats;
  int s = hud_scale(ui), pad = 2 * s, margin = 4 * ui->scale;
  int out_w = ui->width * ui->scale;
  int w = HUD_COLUMNS * MP_UI__GLYPH_ADVANCE * s + 2 * pad;
  int h = HUD_LINES * MP_UI__GLYPH_HEIGHT * s + 2 * pad;
  int x = out_w - w - margin, y = margin;
  uint32_t panel = (mp_ui__color(ui, MP_UI_C_OVERLAY) & 0x00ffffffu) | 0xe0000000u;
  mp_ui__fill_rect(canvas, x, y, w, h, panel);
  mp_ui__stroke_rect(canvas, x, y, w, h, ui->scale, mp_ui__color(ui, MP_UI_C_ACCENT) | 0xff000000u);

  char a[16], b[16], line[HUD_LINES][64];
  snprintf(line[0], sizeof(line[0]), "frame %u idle %u", (unsigned)st->frames, (unsigned)st->idle_steps);
  ms(a, sizeof(a), st->declare_us);
  ms(b, sizeof(b), st->layout_us);
  snprintf(line[1], sizeof(line[1]), "decl %s lay %s", a, b);
  ms(a, sizeof(a), st->diff_us);
  ms(b, sizeof(b), st->render_us);
  snprintf(line[2], sizeof(line[2]), "diff %s draw %s", a, b);
  snprintf(line[3], sizeof(line[3]), "dmg %upx el %u", (unsigned)st->damage_px, (unsigned)st->elements);
  /* Layer cache: layers kept, their memory, renders that reused them / painted into them first. */
  snprintf(line[4], sizeof(line[4]), "lyr %u %uK %u/%u", (unsigned)st->layers, (unsigned)(st->layer_bytes >> 10),
           (unsigned)st->layer_hits, (unsigned)st->layer_misses);
  uint32_t fg = mp_ui__color(ui, MP_UI_C_FG) | 0xff000000u;
  uint32_t muted = mp_ui__color(ui, MP_UI_C_FG_MUTED) | 0xff000000u;
  for (int i = 0; i < HUD_LINES; ++i)
    mp_ui__draw_text(canvas, x + pad, y + pad + i * MP_UI__GLYPH_HEIGHT * s, line[i], s, i == 0 ? fg : muted);
}

void mp_ui_set_perf_hud(mp_ui *ui, bool visible) {
  if (!ui || ui->hud == visible)
    return;
  ui->hud = visible;
  ui->hud_dirty = true; /* repaint its corner (with or without it) next step */
}

int mp_ui_stats_get(const mp_ui *ui, mp_ui_stats *out) {
  if (!ui || !out)
    return -1;
  size_t n = out->size ? (out->size < sizeof(*out) ? out->size : sizeof(*out)) : sizeof(*out);
  uint32_t size = out->size;
  memcpy(out, &ui->stats, n);
  out->size = size ? size : (uint32_t)sizeof(*out);
  return 0;
}
