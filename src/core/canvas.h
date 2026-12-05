/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Internal software canvas: ARGB8888 pixels, integer geometry, Monogram text.
 * Not part of the public API; the names use the internal mp_ui__ prefix. */
#ifndef MP_UI_INTERNAL_CANVAS_H
#define MP_UI_INTERNAL_CANVAS_H

#include <stddef.h>
#include <stdint.h>

typedef struct mp_ui__canvas {
  uint32_t *pixels; /* 0xAARRGGBB, row-major */
  int width;
  int height;
  int stride; /* in pixels */
} mp_ui__canvas;

/* Allocates width*height pixels cleared to 0. Returns 0 on success. */
int mp_ui__canvas_init(mp_ui__canvas *canvas, int width, int height);
void mp_ui__canvas_free(mp_ui__canvas *canvas);

/* Opaque fill, clipped to the canvas. */
void mp_ui__fill_rect(mp_ui__canvas *canvas, int x, int y, int w, int h, uint32_t argb);
/* Rectangle outline of the given width, drawn inside the box. */
void mp_ui__stroke_rect(mp_ui__canvas *canvas, int x, int y, int w, int h, int width, uint32_t argb);

/* Monogram glyph metrics in font pixels (multiply by scale). */
enum { MP_UI__GLYPH_ADVANCE = 6, MP_UI__GLYPH_HEIGHT = 12 };

/* Draws UTF-8 text with its 12-row cell top at y. Unknown code points draw
 * as '?'. Returns the advance width in canvas pixels. scale must be >= 1. */
int mp_ui__draw_text(mp_ui__canvas *canvas, int x, int y, const char *utf8, int scale, uint32_t argb);
/* Width the text would advance, in canvas pixels. */
int mp_ui__text_width(const char *utf8, int scale);

/* Binary PPM (P6) I/O for headless output and golden tests. */
int mp_ui__ppm_write(const mp_ui__canvas *canvas, const char *path);
int mp_ui__ppm_read(mp_ui__canvas *canvas, const char *path);

#endif
