/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Canvas blending is exact: a translucent fill (vector and scalar paths) and a layer composite give, for every
 * alpha and every pair of channel values, (s*a + d*(255-a) + 127) / 255 per channel. */
#include "core/canvas.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);                                         \
      return 1;                                                                                                        \
    }                                                                                                                  \
  } while (0)

static uint32_t reference(uint32_t dst, uint32_t src) {
  uint32_t a = src >> 24, ia = 255 - a, out = 0xff000000u;
  for (int shift = 0; shift < 24; shift += 8)
    out |= ((((src >> shift) & 0xffu) * a + ((dst >> shift) & 0xffu) * ia + 127) / 255) << shift;
  return out;
}

int main(void) {
  enum { W = 256, H = 256 }; /* pixel (x, y): destination channels x, 255 - x, y; odd widths reach the tail */
  mp_ui__canvas c, layer;
  CHECK(mp_ui__canvas_init(&c, W, H) == 0);
  CHECK(mp_ui__canvas_init(&layer, W, H) == 0);
  for (uint32_t a = 1; a < 255; ++a) {
    for (uint32_t s = 0; s < 256; s += 51) {
      uint32_t src = a << 24 | s << 16 | (255 - s) << 8 | (s ^ 0x5a);
      for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
          c.pixels[y * W + x] = 0xff000000u | (uint32_t)x << 16 | (uint32_t)(255 - x) << 8 | (uint32_t)y;
      mp_ui__canvas_clip(&c, 0, 0, W, H);
      mp_ui__fill_rect(&c, 0, 0, W - 3, H, src); /* W - 3: a tail after the vector steps */
      mp_ui__fill_rect(&c, W - 3, 0, 3, H, src);
      for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
          uint32_t dst = 0xff000000u | (uint32_t)x << 16 | (uint32_t)(255 - x) << 8 | (uint32_t)y;
          CHECK(c.pixels[y * W + x] == reference(dst, src));
        }
    }
  }
  /* Composite of an opaque-alpha layer pixel at opacity o: alpha (a * o + 127) / 255, then the same blend. */
  for (int y = 0; y < H; ++y)
    for (int x = 0; x < W; ++x)
      layer.pixels[y * W + x] = (uint32_t)(x | 1) << 24 | (uint32_t)y << 16 | (uint32_t)x << 8 | 0x33u;
  for (unsigned o = 0; o <= 255; o += 17) {
    for (int y = 0; y < H; ++y)
      for (int x = 0; x < W; ++x)
        c.pixels[y * W + x] = 0xff102030u + (uint32_t)(x * 7 + y);
    mp_ui__canvas_clip(&c, 0, 0, W, H);
    mp_ui__canvas_composite(&c, &layer, 0, 0, 0, 0, W, H, o);
    for (int y = 0; y < H; ++y)
      for (int x = 0; x < W; ++x) {
        uint32_t p = layer.pixels[y * W + x], a = ((p >> 24) * o + 127) / 255, dst = 0xff102030u + (uint32_t)(x * 7 + y);
        uint32_t want = a == 255 ? p : a == 0 ? dst : reference(dst, (p & 0xffffffu) | a << 24);
        CHECK(c.pixels[y * W + x] == want);
      }
  }
  /* Scaled images (2.0.0-pre.24 works each blit's source columns out once): every pixel is the source pixel
   * ((col - x) * img_w / w, (row - y) * img_h / h), up and down, opaque, in a clipped box and on a turned canvas. */
  enum { IW = 37, IH = 23 };
  static uint32_t image[IW * IH];
  for (int i = 0; i < IW * IH; ++i)
    image[i] = 0xff000000u | (uint32_t)i * 2654435761u >> 8;
  static const int boxes[][4] = {{3, 5, 211, 97}, {-20, 10, 300, 40}, {50, 60, 19, 11}, {0, 0, W, H}};
  for (int orient = 0; orient < 4; orient += 3) {
    mp_ui__canvas turned = c;
    if (orient)
      mp_ui__canvas_wrap_oriented(&turned, c.pixels, W, H, W, orient);
    for (unsigned b = 0; b < sizeof boxes / sizeof boxes[0]; ++b) {
      const int *box = boxes[b];
      for (int i = 0; i < W * H; ++i)
        c.pixels[i] = 0xff000000u;
      mp_ui__canvas_clip(&turned, 0, 0, W, H);
      mp_ui__blit_image(&turned, box[0], box[1], box[2], box[3], image, IW, IH, IW, 0, 255, true);
      for (int row = 0; row < H; ++row)
        for (int col = 0; col < W; ++col) {
          bool inside = col >= box[0] && col < box[0] + box[2] && row >= box[1] && row < box[1] + box[3];
          uint32_t want = inside ? image[(row - box[1]) * IH / box[3] * IW + (col - box[0]) * IW / box[2]] : 0xff000000u;
          size_t at = orient ? (size_t)(W - 1 - col) * W + (size_t)row : (size_t)row * W + (size_t)col;
          CHECK(c.pixels[at] == want);
        }
    }
  }
  mp_ui__canvas_free(&c);
  mp_ui__canvas_free(&layer);
  printf("canvas ok\n");
  return 0;
}
