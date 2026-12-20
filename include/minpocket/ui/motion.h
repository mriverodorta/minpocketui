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

/* Motion engine core (2.20.0, MP_UI_FEATURE_MOTION_ENGINE; proposal 0018).
 *
 * Two kinds of motion:
 * - Functional motion moves once because something changed: transitions, presence fades, mp_ui_animate() springs,
 *   mp_ui_tween() curves, scrolling. It always runs (reduced motion makes it instant).
 * - Ambient motion keeps moving while nothing changes: mp_ui_loop(). It runs only while Animations are On and asks
 *   for frames at the ambient rate: 30 fps, and 10 fps once no input came for the ambient idle time (1 minute).
 * Every value is a function of the time given to mp_ui_step(), so a late frame never slows motion down and a golden
 * can render any instant. Nothing asks for frames once everything has settled. */

/* Standard curves for timed motion (mp_ui_tween(), mp_ui_curve_at()). */
typedef enum mp_ui_curve {
  MP_UI_CURVE_LINEAR = 0,  /* constant speed: progress bars, loops */
  MP_UI_CURVE_EASE_OUT,    /* fast start, gentle stop: things arriving (the default for most motion) */
  MP_UI_CURVE_EASE_IN,     /* gentle start, fast end: things leaving */
  MP_UI_CURVE_EASE_IN_OUT, /* gentle at both ends: moving from one place to another on screen */
  MP_UI_CURVE_EMPHASIZED,  /* a strong ease-out with a long tail: a selected item growing into its page */
} mp_ui_curve;

/* The Animations setting (Settings > Appearance). On (default): ambient motion and functional motion. Off: ambient
 * loops stand still on their still frame (phase 0); functional motion still runs. The OS also turns it Off while the
 * battery is low. */
typedef enum mp_ui_animations { MP_UI_ANIMATIONS_ON = 0, MP_UI_ANIMATIONS_OFF = 1 } mp_ui_animations;

MP_UI_API void mp_ui_set_animations(mp_ui *ui, mp_ui_animations mode);
MP_UI_API mp_ui_animations mp_ui_get_animations(const mp_ui *ui);

/* After idle_ms without input (mp_ui_input(), pressed), ambient loops drop from 30 to 10 fps; the next input brings
 * them back. Default 60000; 0 keeps 30 fps. */
MP_UI_API void mp_ui_set_ambient_idle(mp_ui *ui, uint32_t idle_ms);

/* 2.21.0 (MP_UI_FEATURE_SELECTION_MOTION): how the selected item's highlight moves (proposal 0018 M4). PLAIN (default):
 * the flat focus fill. COMETS: the highlight breathes between a deeper and a lighter tint of its colour with a soft
 * light drifting across it, and two comets run along its own edge, a lap every 4 s; everything is drawn under the
 * item's text. It applies to every element filled with MP_UI_C_FOCUS_BG and to frames theme markup shows on focus
 * ("border_when": "focused"). With Animations Off or reduced motion the highlight is the plain one. While a moving
 * highlight is on screen the engine asks for ambient frames (30 fps, 10 fps after the idle time). */
typedef enum mp_ui_selection_motion { MP_UI_SELECTION_PLAIN = 0, MP_UI_SELECTION_COMETS = 1 } mp_ui_selection_motion;

MP_UI_API void mp_ui_set_selection_motion(mp_ui *ui, mp_ui_selection_motion motion);
MP_UI_API mp_ui_selection_motion mp_ui_get_selection_motion(const mp_ui *ui);

/* The curve's value at progress t: 0 at t <= 0, 1 at t >= 1. */
MP_UI_API float mp_ui_curve_at(mp_ui_curve curve, float t);

/* A number that moves to target along curve in duration_ms, starting delay_ms after the target changed. Keyed like
 * mp_ui_animate(); the first call returns target. Sequence and stagger are delays: the i-th item of a list arriving
 * one after another uses delay_ms = i * step. Changing the target while it moves starts from where it is. Reduced
 * motion: no delay and no duration. */
MP_UI_API float mp_ui_tween(mp_ui *ui, const char *key, unsigned index, float target, uint32_t delay_ms,
                            uint32_t duration_ms, mp_ui_curve curve);

/* An ambient loop: its phase in [0, 1), period_ms long, counted from the step it was first declared. While it is
 * declared the screen is declared again at the ambient rate. Animations Off, reduced motion or period_ms 0: returns
 * 0 (the still frame) and asks for no frames. A loop that is no longer declared stops costing anything. */
MP_UI_API float mp_ui_loop(mp_ui *ui, const char *key, unsigned index, uint32_t period_ms);

/* Engine time in milliseconds since its first step: the clock every animation reads. */
MP_UI_API uint64_t mp_ui_time_ms(const mp_ui *ui);

MP_UI_END_DECLS

#endif
