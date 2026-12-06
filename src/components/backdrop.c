/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Backdrop: the screen below a modal, sharp, with a blurred copy fading in over it. */
#include "components-internal.h"

#include <stdlib.h>
#include <string.h>

enum { SLOTS = 2 };
#define KEEP_US 1000000u /* after the last declaration: the exit fade is long over */

typedef struct backdrop {
  mp_ui_id id;
  const uint32_t *source; /* identity of the copied source */
  int width, height;
  uint32_t source_generation;
  uint8_t radius;
  bool declared; /* in the current declaration */
  uint64_t seen_us;
  uint32_t generation; /* of the copies, for the image elements */
  uint32_t *sharp, *blurred;
} backdrop;

struct mp_ui__backdrops {
  backdrop slots[SLOTS];
  uint32_t next_generation;
};

static void release(backdrop *b) {
  free(b->sharp);
  memset(b, 0, sizeof(*b));
}

void mp_ui__backdrops_free(mp_ui *ui) {
  if (!ui->backdrops)
    return;
  for (int i = 0; i < SLOTS; ++i)
    release(&ui->backdrops->slots[i]);
  free(ui->backdrops);
  ui->backdrops = NULL;
}

void mp_ui__backdrops_sweep(mp_ui *ui) {
  if (!ui->backdrops)
    return;
  bool any = false;
  for (int i = 0; i < SLOTS; ++i) {
    backdrop *b = &ui->backdrops->slots[i];
    if (!b->id)
      continue;
    if (b->declared)
      b->declared = false;
    else if (ui->now_us >= b->seen_us + KEEP_US)
      release(b);
    else
      mp_ui__wake_at(ui, b->seen_us + KEEP_US);
    any |= b->id != 0;
  }
  if (!any)
    mp_ui__backdrops_free(ui);
}

/* One box pass along each line: n values a step apart, end pixels repeated (as the v1 backdrop). */
static void box_line(const uint32_t *in, ptrdiff_t step, uint32_t *out, int n, int r) {
  uint32_t sum[3] = {0, 0, 0}, d = (uint32_t)(2 * r + 1);
  for (int k = -r; k <= r; ++k) {
    uint32_t p = in[(ptrdiff_t)(k < 0 ? 0 : k >= n ? n - 1 : k) * step];
    sum[0] += p & 255, sum[1] += p >> 8 & 255, sum[2] += p >> 16 & 255;
  }
  for (int i = 0; i < n; ++i) {
    out[(ptrdiff_t)i * step] = 0xff000000u | ((sum[2] + d / 2) / d) << 16 | ((sum[1] + d / 2) / d) << 8 |
                               (sum[0] + d / 2) / d;
    uint32_t old = in[(ptrdiff_t)(i - r < 0 ? 0 : i - r) * step];
    uint32_t add = in[(ptrdiff_t)(i + r + 1 >= n ? n - 1 : i + r + 1) * step];
    sum[0] += (add & 255) - (old & 255);
    sum[1] += (add >> 8 & 255) - (old >> 8 & 255);
    sum[2] += (add >> 16 & 255) - (old >> 16 & 255);
  }
}

/* sharp -> blurred: rows into blurred, then columns of blurred back through a line buffer. */
static bool blur(backdrop *b) {
  int w = b->width, h = b->height, r = b->radius;
  uint32_t *line = malloc((size_t)(w > h ? w : h) * 2 * sizeof(*line));
  if (!line)
    return false;
  for (int y = 0; y < h; ++y)
    box_line(b->sharp + (size_t)y * (size_t)w, 1, b->blurred + (size_t)y * (size_t)w, w, r);
  for (int x = 0; x < w; ++x) {
    uint32_t *column = line, *out = line + h;
    for (int y = 0; y < h; ++y)
      column[y] = b->blurred[(size_t)y * (size_t)w + (size_t)x];
    box_line(column, 1, out, h, r);
    for (int y = 0; y < h; ++y)
      b->blurred[(size_t)y * (size_t)w + (size_t)x] = out[y];
  }
  free(line);
  return true;
}

static backdrop *find_or_make(mp_ui *ui, mp_ui_id id) {
  if (!ui->backdrops && !(ui->backdrops = calloc(1, sizeof(*ui->backdrops))))
    return NULL;
  backdrop *free_slot = NULL, *oldest = NULL;
  for (int i = 0; i < SLOTS; ++i) {
    backdrop *b = &ui->backdrops->slots[i];
    if (b->id == id)
      return b;
    if (!b->id && !free_slot)
      free_slot = b;
    if (b->id && !b->declared && (!oldest || b->seen_us < oldest->seen_us))
      oldest = b;
  }
  if (!free_slot && oldest) /* a third backdrop at once: drop the one declared least recently */
    release(free_slot = oldest);
  if (free_slot)
    free_slot->id = id;
  return free_slot;
}

void mp_ui_backdrop(mp_ui *ui, const char *key, const mp_ui_backdrop_props *props) {
  if (!ui || !ui->declaring || !props || !props->source)
    return;
  const mp_ui_image *src = props->source;
  int stride = src->stride ? src->stride : src->width;
  if (!src->pixels || src->width <= 0 || src->height <= 0 || src->width > 8192 || src->height > 8192 ||
      stride < src->width)
    return;
  mp_ui_open_stack(ui, key, 0, ST(.w = MP_UI_GROW(1), .h = MP_UI_GROW(1)));
  backdrop *b = find_or_make(ui, mp_ui_last_id(ui));
  uint8_t radius = props->blur ? props->blur : 6;
  if (b) {
    if (b->source != src->pixels || b->width != src->width || b->height != src->height ||
        b->source_generation != src->generation || b->radius != radius || !b->sharp) {
      size_t area = (size_t)src->width * (size_t)src->height;
      if (!b->sharp || b->width != src->width || b->height != src->height) {
        free(b->sharp);
        b->sharp = malloc(area * 2 * sizeof(uint32_t));
        b->blurred = b->sharp ? b->sharp + area : NULL;
      }
      b->source = src->pixels, b->width = src->width, b->height = src->height;
      b->source_generation = src->generation, b->radius = radius;
      if (b->sharp) {
        for (int y = 0; y < src->height; ++y) {
          const uint32_t *in = src->pixels + (size_t)y * (size_t)stride;
          uint32_t *out = b->sharp + (size_t)y * (size_t)src->width;
          for (int x = 0; x < src->width; ++x)
            out[x] = in[x] | 0xff000000u;
        }
        if (!blur(b))
          memcpy(b->blurred, b->sharp, area * sizeof(uint32_t));
      }
      b->generation = ++ui->backdrops->next_generation;
    }
    b->declared = true;
    b->seen_us = ui->now_us;
  }
  if (b && b->sharp) {
    mp_ui_image sharp = {.size = sizeof(sharp), .pixels = b->sharp, .width = b->width, .height = b->height,
                         .generation = b->generation};
    mp_ui_image blurred = sharp;
    blurred.pixels = b->blurred;
    mp_ui_image_element(ui, "sharp", &sharp, MP_UI_FIT_STRETCH, ST(.w = MP_UI_GROW(1), .h = MP_UI_GROW(1)));
    mp_ui_image_element(ui, "blurred", &blurred, MP_UI_FIT_STRETCH,
                        ST(.w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .presence = MP_UI_PRESENCE_FADE));
  }
  mp_ui_close(ui);
}
