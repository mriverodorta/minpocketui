/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#include "canvas.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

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

static uint32_t blend(uint32_t dst, uint32_t src) {
  uint32_t a = src >> 24, ia = 255 - a;
  uint32_t r = (((src >> 16) & 0xff) * a + ((dst >> 16) & 0xff) * ia + 127) / 255;
  uint32_t g = (((src >> 8) & 0xff) * a + ((dst >> 8) & 0xff) * ia + 127) / 255;
  uint32_t b = ((src & 0xff) * a + (dst & 0xff) * ia + 127) / 255;
  return 0xff000000u | (r << 16) | (g << 8) | b;
}

void mp_ui__fill_rect(mp_ui__canvas *canvas, int x, int y, int w, int h, uint32_t argb) {
  int x0 = x < canvas->clip_x0 ? canvas->clip_x0 : x;
  int y0 = y < canvas->clip_y0 ? canvas->clip_y0 : y;
  int x1 = x + w > canvas->clip_x1 ? canvas->clip_x1 : x + w;
  int y1 = y + h > canvas->clip_y1 ? canvas->clip_y1 : y + h;
  uint32_t alpha = argb >> 24;
  if (alpha == 0 || x0 >= x1 || y0 >= y1)
    return;
  if (canvas->orient) { /* the same fill, of the turned rectangle */
    int W = canvas->width, H = canvas->height, t;
    switch (canvas->orient) {
    case 1:
      t = x0, x0 = H - y1, y1 = x1, x1 = H - y0, y0 = t;
      break;
    case 2:
      t = x0, x0 = W - x1, x1 = W - t, t = y0, y0 = H - y1, y1 = H - t;
      break;
    default:
      t = x0, x0 = y0, y0 = W - x1, x1 = y1, y1 = W - t;
      break;
    }
  }
  for (int row = y0; row < y1; ++row) {
    uint32_t *line = canvas->pixels + (size_t)row * (size_t)canvas->stride;
    if (alpha == 255) {
      for (int col = x0; col < x1; ++col)
        line[col] = argb;
    } else {
      for (int col = x0; col < x1; ++col)
        line[col] = blend(line[col], argb);
    }
  }
}

void mp_ui__blit_image(mp_ui__canvas *canvas, int x, int y, int w, int h, const uint32_t *pixels, int img_w,
                       int img_h, int img_stride, int fit) {
  if (!pixels || img_w <= 0 || img_h <= 0 || w <= 0 || h <= 0)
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
  for (int row = y0; row < y1; ++row) {
    int64_t sy = (row - oy) * img_h / dh;
    const uint32_t *src = pixels + (size_t)sy * (size_t)img_stride;
    if (canvas->orient) {
      for (int col = x0; col < x1; ++col) {
        uint32_t p = src[(col - ox) * img_w / dw], *d = canvas->pixels + at(canvas, col, row);
        uint32_t a = p >> 24;
        *d = a == 255 ? p : (a == 0 ? *d : blend(*d, p));
      }
      continue;
    }
    uint32_t *line = canvas->pixels + (size_t)row * (size_t)canvas->stride;
    for (int col = x0; col < x1; ++col) {
      uint32_t p = src[(col - ox) * img_w / dw];
      uint32_t a = p >> 24;
      line[col] = a == 255 ? p : (a == 0 ? line[col] : blend(line[col], p));
    }
  }
}

void mp_ui__stroke_rect(mp_ui__canvas *canvas, int x, int y, int w, int h, int width, uint32_t argb) {
  if (width <= 0)
    return;
  mp_ui__fill_rect(canvas, x, y, w, width, argb);
  mp_ui__fill_rect(canvas, x, y + h - width, w, width, argb);
  mp_ui__fill_rect(canvas, x, y + width, width, h - 2 * width, argb);
  mp_ui__fill_rect(canvas, x + w - width, y + width, width, h - 2 * width, argb);
}
