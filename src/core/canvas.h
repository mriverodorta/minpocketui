/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Internal software canvas: ARGB8888 pixels, integer geometry, Monogram text.
 * Not part of the public API; the names use the internal mp_ui__ prefix. */
#ifndef MP_UI_INTERNAL_CANVAS_H
#define MP_UI_INTERNAL_CANVAS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct mp_ui__canvas {
  uint32_t *pixels; /* 0xAARRGGBB, row-major */
  int width;
  int height;
  int stride; /* in pixels */
  int clip_x0, clip_y0, clip_x1, clip_y1; /* drawing is limited to [x0,x1) x [y0,y1) */
  int owned;                              /* pixels allocated by canvas_init */
  /* Oriented canvases (mp_ui__canvas_wrap_oriented): width, height and the clip are logical (upright) and every
   * primitive writes the pixel (x, y) at its turned place in the buffer, so nothing is painted twice. */
  int orient;                             /* 0..3 = MP_UI_ORIENT_*; 0 = pixels are upright */
  /* Layer buffers: pixels keep straight alpha (0 = transparent) and painting is source-over onto them. */
  int alpha;
} mp_ui__canvas;

/* Allocates width*height pixels cleared to 0. Returns 0 on success. */
int mp_ui__canvas_init(mp_ui__canvas *canvas, int width, int height);
void mp_ui__canvas_free(mp_ui__canvas *canvas);
/* Wraps caller-owned pixels (not freed by canvas_free). */
void mp_ui__canvas_wrap(mp_ui__canvas *canvas, uint32_t *pixels, int width, int height, int stride);
/* Wraps a buffer stored turned by orient (MP_UI_ORIENT_*): phys_w x phys_h as stored, drawn in logical
 * coordinates of the upright size (phys_h x phys_w when turned by 90 or 270). */
void mp_ui__canvas_wrap_oriented(mp_ui__canvas *canvas, uint32_t *pixels, int phys_w, int phys_h, int stride,
                                 int orient);
/* Limits drawing to a rectangle (intersected with the canvas); reset with
 * mp_ui__canvas_clip(canvas, 0, 0, canvas->width, canvas->height). */
void mp_ui__canvas_clip(mp_ui__canvas *canvas, int x, int y, int w, int h);

/* Fill, clipped; colours with alpha < 255 are blended (source over). */
void mp_ui__fill_rect(mp_ui__canvas *canvas, int x, int y, int w, int h, uint32_t argb);
/* Sets the pixels of a rectangle (clipped) to 0, transparent, without blending. */
void mp_ui__clear_rect(mp_ui__canvas *canvas, int x, int y, int w, int h);
/* Draws layer (a canvas of the same orientation) with its logical origin at (ox, oy), limited to the logical
 * rectangle (x, y, w, h) and the canvas clip, at opacity 0-255. Pixels source-over; opaque ones at full opacity copy. */
void mp_ui__canvas_composite(mp_ui__canvas *canvas, const mp_ui__canvas *layer, int ox, int oy, int x, int y, int w,
                             int h, unsigned opacity);
/* Rectangle outline of the given width, drawn inside the box. */
void mp_ui__stroke_rect(mp_ui__canvas *canvas, int x, int y, int w, int h, int width, uint32_t argb);

/* Monogram glyph metrics in font pixels (multiply by scale). */
enum { MP_UI__GLYPH_ADVANCE = 6, MP_UI__GLYPH_HEIGHT = 12 };

/* Draws UTF-8 text with its 12-row cell top at y. Unknown code points draw
 * as '?'. Returns the advance width in canvas pixels. scale must be >= 1. */
int mp_ui__draw_text(mp_ui__canvas *canvas, int x, int y, const char *utf8, int scale, uint32_t argb);
/* Width the text would advance, in canvas pixels. */
int mp_ui__text_width(const char *utf8, int scale);

/* Draws an ARGB image into box with nearest sampling. fit: 0 stretch,
 * 1 contain (letterboxed, centred), 2 cover (cropped, centred). opacity
 * (0-255) scales every pixel's alpha; 255 draws the image as it is. opaque
 * takes every pixel's alpha as 255 first (XRGB). */
void mp_ui__blit_image(mp_ui__canvas *canvas, int x, int y, int w, int h, const uint32_t *pixels, int img_w,
                       int img_h, int img_stride, int fit, uint32_t opacity, bool opaque);

/* 2.0.0-pre.15: a picture's edge fades (percent of the box per side: left, right, top, bottom) and curved mask
 * (mask 1: engine.h MP_UI_MASK_CURVE). */
typedef struct mp_ui__picture_shape {
  uint8_t mask, mask_left, mask_inset;
  uint8_t fade[4];
} mp_ui__picture_shape;
/* mp_ui__blit_image() with each pixel's alpha further scaled by the shape over the box (x, y, w, h), ordered-dithered
 * (4 x 4 Bayer) so that slow gradients do not band. */
void mp_ui__blit_picture(mp_ui__canvas *canvas, int x, int y, int w, int h, const uint32_t *pixels, int img_w,
                         int img_h, int img_stride, int fit, uint32_t opacity, bool opaque,
                         const mp_ui__picture_shape *shape);
/* The shape's factor at (px, py) of a w x h box, Q16 (65536 = 1). For tests and hosts' reference. */
uint32_t mp_ui__picture_factor(const mp_ui__picture_shape *shape, int w, int h, int px, int py);

/* Binary PPM (P6) I/O for headless output and golden tests. */
int mp_ui__ppm_write(const mp_ui__canvas *canvas, const char *path);
int mp_ui__ppm_read(mp_ui__canvas *canvas, const char *path);

#endif
