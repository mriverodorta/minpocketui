/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#ifndef MINPOCKET_UI_RUN_H
#define MINPOCKET_UI_RUN_H

#include <stdbool.h>
#include <stdint.h>

#include <minpocket/ui/engine.h>
#include <minpocket/ui/export.h>

MP_UI_BEGIN_DECLS

/* Returned by mp_ui_step() when nothing animates: the host may block until
 * input or its own timers. */
#define MP_UI_IDLE INT64_MAX

/* Declares the tree for the current state of the screen. */
typedef void (*mp_ui_declare_fn)(mp_ui *ui, void *user);

/* One frame step for hosts with their own loop. If the engine is invalidated
 * (or this is the first step) it calls declare, lays out and diffs against
 * the previous frame. Then call mp_ui_render() for the buffer to present.
 * Returns microseconds until the next frame is due, or MP_UI_IDLE. */
MP_UI_API int64_t mp_ui_step(mp_ui *ui, mp_ui_declare_fn declare, void *user, uint64_t now_us);

/* Frame statistics (MP_UI_FEATURE_PERF_HUD). Set size = sizeof(mp_ui_stats)
 * before calling; a library only writes the fields it knows. Times are
 * microseconds of the most recent step that declared (declare, layout, diff)
 * and of the most recent mp_ui_render() call. */
typedef struct mp_ui_stats {
  uint32_t size;
  uint32_t frames;     /* completed mp_ui_step() calls: one per host wakeup */
  uint32_t declares;   /* steps that declared (the screen was invalidated) */
  uint32_t idle_steps; /* steps with nothing to do */
  uint32_t declare_us, layout_us, diff_us, render_us;
  uint32_t elements;     /* declared elements */
  uint32_t commands;     /* render commands */
  uint32_t damage_rects; /* damage of the last step */
  uint32_t damage_px;
  uint32_t painted_px; /* area the last mp_ui_render() repainted */
  /* 2.0.0-pre.4 (MP_UI_FEATURE_LAYER_CACHE): cached layers held now and their pixel memory; renders that composed a
   * layer as it was kept (hits) and renders that had to paint into it first (misses), counted since creation. */
  uint32_t layers, layer_bytes, layer_hits, layer_misses;
} mp_ui_stats;

/* Copies the statistics; returns 0, or -1 for NULL arguments. */
MP_UI_API int mp_ui_stats_get(const mp_ui *ui, mp_ui_stats *out);

/* Shows or hides the perf HUD: a small overlay in the top-right corner with
 * the statistics above, painted by mp_ui_render() over the screen. The HUD
 * adds only its own rectangle to the damage of steps that declared, so an idle
 * screen stays idle. Off by default. */
MP_UI_API void mp_ui_set_perf_hud(mp_ui *ui, bool visible);

MP_UI_END_DECLS

#endif
