/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Canvas blending is exact: a translucent fill (vector and scalar paths) and a layer composite give, for every
 * alpha and every pair of channel values, (s*a + d*(255-a) + 127) / 255 per channel. */
#include "core/canvas.h"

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
  mp_ui__canvas_free(&c);
  mp_ui__canvas_free(&layer);
  printf("canvas ok\n");
  return 0;
}
