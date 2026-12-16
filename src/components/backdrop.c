/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Backdrop: the screen below a modal, sharp at first, then crossfading to a blurred copy. The crossfade is composed
 * here from the cached copies into a third one and declared as one opaque image, so a renderer that writes straight
 * to scanout memory never reads it back (on the MP1 that read-back made each fade frame cost ~150 ms). A host that
 * composes images (MP_UI_EXTERNAL_IMAGES, 2.8.0) gets the two copies instead, the blurred one at the crossfade's
 * opacity: both are uploaded once and the crossfade costs the CPU nothing. */
#include "components-internal.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

enum { SLOTS = 2 };
#define KEEP_US 1000000u /* after the last declaration: the exit fade is long over */
#define FADE_US 500000u  /* sharp to blurred, as the v1 power dialog */
#define FRAME_US 16000u

typedef struct backdrop {
  mp_ui_id id;
  const uint32_t *source; /* identity of the copied source */
  int width, height;
  uint32_t source_generation;
  uint8_t radius;
  bool declared; /* in the current declaration */
  uint64_t seen_us;
  uint32_t generation; /* of the image shown on the CPU path (shown changes every crossfade step) */
  uint32_t copies;     /* generation of sharp and blurred, for a host that composes them */
  uint32_t hosted[2];  /* the host's own copies (picture handles), when it made them */
  bool blurred_ready;  /* the blur runs in a later step than the copy, so the first frame does not wait for it */
  uint64_t copied_us;  /* the step that made the copy */
  uint64_t blurred_us; /* when the crossfade began */
  uint8_t mixed;       /* weight of the blurred copy in shown; 255 = done, shown unused */
  uint32_t *sharp, *blurred, *shown;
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

/* sharp -> blurred: each row into a scratch image, then the columns with one running sum per column and channel,
 * walking the rows, so every pass reads memory in order (2.5 times faster on the MP1 than a column at a time). */
static bool blur(backdrop *b) {
  int w = b->width, h = b->height, r = b->radius;
  uint32_t *rows = malloc((size_t)w * (size_t)h * sizeof(*rows)), *sums = calloc((size_t)w * 3, sizeof(*sums));
  if (!rows || !sums) {
    free(rows);
    free(sums);
    return false;
  }
  for (int y = 0; y < h; ++y)
    box_line(b->sharp + (size_t)y * (size_t)w, 1, rows + (size_t)y * (size_t)w, w, r);
  uint32_t d = (uint32_t)(2 * r + 1);
  for (int k = -r; k <= r; ++k) {
    const uint32_t *row = rows + (size_t)(k < 0 ? 0 : k >= h ? h - 1 : k) * (size_t)w;
    for (int x = 0; x < w; ++x) {
      uint32_t p = row[x];
      sums[3 * x] += p & 255, sums[3 * x + 1] += p >> 8 & 255, sums[3 * x + 2] += p >> 16 & 255;
    }
  }
  for (int y = 0; y < h; ++y) {
    uint32_t *out = b->blurred + (size_t)y * (size_t)w;
    const uint32_t *old = rows + (size_t)(y - r < 0 ? 0 : y - r) * (size_t)w;
    const uint32_t *add = rows + (size_t)(y + r + 1 >= h ? h - 1 : y + r + 1) * (size_t)w;
    for (int x = 0; x < w; ++x) {
      uint32_t *s = sums + 3 * x, a = add[x], o = old[x];
      out[x] = 0xff000000u | ((s[2] + d / 2) / d) << 16 | ((s[1] + d / 2) / d) << 8 | (s[0] + d / 2) / d;
      s[0] += (a & 255) - (o & 255), s[1] += (a >> 8 & 255) - (o >> 8 & 255), s[2] += (a >> 16 & 255) - (o >> 16 & 255);
    }
  }
  free(rows);
  free(sums);
  return true;
}

/* Moves the crossfade to now: shown = sharp + (blurred - sharp) * weight, a new generation, and the next frame's
 * wake; weight 255 (or reduced motion) ends it on the blurred copy. */
static void crossfade(mp_ui *ui, backdrop *b) {
  uint64_t t = ui->now_us - b->blurred_us;
  unsigned weight = ui->reduced_motion || t >= FADE_US ? 255u : (unsigned)(t * 255u / FADE_US);
  if (weight >= 255u) {
    b->mixed = 255;
  } else if (ui->external & MP_UI_EXTERNAL_IMAGES) {
    b->mixed = (uint8_t)weight; /* the host blends the two copies */
    mp_ui__wake_at(ui, ui->now_us + FRAME_US);
    return;
  } else {
    b->mixed = (uint8_t)weight;
    size_t n = (size_t)b->width * (size_t)b->height;
    const uint32_t *s = b->sharp, *d = b->blurred;
    uint32_t *o = b->shown, w = weight, v = 255u - weight;
    for (size_t i = 0; i < n; ++i) {
      uint32_t a = s[i], c = d[i];
      uint32_t rb = ((a & 0xff00ffu) * v + (c & 0xff00ffu) * w + 0x800080u) >> 8 & 0xff00ffu;
      uint32_t g = ((a & 0xff00u) * v + (c & 0xff00u) * w + 0x8000u) >> 8 & 0xff00u;
      o[i] = 0xff000000u | rb | g;
    }
    mp_ui__wake_at(ui, ui->now_us + FRAME_US);
  }
  b->generation = ++ui->backdrops->next_generation;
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

/* The host made both copies: its pictures, the blurred one over the sharp one at the crossfade's weight. */
static void hosted(mp_ui *ui, const char *key, const mp_ui_backdrop_props *props) {
  mp_ui_open_stack(ui, key, 0, ST(.w = MP_UI_GROW(1), .h = MP_UI_GROW(1)));
  backdrop *b = find_or_make(ui, mp_ui_last_id(ui));
  unsigned weight = 255;
  if (b) {
    if (b->hosted[0] != props->sharp || b->hosted[1] != props->blurred) {
      mp_ui_id id = b->id;
      release(b); /* copies made for a source before are not needed */
      b->id = id;
      b->hosted[0] = props->sharp, b->hosted[1] = props->blurred;
      b->blurred_us = ui->now_us;
    }
    uint64_t t = ui->now_us - b->blurred_us;
    weight = ui->reduced_motion || t >= FADE_US ? 255u : (unsigned)(t * 255u / FADE_US);
    if (weight < 255)
      mp_ui__wake_at(ui, ui->now_us + FRAME_US);
    b->declared = true;
    b->seen_us = ui->now_us;
  }
  if (weight < 255)
    mp_ui_picture(ui, "image", &(mp_ui_picture_props){.size = sizeof(mp_ui_picture_props), .handle = props->sharp,
                                                       .fit = MP_UI_FIT_STRETCH},
                  ST(.w = MP_UI_GROW(1), .h = MP_UI_GROW(1)));
  if (weight)
    mp_ui_picture(ui, "blurred", &(mp_ui_picture_props){.size = sizeof(mp_ui_picture_props), .handle = props->blurred,
                                                         .fit = MP_UI_FIT_STRETCH},
                  ST(.w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .opacity = weight < 255 ? (uint8_t)weight : 0));
  mp_ui_close(ui);
}

/* The host's own copies are used: it named both and composes pictures. */
static bool hosted_copies(const mp_ui *ui, const mp_ui_backdrop_props *props) {
  return (!props->size || props->size >= offsetof(mp_ui_backdrop_props, blurred) + sizeof(uint32_t)) && props->sharp &&
         props->blurred && (ui->external & MP_UI_EXTERNAL_PICTURES);
}

bool mp_ui__backdrop_declares(const mp_ui *ui, const mp_ui_backdrop_props *props) {
  return ui && props && (props->source || hosted_copies(ui, props));
}

void mp_ui_backdrop(mp_ui *ui, const char *key, const mp_ui_backdrop_props *props) {
  if (!ui || !ui->declaring || !props)
    return;
  if (hosted_copies(ui, props)) {
    hosted(ui, key, props);
    return;
  }
  if (!props->source)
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
        b->sharp = malloc(area * 3 * sizeof(uint32_t));
        b->blurred = b->sharp ? b->sharp + area : NULL;
        b->shown = b->sharp ? b->sharp + 2 * area : NULL;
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
      }
      b->blurred_ready = false;
      b->mixed = 0;
      b->copied_us = ui->now_us;
      b->generation = b->copies = ++ui->backdrops->next_generation;
      mp_ui__wake_at(ui, ui->now_us + 1); /* blur in the next step */
    } else if (b->sharp && !b->blurred_ready && ui->now_us == b->copied_us) {
      mp_ui__wake_at(ui, ui->now_us + 1); /* another pass of the same step */
    } else if (b->sharp && !b->blurred_ready) {
      if (!blur(b))
        memcpy(b->blurred, b->sharp, (size_t)b->width * (size_t)b->height * sizeof(uint32_t));
      b->blurred_ready = true;
      b->copies = ++ui->backdrops->next_generation;
      b->blurred_us = ui->now_us;
      b->mixed = 0;
      crossfade(ui, b);
    } else if (b->sharp && b->mixed < 255) {
      crossfade(ui, b);
    }
    b->declared = true;
    b->seen_us = ui->now_us;
  }
  if (b && b->sharp && (ui->external & MP_UI_EXTERNAL_IMAGES) && b->blurred_ready && b->mixed < 255) {
    /* Composed by the host: the sharp copy, the blurred one over it at the crossfade's weight. */
    mp_ui_image sharp = {.size = sizeof(sharp), .pixels = b->sharp, .width = b->width, .height = b->height,
                         .generation = b->copies};
    mp_ui_image blurred = sharp;
    blurred.pixels = b->blurred;
    mp_ui_image_element(ui, "image", &sharp, MP_UI_FIT_STRETCH, ST(.w = MP_UI_GROW(1), .h = MP_UI_GROW(1)));
    if (b->mixed)
      mp_ui_image_element(ui, "blurred", &blurred, MP_UI_FIT_STRETCH,
                          ST(.w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .opacity = b->mixed));
  } else if (b && b->sharp) {
    const uint32_t *pixels = !b->blurred_ready ? b->sharp : b->mixed < 255 ? b->shown : b->blurred;
    mp_ui_image image = {.size = sizeof(image), .pixels = pixels, .width = b->width, .height = b->height,
                         .generation = b->generation};
    mp_ui_image_element(ui, "image", &image, MP_UI_FIT_STRETCH, ST(.w = MP_UI_GROW(1), .h = MP_UI_GROW(1)));
  }
  mp_ui_close(ui);
}
