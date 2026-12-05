/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#ifndef MINPOCKET_UI_RENDER_H
#define MINPOCKET_UI_RENDER_H

#include <stdint.h>

#include <minpocket/ui/engine.h>
#include <minpocket/ui/export.h>

MP_UI_BEGIN_DECLS

#define MP_UI_MAX_DAMAGE_RECTS 16

/* A caller-owned ARGB8888 buffer of the engine's output size. */
typedef struct mp_ui_target {
  uint32_t size; /* sizeof(mp_ui_target); 0 is accepted for literals */
  uint32_t *pixels;
  int width, height, stride; /* stride in pixels; 0 = width */
  /* Frames since this buffer last received mp_ui_render(): 1 for a single
   * persistent buffer, 2 for double buffering, 0 = unknown contents. */
  unsigned age;
} mp_ui_target;

/* Repaints what changed for this buffer. Writes the repainted rectangles to
 * out (up to max_rects, at most MP_UI_MAX_DAMAGE_RECTS) and returns their
 * number: 0 when nothing changed, -1 on a bad target. */
MP_UI_API int mp_ui_render(mp_ui *ui, const mp_ui_target *target, mp_ui_rect *out, int max_rects);

MP_UI_END_DECLS

#endif
