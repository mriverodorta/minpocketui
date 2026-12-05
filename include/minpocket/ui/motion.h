/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#ifndef MINPOCKET_UI_MOTION_H
#define MINPOCKET_UI_MOTION_H

#include <stdbool.h>

#include <minpocket/ui/engine.h>
#include <minpocket/ui/export.h>
#include <minpocket/ui/tokens.h>

MP_UI_BEGIN_DECLS

/* Motion (2.0.0-pre.3, MP_UI_FEATURE_MOTION).
 *
 * Three ways to animate, all driven by the time passed to mp_ui_step():
 * - style.transition = MP_UI_SPRING_*: the element's colours ease to new
 *   values. Only painting changes, so no declaration runs while it moves.
 * - style.presence = MP_UI_PRESENCE_FADE: the element fades in when it first
 *   appears and keeps its last frame on screen while it fades out.
 * - mp_ui_animate(): a number that springs to its target, for layout values
 *   such as a width. The screen is declared again on each frame it moves.
 * While anything moves, mp_ui_step() returns the time to the next frame
 * (33 ms at most); afterwards it returns MP_UI_IDLE again. */

/* Returns the current value of a number that springs to target. Keyed like
 * an element: key and index are unique among the open element's children. The
 * first call returns target. */
MP_UI_API float mp_ui_animate(mp_ui *ui, const char *key, unsigned index, float target, mp_ui_spring spring);

/* Reduced motion: every animation takes 0 ms. Off by default. */
MP_UI_API void mp_ui_set_reduced_motion(mp_ui *ui, bool reduced);

MP_UI_END_DECLS

#endif
