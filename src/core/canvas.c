/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#include "canvas.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#if defined(__aarch64__) && defined(__ARM_NEON) /* vminvq_u32 is AArch64-only */
#include <arm_neon.h>
#define MP_UI__NEON 1
#endif

int mp_ui__canvas_init(mp_ui__canvas *canvas, int width, int height) {
  memset(canvas, 0, sizeof(*canvas));
  if (width <= 0 || height <= 0 || width > 16384 || height > 16384)
    return -1;
  canvas->pixels = calloc((size_t)width * (size_t)height, sizeof(uint32_t));
  if (!canvas->pixels)
    return -1;
  canvas->width = width;
  canvas->height = height;
  canvas->stride = width;
  canvas->owned = 1;
  mp_ui__canvas_clip(canvas, 0, 0, width, height);
  return 0;
}

void mp_ui__canvas_free(mp_ui__canvas *canvas) {
  if (canvas->owned)
    free(canvas->pixels);
  memset(canvas, 0, sizeof(*canvas));
}

void mp_ui__canvas_wrap(mp_ui__canvas *canvas, uint32_t *pixels, int width, int height, int stride) {
  memset(canvas, 0, sizeof(*canvas));
  canvas->pixels = pixels;
  canvas->width = width;
  canvas->height = height;
  canvas->stride = stride ? stride : width;
  mp_ui__canvas_clip(canvas, 0, 0, width, height);
}

void mp_ui__canvas_wrap_oriented(mp_ui__canvas *canvas, uint32_t *pixels, int phys_w, int phys_h, int stride,
                                 int orient) {
  bool turn = orient == 1 || orient == 3;
  mp_ui__canvas_wrap(canvas, pixels, turn ? phys_h : phys_w, turn ? phys_w : phys_h, stride ? stride : phys_w);
  canvas->orient = orient;
}

/* Index of logical pixel (x, y) in the buffer. */
static size_t at(const mp_ui__canvas *c, int x, int y) {
  size_t s = (size_t)c->stride;
  switch (c->orient) {
  case 1: /* 90: (H-1-y, x) */
    return (size_t)x * s + (size_t)(c->height - 1 - y);
  case 2: /* 180 */
    return (size_t)(c->height - 1 - y) * s + (size_t)(c->width - 1 - x);
  case 3: /* 270: (y, W-1-x) */
    return (size_t)(c->width - 1 - x) * s + (size_t)y;
  default:
    return (size_t)y * s + (size_t)x;
  }
}

void mp_ui__canvas_clip(mp_ui__canvas *canvas, int x, int y, int w, int h) {
  canvas->clip_x0 = x < 0 ? 0 : x;
  canvas->clip_y0 = y < 0 ? 0 : y;
  canvas->clip_x1 = x + w > canvas->width ? canvas->width : x + w;
  canvas->clip_y1 = y + h > canvas->height ? canvas->height : y + h;
}

/* Source over an opaque pixel: each channel is (s*a + d*(255-a) + 127) / 255, computed two channels at a time with
 * the exact identity (x + 127) / 255 == (y + (y >> 8) + 1) >> 8 for y = x + 127 <= 65152 (checked for every input). */
static inline uint32_t blend(uint32_t dst, uint32_t src) {
  uint32_t a = src >> 24, ia = 255 - a;
  uint32_t rb = (src & 0xff00ffu) * a + (dst & 0xff00ffu) * ia + 0x7f007fu;
  uint32_t g = ((src >> 8) & 0xffu) * a + ((dst >> 8) & 0xffu) * ia + 0x7fu;
  rb = ((rb + ((rb >> 8) & 0xff00ffu) + 0x10001u) >> 8) & 0xff00ffu;
  g = ((g + (g >> 8) + 1u) >> 8) & 0xffu;
  return 0xff000000u | rb | (g << 8);
}

/* Source over a pixel that may be transparent (layer buffers keep straight alpha). Over an opaque pixel this is
 * blend(); over a transparent one the source is stored as it is, so compositing it later gives the same result. */
static uint32_t blend_over(uint32_t dst, uint32_t src) {
  uint32_t da = dst >> 24, a = src >> 24;
  if (da == 255)
    return blend(dst, src);
  if (da == 0)
    return src;
  uint32_t ia = 255 - a, out255 = a * 255 + da * ia; /* alpha times 255 */
  uint32_t out = 0;
  for (int shift = 0; shift < 24; shift += 8) {
    uint32_t c = (((src >> shift) & 0xffu) * a * 255 + ((dst >> shift) & 0xffu) * da * ia + out255 / 2) / out255;
    out |= (c > 255 ? 255 : c) << shift;
  }
  return out | ((out255 + 127) / 255) << 24;
}

static inline uint32_t paint_px(const mp_ui__canvas *canvas, uint32_t dst, uint32_t src) {
  return canvas->alpha ? blend_over(dst, src) : blend(dst, src);
}

/* blend() of one colour over n opaque pixels, with the source terms computed once. The NEON path does 4 pixels per
 * step with the same arithmetic (exact, so both paths give identical pixels). */
static void blend_span(uint32_t *line, int n, uint32_t argb) {
  uint32_t alpha = argb >> 24, ia = 255 - alpha;
  int i = 0;
#ifdef MP_UI__NEON
  uint8x16_t src = vreinterpretq_u8_u32(vdupq_n_u32(argb));
  uint16x8_t sterm = vaddq_u16(vmull_u8(vget_low_u8(src), vdup_n_u8((uint8_t)alpha)), vdupq_n_u16(127));
  uint8x8_t via = vdup_n_u8((uint8_t)ia);
  uint16x8_t one = vdupq_n_u16(1);
  uint32x4_t opaque = vdupq_n_u32(0xff000000u);
  for (; i + 4 <= n; i += 4) {
    uint8x16_t d = vreinterpretq_u8_u32(vld1q_u32(line + i));
    uint16x8_t lo = vmlal_u8(sterm, vget_low_u8(d), via), hi = vmlal_u8(sterm, vget_high_u8(d), via); /* x + 127 */
    lo = vsraq_n_u16(lo, lo, 8), hi = vsraq_n_u16(hi, hi, 8);
    uint8x16_t r = vcombine_u8(vshrn_n_u16(vaddq_u16(lo, one), 8), vshrn_n_u16(vaddq_u16(hi, one), 8));
    vst1q_u32(line + i, vorrq_u32(vreinterpretq_u32_u8(r), opaque));
  }
#endif
  uint32_t srb = (argb & 0xff00ffu) * alpha + 0x7f007fu, sg = ((argb >> 8) & 0xffu) * alpha + 0x7fu;
  for (; i < n; ++i) {
    uint32_t d = line[i];
    uint32_t rb = (d & 0xff00ffu) * ia + srb, g = ((d >> 8) & 0xffu) * ia + sg;
    rb = ((rb + ((rb >> 8) & 0xff00ffu) + 0x10001u) >> 8) & 0xff00ffu;
    g = ((g + (g >> 8) + 1u) >> 8) & 0xffu;
    line[i] = 0xff000000u | rb | (g << 8);
  }
}

/* blend() of n source pixels, each at alpha a (their own alpha ignored), over n opaque pixels. Exact, as above. */
static void blend_var(uint32_t *line, const uint32_t *src, int n, uint32_t a) {
  int i = 0;
#ifdef MP_UI__NEON
  uint32_t ia = 255 - a;
  uint8x8_t va = vdup_n_u8((uint8_t)a), via = vdup_n_u8((uint8_t)ia);
  uint16x8_t bias = vdupq_n_u16(127), one = vdupq_n_u16(1);
  uint32x4_t opaque = vdupq_n_u32(0xff000000u);
  for (; i + 4 <= n; i += 4) {
    uint8x16_t d = vreinterpretq_u8_u32(vld1q_u32(line + i)), sp = vreinterpretq_u8_u32(vld1q_u32(src + i));
    uint16x8_t lo = vmlal_u8(vmlal_u8(bias, vget_low_u8(sp), va), vget_low_u8(d), via);
    uint16x8_t hi = vmlal_u8(vmlal_u8(bias, vget_high_u8(sp), va), vget_high_u8(d), via);
    lo = vsraq_n_u16(lo, lo, 8), hi = vsraq_n_u16(hi, hi, 8);
    uint8x16_t r = vcombine_u8(vshrn_n_u16(vaddq_u16(lo, one), 8), vshrn_n_u16(vaddq_u16(hi, one), 8));
    vst1q_u32(line + i, vorrq_u32(vreinterpretq_u32_u8(r), opaque));
  }
#endif
  for (; i < n; ++i)
    line[i] = blend(line[i], (src[i] & 0x00ffffffu) | a << 24);
}

/* Length of the run of pixels from s[i] on whose alpha is 255 (opaque) or, with want_opaque false, whose alpha is
 * the same as s[i]'s. */
static int run_end(const uint32_t *s, int i, int n, bool want_opaque) {
  uint32_t alpha = want_opaque ? 0xff000000u : s[i] & 0xff000000u;
  int k = i + 1;
#ifdef MP_UI__NEON
  uint32x4_t mask = vdupq_n_u32(0xff000000u), want = vdupq_n_u32(alpha);
  while (k + 4 <= n && vminvq_u32(vceqq_u32(vandq_u32(vld1q_u32(s + k), mask), want)))
    k += 4;
#endif
  while (k < n && (s[k] & 0xff000000u) == alpha)
    ++k;
  return k;
}

/* The physical rectangle of the logical [x0,x1) x [y0,y1) in the buffer. */
static void turn_rect(const mp_ui__canvas *canvas, int *x0, int *y0, int *x1, int *y1) {
  int W = canvas->width, H = canvas->height, t;
  switch (canvas->orient) {
  case 1:
    t = *x0, *x0 = H - *y1, *y1 = *x1, *x1 = H - *y0, *y0 = t;
    break;
  case 2:
    t = *x0, *x0 = W - *x1, *x1 = W - t, t = *y0, *y0 = H - *y1, *y1 = H - t;
    break;
  case 3:
    t = *x0, *x0 = *y0, *y0 = W - *x1, *x1 = *y1, *y1 = W - t;
    break;
  default:
    break;
  }
}

void mp_ui__fill_rect(mp_ui__canvas *canvas, int x, int y, int w, int h, uint32_t argb) {
  int x0 = x < canvas->clip_x0 ? canvas->clip_x0 : x;
  int y0 = y < canvas->clip_y0 ? canvas->clip_y0 : y;
  int x1 = x + w > canvas->clip_x1 ? canvas->clip_x1 : x + w;
  int y1 = y + h > canvas->clip_y1 ? canvas->clip_y1 : y + h;
  uint32_t alpha = argb >> 24;
  if (alpha == 0 || x0 >= x1 || y0 >= y1)
    return;
  turn_rect(canvas, &x0, &y0, &x1, &y1); /* the same fill, of the turned rectangle */
  for (int row = y0; row < y1; ++row) {
    uint32_t *line = canvas->pixels + (size_t)row * (size_t)canvas->stride;
    if (alpha == 255) {
      for (int col = x0; col < x1; ++col)
        line[col] = argb;
    } else if (canvas->alpha) {
      for (int col = x0; col < x1; ++col)
        line[col] = blend_over(line[col], argb);
    } else {
      blend_span(line + x0, x1 - x0, argb);
    }
  }
}

void mp_ui__clear_rect(mp_ui__canvas *canvas, int x, int y, int w, int h) {
  int x0 = x < canvas->clip_x0 ? canvas->clip_x0 : x, y0 = y < canvas->clip_y0 ? canvas->clip_y0 : y;
  int x1 = x + w > canvas->clip_x1 ? canvas->clip_x1 : x + w, y1 = y + h > canvas->clip_y1 ? canvas->clip_y1 : y + h;
  if (x0 >= x1 || y0 >= y1)
    return;
  turn_rect(canvas, &x0, &y0, &x1, &y1);
  for (int row = y0; row < y1; ++row)
    memset(canvas->pixels + (size_t)row * (size_t)canvas->stride + x0, 0, (size_t)(x1 - x0) * sizeof(uint32_t));
}

void mp_ui__canvas_composite(mp_ui__canvas *canvas, const mp_ui__canvas *layer, int ox, int oy, int x, int y, int w,
                             int h, unsigned opacity) {
  /* Logical rectangle, clipped to the target's clip and to the layer placed at (ox, oy). */
  int x0 = x > canvas->clip_x0 ? x : canvas->clip_x0, y0 = y > canvas->clip_y0 ? y : canvas->clip_y0;
  int x1 = x + w < canvas->clip_x1 ? x + w : canvas->clip_x1, y1 = y + h < canvas->clip_y1 ? y + h : canvas->clip_y1;
  if (ox > x0)
    x0 = ox;
  if (oy > y0)
    y0 = oy;
  if (ox + layer->width < x1)
    x1 = ox + layer->width;
  if (oy + layer->height < y1)
    y1 = oy + layer->height;
  if (x0 >= x1 || y0 >= y1 || opacity == 0 || canvas->orient != layer->orient)
    return;
  /* Both buffers are turned the same way, so the two physical rectangles are translates of each other. */
  int lx0 = x0 - ox, ly0 = y0 - oy, lx1 = x1 - ox, ly1 = y1 - oy;
  turn_rect(canvas, &x0, &y0, &x1, &y1);
  turn_rect(layer, &lx0, &ly0, &lx1, &ly1);
  /* Layer alpha times opacity, and the blend terms of the last source pixel: a uniform run (a scrim, a panel) costs
   * what a fill costs. */
  uint8_t scaled[256];
  for (unsigned a = 0; a < 256; ++a)
    scaled[a] = (uint8_t)(opacity >= 255 ? a : (a * opacity + 127) / 255);
  for (int row = 0; row < y1 - y0; ++row) {
    uint32_t *d = canvas->pixels + (size_t)(y0 + row) * (size_t)canvas->stride + x0;
    const uint32_t *s = layer->pixels + (size_t)(ly0 + row) * (size_t)layer->stride + lx0;
    int n = x1 - x0;
    for (int col = 0; col < n;) {
      uint32_t p = s[col], a = scaled[p >> 24];
      int run;
      if (a == 255) { /* opaque at full opacity: copy the whole opaque run */
        run = run_end(s, col, n, true);
        memcpy(d + col, s + col, (size_t)(run - col) * sizeof(uint32_t));
      } else if (a == 0) { /* transparent (or faded out): skip the run of this alpha */
        run = run_end(s, col, n, false);
      } else { /* translucent: blend the run of pixels that share one alpha at once */
        run = run_end(s, col, n, false);
        if (canvas->alpha)
          for (int k = col; k < run; ++k)
            d[k] = blend_over(d[k], (s[k] & 0x00ffffffu) | a << 24);
        else
          blend_var(d + col, s + col, run - col, a);
      }
      col = run;
    }
  }
}

/* An image pixel at partial opacity: its alpha scaled, rounded like mp_ui__color_alpha(). */
static inline uint32_t fade_px(uint32_t p, uint32_t opacity) {
  return (p & 0x00ffffffu) | ((((p >> 24) * opacity + 127) / 255) << 24);
}

/* The source column of each destination column x0..x1-1: (col - ox) * img_w / dw, worked out once per blit instead
 * of once per pixel (2.0.0-pre.24). NULL when the span is wider than the table: then each pixel divides. */
enum { SOURCE_COLUMNS = 4096 };
static const int32_t *source_columns(int x0, int x1, int64_t ox, int img_w, int64_t dw) {
  static _Thread_local int32_t columns[SOURCE_COLUMNS];
  if (x1 - x0 > SOURCE_COLUMNS)
    return NULL;
  for (int col = x0; col < x1; ++col)
    columns[col - x0] = (int32_t)((col - ox) * img_w / dw);
  return columns;
}

void mp_ui__blit_image(mp_ui__canvas *canvas, int x, int y, int w, int h, const uint32_t *pixels, int img_w,
                       int img_h, int img_stride, int fit, uint32_t opacity, bool opaque) {
  if (!pixels || img_w <= 0 || img_h <= 0 || w <= 0 || h <= 0 || !opacity)
    return;
  /* Destination rectangle of the whole image, in canvas pixels. */
  int64_t dw = w, dh = h;
  if (fit == 1 || fit == 2) {
    bool wide = (int64_t)img_w * h > (int64_t)img_h * w; /* image wider than box */
    if ((fit == 1) == wide) {
      dw = w;
      dh = (int64_t)img_h * w / img_w;
    } else {
      dh = h;
      dw = (int64_t)img_w * h / img_h;
    }
    if (dw < 1)
      dw = 1;
    if (dh < 1)
      dh = 1;
  }
  uint32_t force = opaque ? 0xff000000u : 0;
  int64_t ox = x + (w - dw) / 2, oy = y + (h - dh) / 2;
  int x0 = x > canvas->clip_x0 ? x : canvas->clip_x0;
  int y0 = y > canvas->clip_y0 ? y : canvas->clip_y0;
  int x1 = x + w < canvas->clip_x1 ? x + w : canvas->clip_x1;
  int y1 = y + h < canvas->clip_y1 ? y + h : canvas->clip_y1;
  if (ox > x0)
    x0 = (int)ox;
  if (oy > y0)
    y0 = (int)oy;
  if (ox + dw < x1)
    x1 = (int)(ox + dw);
  if (oy + dh < y1)
    y1 = (int)(oy + dh);
  if (x0 >= x1 || y0 >= y1)
    return;
  const int32_t *sx = source_columns(x0, x1, ox, img_w, dw);
#define SOURCE_X(col) (sx ? sx[(col) - x0] : (int64_t)((col) - ox) * img_w / dw)
  for (int row = y0; row < y1; ++row) {
    int64_t sy = (row - oy) * img_h / dh;
    const uint32_t *src = pixels + (size_t)sy * (size_t)img_stride;
    if (canvas->orient) {
      for (int col = x0; col < x1; ++col) {
        uint32_t p = src[SOURCE_X(col)] | force, *d = canvas->pixels + at(canvas, col, row);
        if (opacity < 255)
          p = fade_px(p, opacity);
        uint32_t a = p >> 24;
        *d = a == 255 ? p : (a == 0 ? *d : paint_px(canvas, *d, p));
      }
      continue;
    }
    uint32_t *line = canvas->pixels + (size_t)row * (size_t)canvas->stride;
    for (int col = x0; col < x1; ++col) {
      uint32_t p = src[SOURCE_X(col)] | force;
      if (opacity < 255)
        p = fade_px(p, opacity);
      uint32_t a = p >> 24;
      line[col] = a == 255 ? p : (a == 0 ? line[col] : paint_px(canvas, line[col], p));
    }
  }
}

/* ---- Pictures (2.0.0-pre.15) ---- */

/* (delta / radius)^2 in Q16, saturated at 4. The curved mask is v1 Home's (native/asset-cache.c). */
static uint32_t square_ratio(int64_t delta, int64_t radius) {
  if (radius <= 0)
    return 262144;
  int64_t q = delta * 65536 / radius;
  if (q > 131072 || q < -131072)
    return 262144;
  return (uint32_t)((q * q) >> 16);
}

/* 3t^2 - 2t^3 in Q16. */
static uint32_t smooth_q16(uint32_t t) {
  if (t >= 65536)
    return 65536;
  return (uint32_t)(((((uint64_t)t * t) >> 16) * (196608u - 2 * t)) >> 16);
}

/* The linear edge fade at distance d (pixels from the edge) over n pixels, Q16. */
static uint32_t edge_q16(int d, int n) {
  if (n <= 0 || d >= n)
    return 65536;
  return (uint32_t)(((int64_t)d * 2 + 1) * 32768 / n);
}

typedef struct axis_term {
  uint32_t edge, q; /* edge fades of the two sides, and the mask's square ratio along the axis */
} axis_term;

static axis_term x_term(const mp_ui__picture_shape *shape, int w, int px) {
  int left = w * shape->fade[0] / 100, right = w * shape->fade[1] / 100;
  axis_term t = {(uint32_t)(((uint64_t)edge_q16(px, left) * edge_q16(w - 1 - px, right)) >> 16), 0};
  if (shape->mask)
    t.q = square_ratio((int64_t)w - px, (int64_t)w * (100 - shape->mask_left) / 100);
  return t;
}

static axis_term y_term(const mp_ui__picture_shape *shape, int h, int py) {
  int top = h * shape->fade[2] / 100, bottom = h * shape->fade[3] / 100;
  axis_term t = {(uint32_t)(((uint64_t)edge_q16(py, top) * edge_q16(h - 1 - py, bottom)) >> 16), 0};
  if (shape->mask)
    t.q = square_ratio((int64_t)py - h / 2, (int64_t)h * (50 - shape->mask_inset) / 100);
  return t;
}

static uint32_t combine(const mp_ui__picture_shape *shape, axis_term a, axis_term b) {
  uint32_t f = (uint32_t)(((uint64_t)a.edge * b.edge) >> 16);
  if (shape->mask) {
    uint32_t q = a.q + b.q;
    f = q >= 65536 ? 0 : (uint32_t)(((uint64_t)f * smooth_q16(65536 - q)) >> 16);
  }
  return f;
}

uint32_t mp_ui__picture_factor(const mp_ui__picture_shape *shape, int w, int h, int px, int py) {
  if (!shape || w <= 0 || h <= 0)
    return 65536;
  return combine(shape, x_term(shape, w, px), y_term(shape, h, py));
}

void mp_ui__blit_picture(mp_ui__canvas *canvas, int x, int y, int w, int h, const uint32_t *pixels, int img_w,
                         int img_h, int img_stride, int fit, uint32_t opacity, bool opaque,
                         const mp_ui__picture_shape *shape) {
  if (!pixels || img_w <= 0 || img_h <= 0 || w <= 0 || h <= 0 || !opacity)
    return;
  static const uint8_t bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  enum { COLUMNS = 4096 };
  static _Thread_local axis_term columns[COLUMNS];
  int64_t dw = w, dh = h;
  if (fit == 1 || fit == 2) {
    bool wide = (int64_t)img_w * h > (int64_t)img_h * w;
    if ((fit == 1) == wide) {
      dw = w;
      dh = (int64_t)img_h * w / img_w;
    } else {
      dh = h;
      dw = (int64_t)img_w * h / img_h;
    }
    if (dw < 1)
      dw = 1;
    if (dh < 1)
      dh = 1;
  }
  uint32_t force = opaque ? 0xff000000u : 0;
  int64_t ox = x + (w - dw) / 2, oy = y + (h - dh) / 2;
  int x0 = x > canvas->clip_x0 ? x : canvas->clip_x0, y0 = y > canvas->clip_y0 ? y : canvas->clip_y0;
  int x1 = x + w < canvas->clip_x1 ? x + w : canvas->clip_x1, y1 = y + h < canvas->clip_y1 ? y + h : canvas->clip_y1;
  if (ox > x0)
    x0 = (int)ox;
  if (oy > y0)
    y0 = (int)oy;
  if (ox + dw < x1)
    x1 = (int)(ox + dw);
  if (oy + dh < y1)
    y1 = (int)(oy + dh);
  if (x0 >= x1 || y0 >= y1)
    return;
  bool table = x1 - x0 <= COLUMNS;
  if (table)
    for (int col = x0; col < x1; ++col)
      columns[col - x0] = x_term(shape, w, col - x);
  const int32_t *sx = source_columns(x0, x1, ox, img_w, dw);
  for (int row = y0; row < y1; ++row) {
    const uint32_t *src = pixels + (size_t)((row - oy) * img_h / dh) * (size_t)img_stride;
    axis_term ty = y_term(shape, h, row - y);
    uint32_t *line = canvas->orient ? NULL : canvas->pixels + (size_t)row * (size_t)canvas->stride;
    for (int col = x0; col < x1; ++col) {
      uint32_t f = combine(shape, table ? columns[col - x0] : x_term(shape, w, col - x), ty);
      /* opacity * f in 8.16; the fraction decides, against the dither threshold, whether to round up */
      uint32_t value = (uint32_t)(((uint64_t)f * opacity)), a8 = value >> 16;
      if (a8 < 255 && (value & 65535u) > (uint32_t)bayer[row & 3][col & 3] * 4096u + 2048u)
        ++a8;
      if (!a8)
        continue;
      uint32_t p = src[SOURCE_X(col)] | force;
      if (a8 < 255)
        p = fade_px(p, a8);
      uint32_t a = p >> 24;
      uint32_t *d = line ? line + col : canvas->pixels + at(canvas, col, row);
      *d = a == 255 ? p : (a == 0 ? *d : paint_px(canvas, *d, p));
    }
  }
}

#undef SOURCE_X

void mp_ui__stroke_rect(mp_ui__canvas *canvas, int x, int y, int w, int h, int width, uint32_t argb) {
  if (width <= 0)
    return;
  mp_ui__fill_rect(canvas, x, y, w, width, argb);
  mp_ui__fill_rect(canvas, x, y + h - width, w, width, argb);
  mp_ui__fill_rect(canvas, x, y + width, width, h - 2 * width, argb);
  mp_ui__fill_rect(canvas, x + w - width, y + width, width, h - 2 * width, argb);
}

void mp_ui__fill_coverage(mp_ui__canvas *canvas, int x, int y, int w, int h, const uint8_t *coverage, int stride,
                          uint32_t argb) {
  uint32_t alpha = argb >> 24, rgb = argb & 0xffffffu;
  if (!coverage || alpha == 0 || w <= 0 || h <= 0)
    return;
  int x0 = x < canvas->clip_x0 ? canvas->clip_x0 : x;
  int y0 = y < canvas->clip_y0 ? canvas->clip_y0 : y;
  int x1 = x + w > canvas->clip_x1 ? canvas->clip_x1 : x + w;
  int y1 = y + h > canvas->clip_y1 ? canvas->clip_y1 : y + h;
  for (int py = y0; py < y1; ++py) {
    const uint8_t *src = coverage + (size_t)(py - y) * (size_t)stride - x;
    for (int px = x0; px < x1; ++px) {
      uint32_t a = src[px];
      if (!a)
        continue;
      a = (a * alpha + 127) / 255;
      uint32_t *dst = canvas->pixels + at(canvas, px, py);
      *dst = a == 255 && !canvas->alpha ? (0xff000000u | rgb) : paint_px(canvas, *dst, (a << 24) | rgb);
    }
  }
}
