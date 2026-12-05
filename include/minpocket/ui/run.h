/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#ifndef MINPOCKET_UI_RUN_H
#define MINPOCKET_UI_RUN_H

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

MP_UI_END_DECLS

#endif
