/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Render list, damage tracking, painting and the frame step. */
#include "internal.h"

#include <errno.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "core/canvas.h"

/* ---- Rectangles ---- */

static bool rect_empty(mp_ui_rect r) { return r.w <= 0 || r.h <= 0; }

mp_ui_rect mp_ui__rect_intersect(mp_ui_rect a, mp_ui_rect b) {
  int x0 = a.x > b.x ? a.x : b.x, y0 = a.y > b.y ? a.y : b.y;
  int x1 = a.x + a.w < b.x + b.w ? a.x + a.w : b.x + b.w;
  int y1 = a.y + a.h < b.y + b.h ? a.y + a.h : b.y + b.h;
  if (x1 <= x0 || y1 <= y0)
    return (mp_ui_rect){0, 0, 0, 0};
  return (mp_ui_rect){x0, y0, x1 - x0, y1 - y0};
}

mp_ui_rect mp_ui__rect_union(mp_ui_rect a, mp_ui_rect b) {
  if (rect_empty(a))
    return b;
  if (rect_empty(b))
    return a;
  int x0 = a.x < b.x ? a.x : b.x, y0 = a.y < b.y ? a.y : b.y;
  int x1 = a.x + a.w > b.x + b.w ? a.x + a.w : b.x + b.w;
  int y1 = a.y + a.h > b.y + b.h ? a.y + a.h : b.y + b.h;
  return (mp_ui_rect){x0, y0, x1 - x0, y1 - y0};
}

static int64_t area(mp_ui_rect r) { return rect_empty(r) ? 0 : (int64_t)r.w * r.h; }

/* Rectangles that overlap or touch are merged so that damage stays few and simple. */
static bool touches(mp_ui_rect a, mp_ui_rect b) {
  return a.x <= b.x + b.w && b.x <= a.x + a.w && a.y <= b.y + b.h && b.y <= a.y + a.h;
}

/* ---- Render list ---- */

void mp_ui__list_reset(mp_ui__list *list) {
  list->count = 0;
  list->text_used = 0;
}

mp_ui__cmd *mp_ui__list_push(mp_ui *ui, mp_ui__list *list) {
  if (list->count >= list->capacity) {
    ui->error = ENOSPC;
    return NULL;
  }
  mp_ui__cmd *cmd = &list->cmds[list->count++];
  memset(cmd, 0, sizeof(*cmd));
  return cmd;
}

const char *mp_ui__list_text(mp_ui *ui, mp_ui__list *list, const char *text, int32_t len) {
  if (len < 0 || list->text_used + (size_t)len + 1 > list->text_capacity) {
    ui->error = ENOSPC;
    return NULL;
  }
  char *dst = list->text + list->text_used;
  memcpy(dst, text, (size_t)len);
  dst[len] = 0;
  list->text_used += (size_t)len + 1;
  return dst;
}

#define HASH_FIELD(h, f) h = mp_ui__hash_bytes(h, &(f), sizeof(f))

void mp_ui__cmd_finish(mp_ui__cmd *cmd) {
  uint32_t h = 2166136261u;
  HASH_FIELD(h, cmd->type);
  if (cmd->type == MP_UI__CMD_IMAGE && cmd->picture.external) {
    /* A hole: the same pixels (none) whatever the picture and its opacity; the host composes those. */
    HASH_FIELD(h, cmd->picture.external);
    HASH_FIELD(h, cmd->box);
    HASH_FIELD(h, cmd->clip);
    if (cmd->level)
      HASH_FIELD(h, cmd->level);
    cmd->hash = h;
    return;
  }
  HASH_FIELD(h, cmd->fit);
  if (cmd->selection) { /* 2.21.0: a moving highlight's pixels change with its step */
    HASH_FIELD(h, cmd->selection);
    HASH_FIELD(h, cmd->sel_step);
  }
  HASH_FIELD(h, cmd->border);
  HASH_FIELD(h, cmd->box);
  HASH_FIELD(h, cmd->clip);
  HASH_FIELD(h, cmd->color);
  HASH_FIELD(h, cmd->scale);
  if (cmd->text)
    h = mp_ui__hash_bytes(h, cmd->text, (size_t)cmd->text_len);
  HASH_FIELD(h, cmd->image.pixels);
  HASH_FIELD(h, cmd->image.width);
  HASH_FIELD(h, cmd->image.height);
  HASH_FIELD(h, cmd->image.stride);
  HASH_FIELD(h, cmd->image.generation);
  HASH_FIELD(h, cmd->image.opaque);
  HASH_FIELD(h, cmd->icon);
  HASH_FIELD(h, cmd->glyph_serial);
  if (cmd->type == MP_UI__CMD_IMAGE && cmd->picture.on)
    HASH_FIELD(h, cmd->picture);
  if (cmd->type == MP_UI__CMD_CANVAS) {
    HASH_FIELD(h, cmd->canvas.paint);
    HASH_FIELD(h, cmd->canvas.user);
    HASH_FIELD(h, cmd->canvas.revision);
    HASH_FIELD(h, cmd->theme);
  }
  HASH_FIELD(h, cmd->fade);
  if (cmd->type == MP_UI__CMD_FILL && cmd->picture.external) /* a fill the host composes: nothing in the UI */
    HASH_FIELD(h, cmd->picture.external);
  if (cmd->level) /* 2.8.0: a command that moves to another level is new pixels in both levels' buffers */
    HASH_FIELD(h, cmd->level);
  cmd->hash = h;
}

/* An icon scaled to fill its box, centred, keeping its shape (style.icon_fit, 2.0.0-pre.20). Each output pixel takes
 * the share of its area the scaled mask covers as alpha: exact coverage of the icon's square grid, which is how v1
 * rasterized the same Pixelarticons into its 32-pixel icon font. */
static void draw_icon_fit(mp_ui__canvas *canvas, mp_ui_rect b, const uint32_t *rows, int iw, int ih, uint32_t argb) {
  /* fixed point: the output pixel is `den` units, a mask cell `num` units */
  int side_w = b.w * ih <= b.h * iw ? b.w : (b.h * iw + ih / 2) / ih;
  int side_h = b.w * ih <= b.h * iw ? (b.w * ih + iw / 2) / iw : b.h;
  if (side_w < 1 || side_h < 1)
    return;
  int ox = b.x + (b.w - side_w) / 2, oy = b.y + (b.h - side_h) / 2;
  uint32_t alpha = argb >> 24, rgb = argb & 0xffffffu;
  for (int ty = 0; ty < side_h; ++ty) {
    /* the output row covers mask rows [ty*ih/side_h, (ty+1)*ih/side_h), in units of 1/side_h of a mask row */
    int y0 = ty * ih, y1 = (ty + 1) * ih;
    for (int tx = 0; tx < side_w; ++tx) {
      int x0 = tx * iw, x1 = (tx + 1) * iw;
      long covered = 0;
      for (int my = y0 / side_h; my * side_h < y1 && my < ih; ++my) {
        int cy0 = my * side_h > y0 ? my * side_h : y0, cy1 = (my + 1) * side_h < y1 ? (my + 1) * side_h : y1;
        uint32_t bits = rows[my];
        for (int mx = x0 / side_w; mx * side_w < x1 && mx < iw; ++mx) {
          if (!(bits >> mx & 1u))
            continue;
          int cx0 = mx * side_w > x0 ? mx * side_w : x0, cx1 = (mx + 1) * side_w < x1 ? (mx + 1) * side_w : x1;
          covered += (long)(cx1 - cx0) * (cy1 - cy0);
        }
      }
      if (!covered)
        continue;
      long whole = (long)iw * ih;
      uint32_t a = (uint32_t)((covered * alpha + whole / 2) / whole);
      if (a)
        mp_ui__fill_rect(canvas, ox + tx, oy + ty, 1, 1, a << 24 | rgb);
    }
  }
}

/* ---- Damage ---- */

static void damage_full(mp_ui__damage *damage, int out_w, int out_h) {
  damage->full = true;
  damage->count = 1;
  damage->rects[0] = (mp_ui_rect){0, 0, out_w, out_h};
}

void mp_ui__damage_add(mp_ui__damage *damage, mp_ui_rect rect, int out_w, int out_h) {
  rect = mp_ui__rect_intersect(rect, (mp_ui_rect){0, 0, out_w, out_h});
  if (damage->full || rect_empty(rect))
    return;
  /* Absorb every rectangle the new one touches, repeatedly. */
  for (bool merged = true; merged;) {
    merged = false;
    for (int i = 0; i < damage->count; ++i) {
      if (touches(damage->rects[i], rect)) {
        rect = mp_ui__rect_union(rect, damage->rects[i]);
        damage->rects[i] = damage->rects[--damage->count];
        merged = true;
        break;
      }
    }
  }
  if (damage->count == MP_UI_MAX_DAMAGE_RECTS) {
    /* Full: merge with the rectangle that grows the least. */
    int best = 0;
    int64_t best_cost = INT64_MAX;
    for (int i = 0; i < damage->count; ++i) {
      mp_ui_rect u = mp_ui__rect_union(rect, damage->rects[i]);
      int64_t cost = area(u) - area(rect) - area(damage->rects[i]);
      if (cost < best_cost) {
        best_cost = cost;
        best = i;
      }
    }
    mp_ui_rect u = mp_ui__rect_union(rect, damage->rects[best]);
    damage->rects[best] = damage->rects[--damage->count];
    mp_ui__damage_add(damage, u, out_w, out_h);
    return;
  }
  damage->rects[damage->count++] = rect;
  int64_t total = 0;
  for (int i = 0; i < damage->count; ++i)
    total += area(damage->rects[i]);
  if (total * 2 > (int64_t)out_w * out_h)
    damage_full(damage, out_w, out_h);
}

/* Small open-addressing table from command key to index in the previous list. */
enum { KEY_TABLE_BITS = 13, KEY_TABLE_SIZE = 1 << KEY_TABLE_BITS };

void mp_ui__diff(const mp_ui__list *previous, const mp_ui__list *current, int out_w, int out_h,
                 mp_ui__damage *damage) {
  static _Thread_local int32_t table[KEY_TABLE_SIZE];
  static _Thread_local uint8_t matched[KEY_TABLE_SIZE];
  memset(damage, 0, sizeof(*damage));
  if (previous->count > KEY_TABLE_SIZE / 2 || current->count > KEY_TABLE_SIZE / 2) {
    damage_full(damage, out_w, out_h);
    return;
  }
  memset(table, 0xff, sizeof(table));
  memset(matched, 0, (size_t)previous->count);
  for (int i = 0; i < previous->count; ++i) {
    uint32_t slot = previous->cmds[i].key & (KEY_TABLE_SIZE - 1);
    while (table[slot] >= 0)
      slot = (slot + 1) & (KEY_TABLE_SIZE - 1);
    table[slot] = i;
  }
  for (int i = 0; i < current->count && !damage->full; ++i) {
    const mp_ui__cmd *cmd = &current->cmds[i];
    int32_t found = -1;
    for (uint32_t slot = cmd->key & (KEY_TABLE_SIZE - 1); table[slot] >= 0; slot = (slot + 1) & (KEY_TABLE_SIZE - 1)) {
      int32_t j = table[slot];
      if (previous->cmds[j].key == cmd->key && !matched[j]) {
        found = j;
        break;
      }
    }
    if (found < 0) {
      if (cmd->picture.external != 2) /* 2.8.0: a level picture paints nothing on the CPU (the host composes it) */
        mp_ui__damage_add(damage, cmd->clip, out_w, out_h);
      continue;
    }
    matched[found] = 1;
    if (previous->cmds[found].hash != cmd->hash &&
        (cmd->picture.external != 2 || previous->cmds[found].picture.external != 2)) {
      mp_ui__damage_add(damage, previous->cmds[found].clip, out_w, out_h);
      mp_ui__damage_add(damage, cmd->clip, out_w, out_h);
    }
  }
  for (int j = 0; j < previous->count && !damage->full; ++j)
    if (!matched[j] && previous->cmds[j].picture.external != 2)
      mp_ui__damage_add(damage, previous->cmds[j].clip, out_w, out_h);
}

/* ---- Painting ---- */

/* Canvas painter: a canvas command's box origin, the UI scale and its opacity. The canvas clip is already the
 * command's visible part. */
struct mp_ui_painter {
  mp_ui__canvas *canvas;
  int x, y, scale;
  uint32_t opacity;
  const mp_ui_theme *theme;
};

static uint32_t painter_argb(const mp_ui_painter *p, uint32_t argb) {
  if (p->opacity >= 255)
    return argb;
  return (argb & 0x00ffffffu) | (((argb >> 24) * p->opacity / 255u) << 24);
}

void mp_ui_paint_fill(mp_ui_painter *p, int x, int y, int w, int h, uint32_t argb) {
  if (!p || w <= 0 || h <= 0)
    return;
  int s = p->scale;
  mp_ui__fill_rect(p->canvas, p->x + x * s, p->y + y * s, w * s, h * s, painter_argb(p, argb));
}

void mp_ui_paint_frame(mp_ui_painter *p, int x, int y, int w, int h, int width, uint32_t argb) {
  if (!p || w <= 0 || h <= 0 || width <= 0)
    return;
  if (2 * width >= w || 2 * width >= h) {
    mp_ui_paint_fill(p, x, y, w, h, argb);
    return;
  }
  mp_ui_paint_fill(p, x, y, w, width, argb);
  mp_ui_paint_fill(p, x, y + h - width, w, width, argb);
  mp_ui_paint_fill(p, x, y + width, width, h - 2 * width, argb);
  mp_ui_paint_fill(p, x + w - width, y + width, width, h - 2 * width, argb);
}

void mp_ui_paint_circle(mp_ui_painter *p, int cx, int cy, int radius, uint32_t argb) {
  if (!p || radius < 0)
    return;
  /* Midpoint circle; each point once, so translucent colours do not stack (the octants meet on the diagonals and
   * the axes, where the same point is listed twice). */
  int a = radius, b = 0, error = 1 - radius;
  while (a >= b) {
    const int dx[8] = {a, b, -b, -a, -a, -b, b, a};
    const int dy[8] = {b, a, a, b, -b, -a, -a, -b};
    for (int i = 0; i < 8; ++i) {
      bool repeat = false;
      for (int j = 0; j < i && !repeat; ++j)
        repeat = dx[j] == dx[i] && dy[j] == dy[i];
      if (!repeat)
        mp_ui_paint_fill(p, cx + dx[i], cy + dy[i], 1, 1, argb);
    }
    ++b;
    if (error < 0)
      error += 2 * b + 1;
    else
      error += 2 * (b - --a) + 1;
  }
}

void mp_ui_paint_disc(mp_ui_painter *p, int cx, int cy, int radius, uint32_t argb) {
  if (!p || radius < 0)
    return;
  int span = radius;
  for (int row = 0; row <= radius; ++row) {
    while (span * span + row * row > radius * radius)
      --span;
    mp_ui_paint_fill(p, cx - span, cy + row, 2 * span + 1, 1, argb);
    if (row)
      mp_ui_paint_fill(p, cx - span, cy - row, 2 * span + 1, 1, argb);
  }
}

int mp_ui_paint_text(mp_ui_painter *p, int x, int y, const char *utf8, int scale, uint32_t argb) {
  if (!p || !utf8 || scale < 1)
    return 0;
  int s = p->scale;
  return mp_ui__draw_text(p->canvas, p->x + x * s, p->y + y * s, utf8, scale * s, painter_argb(p, argb)) / s;
}

int mp_ui_paint_text_width(const char *utf8, int scale) {
  return utf8 && scale >= 1 ? mp_ui__text_width(utf8, scale) : 0;
}

uint32_t mp_ui_paint_color(const mp_ui_painter *p, mp_ui_color role) {
  return p && p->theme ? mp_ui_theme_color(p->theme, role) | 0xff000000u : 0;
}

/* 2.1.0: an icon from the host's source (glyphs.h), fitted in the icon's box and centred. Returns 0 when the source
 * has no glyph for it (the built-in one is drawn). */
static int draw_icon_source(mp_ui__canvas *canvas, const mp_ui__cmd *cmd) {
  const mp_ui_rect b = cmd->box;
  int edge = b.w < b.h ? b.w : b.h;
  mp_ui_glyph g = {0};
  if (edge < 1 || !cmd->icons->icon(cmd->icons->user, (mp_ui_icon_id)cmd->icon, edge, &g) || !g.coverage ||
      g.width < 1 || g.height < 1)
    return 0;
  mp_ui__fill_coverage(canvas, b.x + (b.w - g.width) / 2, b.y + (b.h - g.height) / 2, g.width, g.height, g.coverage,
                       g.stride > 0 ? g.stride : g.width, cmd->color);
  return 1;
}

/* ---- 2.21.0: the comets highlight (proposal 0018 M4, the owner's sketch) ----
 * The highlight's own colour breathes between a deeper and a lighter tint every 2 s, a soft light a quarter of its
 * width drifts across it, and two comets half a lap apart run along its edge, a lap every 4 s, their tails fading
 * into what lies under them. Light highlights (the focus fill) get deep blue comets, others white ones. All of it is
 * the highlight's own command, so the item's text is drawn over it. */
static uint32_t sel_mix(uint32_t a, uint32_t b, int t256) {
  uint32_t out = a & 0xff000000u;
  for (int sh = 0; sh < 24; sh += 8) {
    int ca = (int)(a >> sh & 255), cb = (int)(b >> sh & 255);
    out |= (uint32_t)(ca + (cb - ca) * t256 / 256) << sh;
  }
  return out;
}

static int sel_light(uint32_t c) {
  return (int)(c >> 16 & 255) * 3 + (int)(c >> 8 & 255) * 6 + (int)(c & 255) > 1400;
}

/* 256 * (0.5 - 0.5 cos(2 pi i / 60)), the breath over 2 s in 60 steps */
static const uint8_t sel_breath[60] = {
      0,   1,   3,   6,  11,  17,  24,  33,  42,  53,  64,  76,  88, 101, 115, 128, 141, 155, 168, 180,
    192, 203, 214, 223, 232, 239, 245, 250, 253, 255, 255, 255, 253, 250, 245, 239, 232, 223, 214, 203,
    192, 180, 168, 155, 141, 128, 115, 101,  88,  76,  64,  53,  42,  33,  24,  17,  11,   6,   3,   1};

static uint32_t sel_tint(uint32_t c, bool frame, int x, const mp_ui_rect *r, int step) {
  uint32_t a = c & 0xff000000u, lo, hi, glow;
  if (frame) {                            /* a focus frame: deeper and brighter tints of its colour */
    lo = sel_mix(c, a | 0x143c96u, 102);
    hi = sel_mix(c, a | 0xffffffu, 179);
    glow = a | 0xf0fcffu;
  } else if (sel_light(c)) {
    lo = sel_mix(c, a | 0x3c50c8u, 77);  /* toward deep blue, 30 % */
    hi = sel_mix(c, a | 0xffffffu, 154); /* toward white, 60 % */
    glow = a | 0xffffffu;
  } else {
    lo = c;
    hi = sel_mix(c, a | 0x8296f0u, 77);
    glow = a | 0xf0fcffu;
  }
  uint32_t base = sel_mix(lo, hi, sel_breath[step % 60]);
  /* the drifting light: a triangle a quarter of the width wide, centred at step / 120 of the width */
  int w = r->w > 0 ? r->w : 1;
  int d = ((x - r->x) * 120 / w - step + 180) % 120 - 60; /* -60..59, 0 = the light's centre */
  int g = 256 - (d < 0 ? -d : d) * 256 / 15;            /* 15 steps of 120 = an eighth on each side */
  return g > 0 ? sel_mix(base, glow, g * 90 / 256) : base;
}

/* The point at distance p (0..perimeter) along the inner edge of r, clockwise from the top-left corner. */
static void sel_point(const mp_ui_rect *r, int t, int p, int *x, int *y) {
  int w = r->w - t, h = r->h - t;
  if (p < w) { *x = r->x + p; *y = r->y; return; }
  p -= w;
  if (p < h) { *x = r->x + r->w - t; *y = r->y + p; return; }
  p -= h;
  if (p < w) { *x = r->x + r->w - t - p; *y = r->y + r->h - t; return; }
  p -= w;
  *x = r->x;
  *y = r->y + r->h - t - p;
}

static void paint_selection(mp_ui__canvas *canvas, const mp_ui__cmd *cmd) {
  const mp_ui_rect b = cmd->box;
  int step = cmd->sel_step;
  bool frame = cmd->selection == MP_UI__SEL_FRAME;
  int t; /* the comets' thickness: the frame's width, or 3 pixels of the fill (a quarter of a short box at most) */
  if (cmd->selection == MP_UI__SEL_FRAME) {
    int l = cmd->border[0], r = cmd->border[1], tp = cmd->border[2], bo = cmd->border[3];
    for (int x = b.x; x < b.x + b.w; ++x) {
      uint32_t c = sel_tint(cmd->color, frame, x, &b, step);
      mp_ui__fill_rect(canvas, x, b.y, 1, tp, c);
      mp_ui__fill_rect(canvas, x, b.y + b.h - bo, 1, bo, c);
      if (x < b.x + l || x >= b.x + b.w - r)
        mp_ui__fill_rect(canvas, x, b.y + tp, 1, b.h - tp - bo, c);
    }
    t = tp > 0 ? tp : 1;
  } else {
    for (int x = b.x; x < b.x + b.w; ++x)
      mp_ui__fill_rect(canvas, x, b.y, 1, b.h, sel_tint(cmd->color, frame, x, &b, step));
    t = 3;
    if (t * 4 > b.h)
      t = b.h / 4 > 0 ? b.h / 4 : 1;
  }
  int per = 2 * (b.w - t) + 2 * (b.h - t);
  if (b.w <= 2 * t || b.h <= 2 * t || per <= 0)
    return;
  uint32_t a = cmd->color & 0xff000000u;
  bool light = !frame && sel_light(cmd->color);
  uint32_t head = a | (light ? 0x1c3496u : 0xffffffu), tail = a | (light ? 0x466edcu : 0xebfaffu);
  int len = per * 16 / 100;
  for (int k = 0; k < 2; ++k) {
    int h0 = (int)(((int64_t)step * per / 120 + (int64_t)k * per / 2) % per);
    for (int j = len - 1; j >= 0; --j) { /* tail first, head last */
      int x, y;
      sel_point(&b, t, ((h0 - j) % per + per) % per, &x, &y);
      uint32_t under = sel_tint(cmd->color, frame, x, &b, step);
      int f = j * 256 / len;            /* 0 at the head, 256 at the tail's end */
      f = f * f / 256;                  /* the tail fades faster near its end */
      uint32_t c = j < 3 ? head : sel_mix(tail, under, f);
      mp_ui__fill_rect(canvas, x, y, t, t, c);
    }
  }
}

static void paint_cmd(mp_ui__canvas *canvas, const mp_ui__cmd *cmd) {
  const mp_ui_rect b = cmd->box;
  if (cmd->selection && !cmd->picture.external) {
    paint_selection(canvas, cmd);
    return;
  }
  switch (cmd->type) {
  case MP_UI__CMD_FILL:
    if (!cmd->picture.external)
      mp_ui__fill_rect(canvas, b.x, b.y, b.w, b.h, cmd->color);
    break;
  case MP_UI__CMD_BORDER: {
    int l = cmd->border[0], r = cmd->border[1], t = cmd->border[2], bo = cmd->border[3];
    mp_ui__fill_rect(canvas, b.x, b.y, b.w, t, cmd->color);
    mp_ui__fill_rect(canvas, b.x, b.y + b.h - bo, b.w, bo, cmd->color);
    mp_ui__fill_rect(canvas, b.x, b.y + t, l, b.h - t - bo, cmd->color);
    mp_ui__fill_rect(canvas, b.x + b.w - r, b.y + t, r, b.h - t - bo, cmd->color);
    break;
  }
  case MP_UI__CMD_TEXT:
    if (cmd->text)
      mp_ui__face_draw(canvas, cmd->face, b.x, b.y, cmd->text, -1, cmd->scale, cmd->color);
    break;
  case MP_UI__CMD_ICON: {
    if (cmd->icons && draw_icon_source(canvas, cmd))
      break;
    int iw = 0, ih = 0, s = cmd->scale > 0 ? cmd->scale : 1;
    const uint32_t *rows = mp_ui__icon_mask(cmd->icon, &iw, &ih);
    if (cmd->fit && rows && iw > 0 && ih > 0) {
      draw_icon_fit(canvas, b, rows, iw, ih, cmd->color);
      break;
    }
    for (int row = 0; rows && row < ih; ++row) {
      uint32_t bits = rows[row];
      for (int x = 0; x < iw;) {
        if (!(bits >> x & 1u)) {
          ++x;
          continue;
        }
        int run = x;
        while (run < iw && (bits >> run & 1u))
          ++run;
        mp_ui__fill_rect(canvas, b.x + x * s, b.y + row * s, (run - x) * s, s, cmd->color);
        x = run;
      }
    }
    break;
  }
  case MP_UI__CMD_CANVAS: {
    mp_ui_painter painter = {canvas, b.x, b.y, cmd->scale > 0 ? cmd->scale : 1, cmd->color >> 24, cmd->theme};
    int s = painter.scale;
    cmd->canvas.paint(&painter, b.w / s, b.h / s, cmd->canvas.user);
    break;
  }
  case MP_UI__CMD_IMAGE:
    if (cmd->picture.external == 2) { /* a level picture: the host composes it under this level's UI */
      break;
    } else if (cmd->picture.external) {
      mp_ui__clear_rect(canvas, b.x, b.y, b.w, b.h);
    } else if (cmd->picture.on && (cmd->picture.mask || cmd->picture.fade[0] || cmd->picture.fade[1] ||
                                   cmd->picture.fade[2] || cmd->picture.fade[3])) {
      mp_ui__picture_shape shape = {cmd->picture.mask, cmd->picture.mask_left, cmd->picture.mask_inset,
                                    {cmd->picture.fade[0], cmd->picture.fade[1], cmd->picture.fade[2],
                                     cmd->picture.fade[3]}};
      mp_ui__blit_picture(canvas, b.x, b.y, b.w, b.h, cmd->image.pixels, cmd->image.width, cmd->image.height,
                          cmd->image.stride, cmd->fit, cmd->color >> 24, cmd->image.opaque != 0, &shape);
    } else {
      mp_ui__blit_image(canvas, b.x, b.y, b.w, b.h, cmd->image.pixels, cmd->image.width, cmd->image.height,
                        cmd->image.stride, cmd->fit, cmd->color >> 24, cmd->image.opaque != 0);
    }
    break;
  default:
    break;
  }
}

/* ---- Levels (2.8.0) ---- */

/* An opaque picture that covers its whole box: clearing a hole for it and composing it under the UI gives the same
 * pixels as drawing it. */
static bool picture_solid(const mp_ui__cmd *cmd) {
  const mp_ui_image *im = &cmd->image;
  if ((cmd->color >> 24) != 255 || cmd->picture.mask || cmd->picture.fade[0] || cmd->picture.fade[1] ||
      cmd->picture.fade[2] || cmd->picture.fade[3] || !im->pixels || !im->opaque || im->width <= 0 || im->height <= 0)
    return false;
  return cmd->fit != MP_UI_FIT_CONTAIN || (int64_t)im->width * cmd->box.h == (int64_t)im->height * cmd->box.w;
}

static bool draws_ui(const mp_ui__cmd *cmd) {
  if (rect_empty(cmd->clip) || cmd->picture.external == 2)
    return false;
  if (cmd->type == MP_UI__CMD_CANVAS)
    return true;
  return (cmd->color >> 24) != 0;
}

/* What the current level's UI draws so far. A plain fill with no UI of its level under it can be handed to the host
 * (lifted) when a picture lands on it, so a picture over its panel or row needs no level of its own. */
typedef struct level_under {
  mp_ui_rect rect;
  int cmd;   /* index of the command, -1 = several merged */
  bool lift; /* a fill that can be lifted */
} level_under;

void mp_ui__list_levels(const mp_ui *ui, mp_ui__list *list) {
  enum { UNDER = 64 };
  bool levels = (ui->external & MP_UI_EXTERNAL_LEVELS) != 0;
  level_under under[UNDER];
  int under_count = 0;
  list->level_count = 1;
  list->level_first[0] = 0;
  for (int i = 0; i < list->count; ++i) {
    mp_ui__cmd *cmd = &list->cmds[i];
    uint8_t was_external = cmd->picture.external, was_level = cmd->level;
    cmd->level = (uint8_t)(list->level_count - 1);
    if (cmd->type == MP_UI__CMD_FILL)
      cmd->picture.external = 0;
    if (cmd->type == MP_UI__CMD_IMAGE && cmd->picture.want) {
      /* UI of this level under it: lifted when all of it is liftable fills, else the picture needs a new level */
      bool covers = false, liftable = true;
      for (int k = 0; k < under_count; ++k)
        if (!rect_empty(mp_ui__rect_intersect(under[k].rect, cmd->clip))) {
          covers = true;
          liftable = liftable && under[k].lift;
        }
      if (covers && liftable && levels) {
        /* lift the fills under it, and the fills under those (drawn before them: all liftable, since a liftable fill
         * has only liftable fills of its level under it), so the host keeps their order; UI drawn after a lifted
         * fill stays in the level's UI, above it */
        bool marked[UNDER] = {false};
        for (int k = 0; k < under_count; ++k)
          marked[k] = !rect_empty(mp_ui__rect_intersect(under[k].rect, cmd->clip));
        for (bool grew = true; grew;) {
          grew = false;
          for (int k = 0; k < under_count; ++k)
            for (int j = 0; marked[k] && j < under_count; ++j)
              if (!marked[j] && under[j].lift && under[j].cmd < under[k].cmd &&
                  !rect_empty(mp_ui__rect_intersect(under[k].rect, under[j].rect)))
                marked[j] = grew = true;
        }
        int kept = 0;
        for (int k = 0; k < under_count; ++k) {
          if (!marked[k]) {
            under[kept++] = under[k];
            continue;
          }
          mp_ui__cmd *fill = &list->cmds[under[k].cmd];
          fill->picture.external = 2;
          fill->solid = fill->color | 0xff000000u;
          mp_ui__cmd_finish(fill);
        }
        under_count = kept;
        covers = false;
      }
      if (!levels) {
        cmd->picture.external = 1; /* a hole, as before 2.8.0 */
      } else if (!covers) {
        cmd->picture.external = 2;
      } else if (list->level_count < MP_UI_MAX_LEVELS) {
        list->level_first[list->level_count++] = i; /* UI under it: it starts a level above that UI */
        cmd->level = (uint8_t)(list->level_count - 1);
        cmd->picture.external = 2;
        under_count = 0;
      } else if (picture_solid(cmd) || !cmd->image.pixels) {
        cmd->picture.external = 1; /* out of levels: a hole is still exact for an opaque picture */
      } else {
        cmd->picture.external = 0; /* out of levels: drawn by the CPU */
      }
    } else if (cmd->type == MP_UI__CMD_IMAGE) {
      cmd->picture.external = 0;
    }
    if (levels && draws_ui(cmd)) {
      /* 2.21.0: a moving highlight is drawn by the UI, never lifted as a flat host fill */
      bool lift = cmd->type == MP_UI__CMD_FILL && !cmd->layer && !cmd->fade && !cmd->selection;
      for (int k = 0; k < under_count && lift; ++k)
        lift = under[k].lift || rect_empty(mp_ui__rect_intersect(under[k].rect, cmd->clip));
      if (under_count == UNDER) {
        for (int k = 1; k < UNDER; ++k)
          under[0].rect = mp_ui__rect_union(under[0].rect, under[k].rect);
        under[0].cmd = -1, under[0].lift = false;
        under_count = 1;
      }
      under[under_count++] = (level_under){cmd->clip, i, lift};
    }
    if (cmd->picture.external != was_external || cmd->level != was_level)
      mp_ui__cmd_finish(cmd);
  }
}

/* ---- Layer cache ---- */

static uint32_t local_hash(const mp_ui__cmd *cmd, int ox, int oy) {
  mp_ui__cmd t = *cmd;
  t.box.x -= ox, t.box.y -= oy, t.clip.x -= ox, t.clip.y -= oy;
  t.fade = 0;
  mp_ui__cmd_finish(&t);
  return t.hash;
}

void mp_ui__list_layers(mp_ui__list *list) {
  list->layer_count = 0;
  int last_found = -1;
  for (int i = 0; i < list->count; ++i) {
    mp_ui__cmd *cmd = &list->cmds[i];
    cmd->layer_index = -1;
    if (!cmd->layer)
      continue;
    int found = last_found >= 0 && list->layers[last_found].id == cmd->layer ? last_found : -1;
    for (int k = 0; k < list->layer_count && found < 0; ++k)
      if (list->layers[k].id == cmd->layer)
        found = k;
    if (found < 0) {
      if (list->layer_count == MP_UI__LIST_LAYERS)
        continue; /* painted directly */
      found = list->layer_count++;
      list->layers[found] = (mp_ui__list_layer){.id = cmd->layer, .first = i, .opacity = (uint8_t)(255 - cmd->fade)};
    }
    mp_ui__list_layer *l = &list->layers[found];
    l->last = i;
    l->count++;
    l->box = mp_ui__rect_union(l->box, cmd->clip);
    cmd->layer_index = (int16_t)found;
    last_found = found;
  }
  for (int k = 0; k < list->layer_count; ++k) {
    mp_ui__list_layer *l = &list->layers[k];
    l->contiguous = l->last - l->first + 1 == l->count;
    const mp_ui__cmd *first = &list->cmds[l->first];
    l->has_base = first->type == MP_UI__CMD_FILL && first->clip.x == l->box.x && first->clip.y == l->box.y &&
                  first->clip.w == l->box.w && first->clip.h == l->box.h;
    l->base = l->has_base ? first->color : 0;
    l->cbox = l->has_base ? (mp_ui_rect){0, 0, 0, 0} : l->box;
    if (l->has_base)
      for (int i = l->first + 1; i <= l->last; ++i)
        if (list->cmds[i].layer_index == k)
          l->cbox = mp_ui__rect_union(l->cbox, list->cmds[i].clip);
    uint32_t sig = mp_ui__hash_bytes(2166136261u, &l->cbox.w, sizeof(l->cbox.w));
    sig = mp_ui__hash_bytes(sig, &l->cbox.h, sizeof(l->cbox.h));
    for (int i = l->first; i <= l->last; ++i) {
      mp_ui__cmd *cmd = &list->cmds[i];
      if (cmd->layer_index != k)
        continue;
      cmd->local_hash = local_hash(cmd, l->cbox.x, l->cbox.y);
      sig = mp_ui__hash_bytes(sig, &cmd->key, sizeof(cmd->key));
      sig = mp_ui__hash_bytes(sig, &cmd->local_hash, sizeof(cmd->local_hash));
    }
    l->sig = sig;
  }
}

static void layer_release(mp_ui *ui, mp_ui__layer *e) {
  if (e->pixels)
    ui->layer_bytes -= (size_t)e->width * (size_t)e->height * sizeof(uint32_t);
  free(e->pixels);
  e->pixels = NULL;
  e->valid = false;
}

static void layer_drop(mp_ui *ui, mp_ui__layer *e) {
  layer_release(ui, e);
  free(e->entries);
  memset(e, 0, sizeof(*e));
}

void mp_ui__layers_free(mp_ui *ui) {
  for (int i = 0; i < MP_UI__LAYERS; ++i)
    layer_drop(ui, &ui->layers[i]);
}

static mp_ui__layer *layer_find(mp_ui *ui, uint32_t id) {
  for (int i = 0; i < MP_UI__LAYERS; ++i)
    if (ui->layers[i].id == id)
      return &ui->layers[i];
  return NULL;
}

/* After each step: how long each layer's content has stayed the same. A step without layout changed nothing. */
static void layers_step(mp_ui *ui, bool laid_out) {
  const mp_ui__list *list = &ui->lists[ui->current];
  for (int k = 0; k < list->layer_count; ++k) {
    const mp_ui__list_layer *l = &list->layers[k];
    mp_ui__layer *e = layer_find(ui, l->id);
    if (!e) {
      e = layer_find(ui, 0);
      if (!e)
        continue; /* painted directly */
      e->id = l->id;
      e->sig = l->sig;
      e->stable = 0;
    } else if (laid_out) {
      e->stable = e->sig == l->sig ? e->stable + 1 : 0;
      e->sig = l->sig;
    } else if (e->stable < UINT32_MAX) {
      e->stable++;
    }
    e->seen = ui->frame;
  }
  for (int i = 0; i < MP_UI__LAYERS; ++i)
    if (ui->layers[i].id && ui->layers[i].seen != ui->frame)
      layer_drop(ui, &ui->layers[i]); /* its element is gone */
}

/* Damage inside a layer buffer between what it holds and the list's commands (as mp_ui__diff, on local hashes). */
static void layer_diff(const mp_ui__layer *e, const mp_ui__list *list, const mp_ui__list_layer *l, int k,
                       mp_ui__damage *damage) {
  enum { BITS = 12, SIZE = 1 << BITS };
  static _Thread_local int32_t table[SIZE];
  static _Thread_local uint8_t matched[SIZE];
  int w = l->cbox.w, h = l->cbox.h;
  memset(damage, 0, sizeof(*damage));
  if (e->entry_count > SIZE / 2 || l->count > SIZE / 2) {
    damage_full(damage, w, h);
    return;
  }
  memset(table, 0xff, sizeof(table));
  memset(matched, 0, (size_t)e->entry_count);
  for (int i = 0; i < e->entry_count; ++i) {
    uint32_t slot = e->entries[i].key & (SIZE - 1);
    while (table[slot] >= 0)
      slot = (slot + 1) & (SIZE - 1);
    table[slot] = i;
  }
  for (int i = l->first; i <= l->last && !damage->full; ++i) {
    const mp_ui__cmd *cmd = &list->cmds[i];
    if (cmd->layer_index != k)
      continue;
    mp_ui_rect clip = {cmd->clip.x - l->cbox.x, cmd->clip.y - l->cbox.y, cmd->clip.w, cmd->clip.h};
    int32_t found = -1;
    for (uint32_t slot = cmd->key & (SIZE - 1); table[slot] >= 0; slot = (slot + 1) & (SIZE - 1)) {
      int32_t j = table[slot];
      if (e->entries[j].key == cmd->key && !matched[j]) {
        found = j;
        break;
      }
    }
    if (found < 0) {
      mp_ui__damage_add(damage, clip, w, h);
      continue;
    }
    matched[found] = 1;
    if (e->entries[found].hash != cmd->local_hash) {
      mp_ui__damage_add(damage, e->entries[found].clip, w, h);
      mp_ui__damage_add(damage, clip, w, h);
    }
  }
  for (int j = 0; j < e->entry_count && !damage->full; ++j)
    if (!matched[j])
      mp_ui__damage_add(damage, e->entries[j].clip, w, h);
}

static void paint_cmd(mp_ui__canvas *canvas, const mp_ui__cmd *cmd);

/* Makes the layer buffer hold layer k of the list, turned like the target. False when it cannot be kept. */
static bool layer_update(mp_ui *ui, mp_ui__layer *e, const mp_ui__list *list, int k, int orient,
                         mp_ui__canvas *out) {
  const mp_ui__list_layer *l = &list->layers[k];
  int w = l->cbox.w, h = l->cbox.h;
  bool turn = orient == MP_UI_ORIENT_90 || orient == MP_UI_ORIENT_270;
  size_t bytes = (size_t)w * (size_t)h * sizeof(uint32_t);
  if (e->pixels && (e->width != w || e->height != h || e->orient != orient))
    layer_release(ui, e);
  if (!e->pixels) {
    while (ui->layer_bytes + bytes > MP_UI__LAYER_BUDGET) { /* evict the least recently composed */
      mp_ui__layer *victim = NULL;
      for (int i = 0; i < MP_UI__LAYERS; ++i) {
        mp_ui__layer *c = &ui->layers[i];
        if (c != e && c->pixels && c->used != ui->frame && (!victim || c->used < victim->used))
          victim = c;
      }
      if (!victim)
        return false;
      layer_release(ui, victim);
    }
    e->pixels = malloc(bytes);
    if (!e->pixels)
      return false;
    ui->layer_bytes += bytes;
    e->width = w, e->height = h, e->orient = orient;
    e->valid = false;
  }
  mp_ui__canvas_wrap_oriented(out, e->pixels, turn ? h : w, turn ? w : h, 0, orient);
  out->alpha = 1;
  mp_ui__damage damage;
  if (e->valid) {
    layer_diff(e, list, l, k, &damage);
    /* Most of it changed: painting it directly is cheaper than painting it into the buffer and composing that.
     * The buffer is rebuilt once the content holds still again. */
    if (damage.full && e->stable < MP_UI__LAYER_STABLE && l->opacity == 255) {
      e->valid = false;
      return false;
    }
  } else {
    memset(&damage, 0, sizeof(damage));
    damage_full(&damage, w, h);
  }
  for (int r = 0; r < damage.count; ++r) {
    mp_ui_rect rect = damage.rects[r];
    mp_ui__canvas_clip(out, rect.x, rect.y, rect.w, rect.h);
    mp_ui__clear_rect(out, rect.x, rect.y, rect.w, rect.h);
    for (int i = l->first; i <= l->last; ++i) {
      if (list->cmds[i].layer_index != k)
        continue;
      mp_ui__cmd t = list->cmds[i];
      t.box.x -= l->cbox.x, t.box.y -= l->cbox.y, t.clip.x -= l->cbox.x, t.clip.y -= l->cbox.y;
      mp_ui_rect visible = mp_ui__rect_intersect(t.clip, rect);
      if (rect_empty(visible))
        continue;
      mp_ui__canvas_clip(out, visible.x, visible.y, visible.w, visible.h);
      paint_cmd(out, &t);
    }
  }
  if (damage.count > 0) {
    if (e->entry_capacity < l->count) {
      mp_ui__layer_entry *grown = realloc(e->entries, (size_t)l->count * sizeof(*grown));
      if (!grown) {
        e->valid = false;
        return false;
      }
      e->entries = grown;
      e->entry_capacity = l->count;
    }
    e->entry_count = 0;
    for (int i = l->first; i <= l->last; ++i) {
      const mp_ui__cmd *cmd = &list->cmds[i];
      if (cmd->layer_index == k)
        e->entries[e->entry_count++] =
            (mp_ui__layer_entry){cmd->key, cmd->local_hash,
                                 {cmd->clip.x - l->cbox.x, cmd->clip.y - l->cbox.y, cmd->clip.w, cmd->clip.h}};
    }
    ui->stats.layer_misses++;
  } else {
    ui->stats.layer_hits++;
  }
  e->valid = true;
  e->used = ui->frame;
  return true;
}

/* Draws a kept layer within visible: its base fill directly around cbox, the buffer inside it. */
static void compose_layer(mp_ui__canvas *canvas, const mp_ui__list_layer *l, const mp_ui__canvas *buffer,
                          mp_ui_rect visible) {
  mp_ui_rect inner = mp_ui__rect_intersect(visible, l->cbox);
  if (l->has_base) {
    uint32_t color = mp_ui__color_alpha(l->base, l->opacity);
    int x0 = visible.x, y0 = visible.y, x1 = visible.x + visible.w, y1 = visible.y + visible.h;
    mp_ui_rect parts[4];
    int n = 0;
    if (rect_empty(inner)) {
      parts[n++] = visible;
    } else {
      int ix0 = inner.x, iy0 = inner.y, ix1 = inner.x + inner.w, iy1 = inner.y + inner.h;
      parts[n++] = (mp_ui_rect){x0, y0, x1 - x0, iy0 - y0};   /* above */
      parts[n++] = (mp_ui_rect){x0, iy1, x1 - x0, y1 - iy1};  /* below */
      parts[n++] = (mp_ui_rect){x0, iy0, ix0 - x0, iy1 - iy0}; /* left */
      parts[n++] = (mp_ui_rect){ix1, iy0, x1 - ix1, iy1 - iy0}; /* right */
    }
    for (int i = 0; i < n; ++i)
      if (!rect_empty(parts[i])) {
        mp_ui__canvas_clip(canvas, parts[i].x, parts[i].y, parts[i].w, parts[i].h);
        mp_ui__fill_rect(canvas, parts[i].x, parts[i].y, parts[i].w, parts[i].h, color);
      }
  }
  if (!rect_empty(inner)) {
    mp_ui__canvas_clip(canvas, inner.x, inner.y, inner.w, inner.h);
    mp_ui__canvas_composite(canvas, buffer, l->cbox.x, l->cbox.y, inner.x, inner.y, inner.w, inner.h, l->opacity);
  }
}

/* ---- Oriented targets ---- */

static mp_ui_target read_target(const mp_ui_target *target) {
  mp_ui_target t;
  size_t n = target->size ? (target->size < sizeof(t) ? target->size : sizeof(t)) : sizeof(t);
  memset(&t, 0, sizeof(t));
  memcpy(&t, target, n);
  return t;
}

static bool turned(uint32_t orientation) { return orientation == MP_UI_ORIENT_90 || orientation == MP_UI_ORIENT_270; }

/* r in the UI's coordinates (w x h output) -> the buffer's. */
static mp_ui_rect orient_rect(uint32_t o, int w, int h, mp_ui_rect r) {
  switch (o) {
  case MP_UI_ORIENT_90:
    return (mp_ui_rect){h - r.y - r.h, r.x, r.h, r.w};
  case MP_UI_ORIENT_180:
    return (mp_ui_rect){w - r.x - r.w, h - r.y - r.h, r.w, r.h};
  case MP_UI_ORIENT_270:
    return (mp_ui_rect){r.y, w - r.x - r.w, r.h, r.w};
  default:
    return r;
  }
}

mp_ui_rect mp_ui_target_rect(const mp_ui_target *target, mp_ui_rect rect) {
  if (!target)
    return (mp_ui_rect){0, 0, 0, 0};
  mp_ui_target t = read_target(target);
  if (t.orientation > MP_UI_ORIENT_270 || t.width <= 0 || t.height <= 0)
    return (mp_ui_rect){0, 0, 0, 0};
  int w = turned(t.orientation) ? t.height : t.width, h = turned(t.orientation) ? t.width : t.height;
  return orient_rect(t.orientation, w, h, rect);
}

/* level < 0: the whole UI (mp_ui_render()); else one level's UI, transparent. */
static int render_target(mp_ui *ui, int level, const mp_ui_target *target, mp_ui_rect *out, int max_rects) {
  if (!ui || !target)
    return -1;
  mp_ui_target t = read_target(target);
  if (level >= 0)
    t.flags |= MP_UI_TARGET_TRANSPARENT;
  int out_w = ui->width * ui->scale, out_h = ui->height * ui->scale;
  int stride = t.stride ? t.stride : t.width;
  bool turn = turned(t.orientation);
  if (!t.pixels || t.orientation > MP_UI_ORIENT_270 || t.width != (turn ? out_h : out_w) ||
      t.height != (turn ? out_w : out_h) || stride < t.width)
    return -1;
  if (ui->frame == 0)
    return 0;
  uint64_t started = mp_ui__now_us();

  /* Union of the damage of the frames this buffer has missed. */
  mp_ui__damage region;
  memset(&region, 0, sizeof(region));
  uint32_t since = t.age <= ui->frame ? ui->frame - t.age : 0; /* the buffer lacks frames >= since */
  if (t.age == 0 || t.age > ui->frame || ui->history_lost > since) {
    damage_full(&region, out_w, out_h);
  } else {
    uint32_t kept = ui->history_count < MP_UI__HISTORY ? ui->history_count : MP_UI__HISTORY;
    for (uint32_t k = 0; k < kept && !region.full; ++k) {
      const mp_ui__damage *d = &ui->history[(ui->history_count - 1 - k) % MP_UI__HISTORY];
      if (d->frame < since)
        break;
      if (d->full)
        damage_full(&region, out_w, out_h);
      for (int i = 0; i < d->count && !region.full; ++i)
        mp_ui__damage_add(&region, d->rects[i], out_w, out_h);
    }
  }

  const mp_ui__list *list = &ui->lists[ui->current];
  mp_ui__canvas canvas;
  /* An oriented target is painted in place: each primitive writes its turned pixels. */
  mp_ui__canvas_wrap_oriented(&canvas, t.pixels, t.width, t.height, stride, (int)t.orientation);
  /* Layers composed in place of their commands: those that stayed the same for a few steps, and those fading. */
  mp_ui__canvas layers[MP_UI__LIST_LAYERS];
  bool composed[MP_UI__LIST_LAYERS] = {false};
  if (region.count > 0)
    for (int k = 0; k < list->layer_count; ++k) {
      const mp_ui__list_layer *l = &list->layers[k];
      if (level >= 0 && (list->cmds[l->first].level != level || list->cmds[l->last].level != level))
        continue; /* another level's, or split between levels: painted directly */
      mp_ui__layer *e = layer_find(ui, l->id);
      /* Composed when it fades, once it has stayed the same for a few steps, or while its buffer can be updated in
       * place (same size): then only what changed inside it is painted again. */
      bool kept = e && e->valid && e->width == l->cbox.w && e->height == l->cbox.h && e->orient == (int)t.orientation;
      if (!e || !l->contiguous || rect_empty(l->box) ||
          (l->opacity == 255 && e->stable < MP_UI__LAYER_STABLE && !kept))
        continue;
      composed[k] = rect_empty(l->cbox) || layer_update(ui, e, list, k, (int)t.orientation, &layers[k]);
    }
  uint32_t background = mp_ui__color(ui, MP_UI_C_BG);
  bool transparent = (t.flags & MP_UI_TARGET_TRANSPARENT) != 0;
  canvas.alpha = transparent;
  for (int r = 0; r < region.count; ++r) {
    mp_ui_rect rect = region.rects[r];
    mp_ui__canvas_clip(&canvas, rect.x, rect.y, rect.w, rect.h);
    if (transparent)
      mp_ui__clear_rect(&canvas, rect.x, rect.y, rect.w, rect.h);
    else
      mp_ui__fill_rect(&canvas, rect.x, rect.y, rect.w, rect.h, background | 0xff000000u);
    int first = 0, end = list->count;
    if (level >= 0) {
      first = level < list->level_count ? list->level_first[level] : list->count;
      end = level + 1 < list->level_count ? list->level_first[level + 1] : list->count;
    }
    for (int i = first; i < end; ++i) {
      const mp_ui__cmd *cmd = &list->cmds[i];
      if (cmd->layer_index >= 0 && composed[cmd->layer_index]) {
        const mp_ui__list_layer *l = &list->layers[cmd->layer_index];
        mp_ui_rect visible = mp_ui__rect_intersect(l->box, rect);
        if (i == l->first && !rect_empty(visible))
          compose_layer(&canvas, l, &layers[cmd->layer_index], visible);
        continue;
      }
      mp_ui_rect visible = mp_ui__rect_intersect(cmd->clip, rect);
      if (rect_empty(visible))
        continue;
      mp_ui__canvas_clip(&canvas, visible.x, visible.y, visible.w, visible.h);
      if (cmd->fade) { /* a layer painted directly: its opacity per command */
        mp_ui__cmd faded = *cmd;
        faded.color = mp_ui__color_alpha(cmd->color, (uint8_t)(255 - cmd->fade));
        paint_cmd(&canvas, &faded);
      } else {
        paint_cmd(&canvas, cmd);
      }
    }
    if (ui->hud && (level < 0 || level == list->level_count - 1)) {
      mp_ui_rect visible = mp_ui__rect_intersect(mp_ui__hud_rect(ui), rect);
      if (!rect_empty(visible)) {
        mp_ui__canvas_clip(&canvas, visible.x, visible.y, visible.w, visible.h);
        mp_ui__hud_paint(ui, &canvas);
      }
    }
  }
  uint64_t painted = 0;
  for (int r = 0; r < region.count; ++r)
    painted += (uint64_t)region.rects[r].w * (uint64_t)region.rects[r].h;
  ui->stats.painted_px = (uint32_t)painted;
  ui->stats.layer_bytes = (uint32_t)ui->layer_bytes;
  ui->stats.layers = 0;
  for (int i = 0; i < MP_UI__LAYERS; ++i)
    ui->stats.layers += ui->layers[i].pixels != NULL;
  ui->stats.render_us = (uint32_t)(mp_ui__now_us() - started);
  int written = 0;
  for (int r = 0; r < region.count && out && written < max_rects; ++r)
    out[written++] = region.rects[r];
  return out ? written : region.count;
}

int mp_ui_render(mp_ui *ui, const mp_ui_target *target, mp_ui_rect *out, int max_rects) {
  return render_target(ui, -1, target, out, max_rects);
}

int mp_ui_render_level(mp_ui *ui, int level, const mp_ui_target *target, mp_ui_rect *out, int max_rects) {
  if (!ui || level < 0 || level >= mp_ui_levels(ui))
    return -1;
  return render_target(ui, level, target, out, max_rects);
}

/* ---- Scrolling ---- */

mp_ui__scroll *mp_ui__scroll_state(mp_ui *ui, mp_ui_id id) {
  return mp_ui__state_get(ui, mp_ui__hash_bytes(id, "scroll", 6), sizeof(mp_ui__scroll), NULL);
}

static bool descends(const mp_ui *ui, int32_t node, int32_t ancestor) {
  for (int32_t i = ui->nodes[node].parent; i >= 0; i = ui->nodes[i].parent)
    if (i == ancestor)
      return true;
  return false;
}

/* After a layout: measures each scroll container's content and keeps the
 * focused element inside its viewport. True when an offset or extent changed
 * (lay out again). */
static bool scroll_fixup(mp_ui *ui) {
  bool changed = false;
  int32_t focused = mp_ui__find_node(ui, ui->focus_id);
  for (int32_t i = 0; i < ui->node_count; ++i) {
    const mp_ui__node *n = &ui->nodes[i];
    if (!n->style.scroll)
      continue;
    mp_ui__scroll *st = mp_ui__scroll_state(ui, n->id);
    mp_ui_rect box, child;
    if (!st || mp_layout__element_box(ui->layout, n->id, &box) != 0)
      continue;
    int pad[4];
    mp_ui__padding_px(ui, &n->style, pad);
    int top = box.y + pad[2], bottom = box.y + box.h - pad[3];
    int content = top;
    for (int32_t c = n->first; c >= 0; c = ui->nodes[c].next)
      if (mp_layout__element_box(ui->layout, ui->nodes[c].id, &child) == 0 && child.y + child.h + st->offset > content)
        content = child.y + child.h + st->offset;
    int max = content - bottom;
    if (max < 0)
      max = 0;
    int offset = st->offset;
    if (n->style.scroll == MP_UI_SCROLL_Y_START) {
      /* the child holding focus at the top, past the content's end if need be; eased over the base duration */
      int32_t holder = focused;
      while (holder >= 0 && ui->nodes[holder].parent != i)
        holder = ui->nodes[holder].parent;
      int target = st->target;
      /* focus outside the column (the Home rail) keeps where it was (2.0.0-pre.20; it went back to the top) */
      if (holder >= 0 && mp_layout__element_box(ui->layout, ui->nodes[holder].id, &child) == 0)
        target = child.y - top + st->offset;
      if (target < 0)
        target = 0;
      if (target != st->target) {
        st->from = st->offset;
        st->target = target;
        st->start_us = ui->now_us;
      }
      int ms = ui->reduced_motion ? 0 : mp_ui_theme_duration_ms(ui->theme, MP_UI_DUR_BASE);
      uint64_t span = (uint64_t)(ms > 0 ? ms : 0) * 1000u, gone = ui->now_us - st->start_us;
      if (!span || gone >= span || st->from == st->target) {
        offset = st->target;
      } else {
        float t = 1.0f - (float)gone / (float)span; /* ease out cubic */
        offset = st->target - (int)lroundf((float)(st->target - st->from) * t * t * t);
        ui->animating_paint = true;
      }
      if (max < st->target)
        max = st->target;
    } else if (focused >= 0 && descends(ui, focused, i) &&
               mp_layout__element_box(ui->layout, ui->focus_id, &child) == 0) {
      if (child.y < top)
        offset -= top - child.y;
      else if (child.y + child.h > bottom)
        offset += child.y + child.h - bottom;
    }
    if (offset > max)
      offset = max;
    if (offset < 0)
      offset = 0;
    if (offset != st->offset || max != st->max) {
      st->offset = offset;
      st->max = max;
      changed = true;
    }
  }
  return changed;
}

/* ---- Frame step ---- */

void mp_ui__watch_height(mp_ui *ui, mp_ui_id id, int h) {
  if (ui->watch_count < sizeof ui->watches / sizeof ui->watches[0]) {
    ui->watches[ui->watch_count].id = id;
    ui->watches[ui->watch_count].h = h;
    ui->watch_count++;
  }
}

/* 2.12.0: the height an element has room for. A parent that scrolls (or clips) on Y never compresses its children
 * (Clay), so an element that sizes itself from its own box, such as a list counting the rows that fit, would keep the
 * height of what it declared last even when the room shrinks (a hint appears above it): the box less the part of the
 * nearest Y-scrolling ancestor's content that runs past its viewport. -1 = no box. */
int mp_ui__room_height(mp_ui *ui, mp_ui_id id) {
  mp_ui_rect box;
  if (mp_layout__element_box(ui->layout, id, &box) != 0)
    return -1;
  /* while declaring, the element may not be declared yet: its ancestors are the elements open now */
  int32_t a = mp_ui__find_node(ui, id);
  if (a < 0)
    a = ui->open_depth ? ui->open_stack[ui->open_depth - 1] : -1;
  while (a >= 0 && !ui->nodes[a].style.scroll)
    a = ui->nodes[a].parent;
  const mp_ui__scroll *st = a >= 0 ? mp_ui__scroll_state(ui, ui->nodes[a].id) : NULL;
  if (!st || st->max <= 0)
    return box.h;
  return box.h > st->max ? box.h - st->max : 0; /* max: how far the content ran past the viewport (scroll_fixup) */
}

/* 2.11.0: a watched box the last layout gave another height (2.12.0: another room height) asks for a declaration
 * within this step. */
static void watch_check(mp_ui *ui) {
  for (unsigned i = 0; i < ui->watch_count; ++i) {
    if (mp_ui__room_height(ui, ui->watches[i].id) != ui->watches[i].h) {
      mp_ui__wake_at(ui, ui->now_us + 1);
      return;
    }
  }
}

void mp_ui__wake_at(mp_ui *ui, uint64_t at_us) {
  if (at_us && (!ui->wake_us || at_us < ui->wake_us))
    ui->wake_us = at_us;
}

static void run_declare(mp_ui *ui, mp_ui_declare_fn declare, void *user) {
  ui->wake_us = 0;
  for (int pass = 0; pass < 3; ++pass) {
    ui->node_count = 0;
    ui->frame_text_used = 0;
    ui->handler_count = 0;
    ui->open_depth = 0;
    ui->overflow_depth = 0;
    ui->error = 0;
    ui->last_id = 0;
    ui->last_node = -1;
    ui->declare_changed = false;
    ui->animating_declare = false;
    ui->ambient = false;
    ui->ambient_pictures = false;
    ui->watch_count = 0;
    ui->declaring = true;
    declare(ui, user);
    ui->declaring = false;
    if (ui->open_depth != 0 || ui->overflow_depth != 0)
      ui->error = EINVAL; /* unbalanced open/close; render what was declared */
    ui->declares++;
    bool focus_moved = mp_ui__focus_fixup(ui);
    ui->deliver_action = 0; /* an action is delivered on the first pass only */
    /* Something changed while declaring (an action was taken, focus moved):
     * declare again so every element sees the same state. */
    if (!ui->declare_changed && !focus_moved)
      break;
  }
  mp_ui__state_sweep(ui);
  mp_ui__backdrops_sweep(ui);
  ui->invalidated = false;
}

static void layout_and_diff(mp_ui *ui, mp_ui__damage *damage, uint64_t *layout_us, uint64_t *diff_us) {
  int out_w = ui->width * ui->scale, out_h = ui->height * ui->scale;
  uint64_t t0 = mp_ui__now_us();
  int next = 1 - ui->current;
  for (int k = 0; k < 3; ++k) {
    mp_ui__list_reset(&ui->lists[next]);
    ui->animating_paint = false;
    ui->ambient_selection = false; /* set again by the layout while a moving highlight is drawn */
    mp_layout__run(ui->layout, ui, &ui->lists[next]);
    if (!scroll_fixup(ui))
      break;
  }
  mp_ui__presence_exits(ui, &ui->lists[ui->current], &ui->lists[next]);
  mp_ui__list_levels(ui, &ui->lists[next]);
  mp_ui__list_layers(&ui->lists[next]);
  mp_ui__snapshot(ui);
  uint64_t t1 = mp_ui__now_us();
  if (ui->force_full) {
    damage_full(damage, out_w, out_h);
  } else {
    mp_ui__damage d;
    mp_ui__diff(&ui->lists[ui->current], &ui->lists[next], out_w, out_h, &d);
    if (d.full)
      damage_full(damage, out_w, out_h);
    for (int i = 0; i < d.count && !damage->full; ++i)
      mp_ui__damage_add(damage, d.rects[i], out_w, out_h);
  }
  ui->current = next;
  ui->force_full = false;
  *layout_us += t1 - t0;
  *diff_us += mp_ui__now_us() - t1;
  ui->stats.commands = (uint32_t)ui->lists[next].count;
}

int64_t mp_ui_step(mp_ui *ui, mp_ui_declare_fn declare, void *user, uint64_t now_us) {
  if (!ui)
    return MP_UI_IDLE;
  ui->now_us = now_us;
  if (!ui->first_us)
    ui->first_us = now_us ? now_us : 1;
  int out_w = ui->width * ui->scale, out_h = ui->height * ui->scale;
  int64_t next_due = MP_UI_IDLE;
  if ((ui->ambient || ui->ambient_selection) && now_us >= ui->ambient_next_us) /* an ambient frame is due: declare again */
    ui->invalidated = true;
  if (ui->wake_us && now_us >= ui->wake_us) { /* a timer a declaration asked for */
    ui->wake_us = 0;
    ui->invalidated = true;
  }
  mp_ui__repeat(ui, now_us, &next_due);
  /* This step's damage goes into the next history slot, which is kept only if the step changed something. */
  mp_ui__damage *damage = &ui->history[ui->history_count % MP_UI__HISTORY];
  mp_ui__damage replaced = *damage;
  memset(damage, 0, sizeof(*damage));
  bool declared = false, laid_out = false;
  uint64_t declare_us = 0, layout_us = 0, diff_us = 0;
  /* One round per queued action: each is routed against the tree that the
   * previous one produced. Without input, one round. */
  for (int round = 0; round <= (int)sizeof(ui->queue); ++round) {
    uint8_t action = 0;
    if (ui->queue_len > 0) {
      action = ui->queue[0];
      memmove(ui->queue, ui->queue + 1, (size_t)--ui->queue_len);
    } else if (round > 0) {
      break;
    }
    if (action)
      mp_ui__route(ui, action);
    bool need_declare = declare && (ui->invalidated || ui->animating_declare || action);
    if (need_declare) {
      uint64_t t0 = mp_ui__now_us();
      run_declare(ui, declare, user);
      declare_us += mp_ui__now_us() - t0;
      declared = true;
    }
    if ((need_declare || ui->animating_paint) && ui->declares > 0) {
      layout_and_diff(ui, damage, &layout_us, &diff_us);
      laid_out = true;
    }
  }
  /* 2.0.0-pre.23: a declaration that needs a box of the layout it just made (a shelf's width, an outside frame's
   * size on their first layout) asks to run again at once; do that within this step (twice at most), so the step
   * never returns a frame laid out without those boxes (a host that renders each step showed an empty shelf). */
  if (laid_out)
    watch_check(ui);
  for (int again = 0; again < 2 && declare && ui->wake_us && ui->wake_us <= now_us + 1; ++again) {
    ui->wake_us = 0;
    uint64_t t0 = mp_ui__now_us();
    run_declare(ui, declare, user);
    declare_us += mp_ui__now_us() - t0;
    declared = true;
    layout_and_diff(ui, damage, &layout_us, &diff_us);
    laid_out = true;
    watch_check(ui);
  }
  if (declared) {
    ui->stats.declare_us = (uint32_t)declare_us;
    ui->stats.declares = ui->declares;
    ui->stats.elements = (uint32_t)ui->node_count;
  }
  if (laid_out && ui->layout_check)
    mp_ui__layout_check_after(ui);
  if (laid_out) {
    ui->stats.layout_us = (uint32_t)layout_us;
    ui->stats.diff_us = (uint32_t)diff_us;
  }
  if (!declared && !laid_out)
    ui->stats.idle_steps++;
  /* The HUD repaints its corner only when it has new numbers to show (a step
   * that declared) or was just shown or hidden; idle steps stay without damage. */
  if ((ui->hud && declared) || ui->hud_dirty)
    mp_ui__damage_add(damage, mp_ui__hud_rect(ui), out_w, out_h);
  ui->hud_dirty = false;
  uint64_t px = 0;
  if (damage->full)
    px = (uint64_t)out_w * (uint64_t)out_h;
  else
    for (int i = 0; i < damage->count; ++i)
      px += (uint64_t)damage->rects[i].w * (uint64_t)damage->rects[i].h;
  ui->stats.damage_rects = damage->full ? 1u : (uint32_t)damage->count;
  ui->stats.damage_px = (uint32_t)px;
  if (damage->full || damage->count > 0) {
    if (ui->history_count >= MP_UI__HISTORY)
      ui->history_lost = replaced.frame + 1;
    damage->frame = ui->frame;
    ui->history_count++;
  } else {
    *damage = replaced;
  }
  layers_step(ui, laid_out);
  ui->frame++;
  ui->stats.frames = ui->frame;
  if (ui->wake_us > now_us && (int64_t)(ui->wake_us - now_us) < next_due)
    next_due = (int64_t)(ui->wake_us - now_us);
  if (ui->animating_paint || ui->animating_declare) {
    const int64_t frame_us = 33333; /* 30 fps while something moves */
    if (frame_us < next_due)
      next_due = frame_us;
  }
  if (ui->ambient || ui->ambient_pictures || ui->ambient_selection) { /* ambient: 30 fps, 10 fps after the idle time */
    if (now_us >= ui->ambient_next_us)
      ui->ambient_next_us = now_us + (uint64_t)mp_ui__ambient_frame_us(ui);
    int64_t due = (int64_t)(ui->ambient_next_us - now_us);
    if (due < next_due)
      next_due = due;
  }
  return next_due;
}

int mp_ui_painted_bounds(const mp_ui *ui, mp_ui_rect *out) {
  if (!ui || !out)
    return -1;
  mp_ui_rect u = {0, 0, 0, 0};
  const mp_ui__list *list = &ui->lists[ui->current];
  for (int i = 0; ui->frame > 0 && i < list->count; ++i)
    if (!rect_empty(list->cmds[i].clip))
      u = rect_empty(u) ? list->cmds[i].clip : mp_ui__rect_union(u, list->cmds[i].clip);
  *out = u;
  return 0;
}
