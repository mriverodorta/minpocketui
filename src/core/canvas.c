/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#include "canvas.h"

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
  return 0;
}

void mp_ui__canvas_free(mp_ui__canvas *canvas) {
  free(canvas->pixels);
  memset(canvas, 0, sizeof(*canvas));
}

void mp_ui__fill_rect(mp_ui__canvas *canvas, int x, int y, int w, int h, uint32_t argb) {
  int x0 = x < 0 ? 0 : x;
  int y0 = y < 0 ? 0 : y;
  int x1 = x + w > canvas->width ? canvas->width : x + w;
  int y1 = y + h > canvas->height ? canvas->height : y + h;
  for (int row = y0; row < y1; ++row) {
    uint32_t *line = canvas->pixels + (size_t)row * (size_t)canvas->stride;
    for (int col = x0; col < x1; ++col)
      line[col] = argb;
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
