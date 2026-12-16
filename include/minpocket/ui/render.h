/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#ifndef MINPOCKET_UI_RENDER_H
#define MINPOCKET_UI_RENDER_H

#include <stdint.h>

#include <minpocket/ui/engine.h>
#include <minpocket/ui/export.h>

MP_UI_BEGIN_DECLS

#define MP_UI_MAX_DAMAGE_RECTS 16

/* 2.0.0-pre.4 (MP_UI_FEATURE_ORIENTED_TARGETS): how a target stores the UI,
 * as a clockwise rotation of the image. A panel mounted at 90 degrees takes
 * MP_UI_ORIENT_90 or MP_UI_ORIENT_270 and receives rotated pixels directly, so
 * presenting needs row copies instead of a rotation. The MP1's 720x960 panel
 * shows a 960x720 UI with MP_UI_ORIENT_270. */
typedef enum mp_ui_orientation {
  MP_UI_ORIENT_0 = 0,
  MP_UI_ORIENT_90 = 1,  /* buffer (x', y') = (H - 1 - y, x) */
  MP_UI_ORIENT_180 = 2, /* buffer (x', y') = (W - 1 - x, H - 1 - y) */
  MP_UI_ORIENT_270 = 3, /* buffer (x', y') = (y, W - 1 - x) */
} mp_ui_orientation;

/* A caller-owned ARGB8888 buffer of the engine's output size. */
typedef struct mp_ui_target {
  uint32_t size; /* sizeof(mp_ui_target); 0 is accepted for literals */
  uint32_t *pixels;
  /* The buffer as stored: for MP_UI_ORIENT_90 and _270, width is the UI's
   * output height and height its output width. Stride in pixels; 0 = width. */
  int width, height, stride;
  /* Frames since this buffer last received mp_ui_render(): 1 for a single
   * persistent buffer, 2 for double buffering, 0 = unknown contents. Frames
   * are mp_ui_step() calls (mp_ui_stats.frames); steps that change nothing
   * cost no history, and the engine repaints everything only when the buffer
   * missed more than its last 8 changes. */
  unsigned age;
  /* ---- 2.0.0-pre.4 ---- */
  uint32_t orientation; /* mp_ui_orientation; 0 when the caller's struct is older */
  /* ---- 2.0.0-pre.5 (MP_UI_FEATURE_OVERLAYS) ---- */
  uint32_t flags; /* MP_UI_TARGET_*; 0 when the caller's struct is older */
} mp_ui_target;

/* 2.0.0-pre.5: mp_ui_target.flags. */
enum {
  /* The buffer starts transparent instead of the theme's background: repainted areas are cleared to 0 and drawn
   * with straight (not premultiplied) alpha, for a surface composed over other content, such as a system overlay
   * plane. The UI should then leave its root without a background. */
  MP_UI_TARGET_TRANSPARENT = 1u << 0,
};

/* Repaints what changed for this buffer. Writes the repainted rectangles to
 * out (up to max_rects, at most MP_UI_MAX_DAMAGE_RECTS) and returns their
 * number: 0 when nothing changed, -1 on a bad target. The rectangles are in
 * the UI's coordinates; mp_ui_target_rect() gives them in the buffer's. */
MP_UI_API int mp_ui_render(mp_ui *ui, const mp_ui_target *target, mp_ui_rect *out, int max_rects);

/* 2.0.0-pre.4: the area a rectangle in the UI's coordinates covers in the
 * target's buffer, after its orientation. An empty rectangle for a bad target. */
MP_UI_API mp_ui_rect mp_ui_target_rect(const mp_ui_target *target, mp_ui_rect rect);

/* 2.8.0 (MP_UI_FEATURE_LEVELS): repaints what changed of one level's UI (mp_ui_levels()), as mp_ui_render(), into a
 * buffer of its own. The buffer is always transparent (MP_UI_TARGET_TRANSPARENT is implied): the level's pictures and
 * the levels below show through. Keep one buffer per level; a level that appears gets a buffer of age 0. */
MP_UI_API int mp_ui_render_level(mp_ui *ui, int level, const mp_ui_target *target, mp_ui_rect *out, int max_rects);

/* 2.0.0-pre.5 (MP_UI_FEATURE_OVERLAYS): the union of everything the last step draws, fading parts included, in output
 * pixels; an empty rectangle when it draws nothing. A host that shows the UI on a surface of its own (an overlay
 * plane) sizes the surface to it. Returns 0, or -1 for NULL arguments. */
MP_UI_API int mp_ui_painted_bounds(const mp_ui *ui, mp_ui_rect *out);

MP_UI_END_DECLS

#endif
