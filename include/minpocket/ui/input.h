/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#ifndef MINPOCKET_UI_INPUT_H
#define MINPOCKET_UI_INPUT_H

#include <stdbool.h>
#include <stdint.h>

#include <minpocket/ui/engine.h>
#include <minpocket/ui/export.h>

MP_UI_BEGIN_DECLS

/* Logical actions (2.0.0-pre.3, MP_UI_FEATURE_INPUT). Hosts translate their
 * buttons or keys into these; screens never see button codes. Values are
 * never renumbered; new actions are appended. */
typedef enum mp_ui_action {
  MP_UI_ACT_NONE = 0,
  MP_UI_ACT_UP,
  MP_UI_ACT_DOWN,
  MP_UI_ACT_LEFT,
  MP_UI_ACT_RIGHT,
  MP_UI_ACT_ACCEPT,    /* confirm button (A, or B when the controls policy swaps them) */
  MP_UI_ACT_BACK,      /* cancel button */
  MP_UI_ACT_INFO,      /* Y */
  MP_UI_ACT_SECONDARY, /* X */
  MP_UI_ACT_MENU,      /* Start */
  MP_UI_ACT_PAGE_PREV, /* L1 */
  MP_UI_ACT_PAGE_NEXT, /* R1 */
  MP_UI_ACT_SELECT,    /* 2.0.0-pre.5: Select */
  MP_UI_ACT_L2,        /* 2.0.0-pre.5 */
  MP_UI_ACT_R2,        /* 2.0.0-pre.5 */
  MP_UI_ACT_COUNT_     /* not an action; may grow */
} mp_ui_action;

/* Controller policy. The OS owns it; apps pass the system's values. */
typedef struct mp_ui_controls {
  uint32_t size;               /* sizeof(mp_ui_controls); 0 is accepted for literals */
  bool confirm_b;              /* B confirms and A cancels */
  uint16_t repeat_delay_ms;    /* hold time before a direction repeats; 0 = 400 */
  uint16_t repeat_interval_ms; /* time between repeats; 0 = 80 */
} mp_ui_controls;

MP_UI_API void mp_ui_set_controls(mp_ui *ui, const mp_ui_controls *controls);

/* Feeds one press or release. The engine queues it, owns hold-to-repeat for
 * the four directions and asks for its next wakeup through mp_ui_step().
 * Returns 0, or -1 for an unknown action or a full queue (16 presses). */
MP_UI_API int mp_ui_input(mp_ui *ui, mp_ui_action action, bool pressed, uint64_t now_us);

/* Maps a Linux evdev key or button code to an action with the controls policy
 * (face buttons by position: east = A, south = B, north = X, west = Y; the
 * D-pad; L1/R1; L2/R2; Select; Start; and the arrow, Enter, Escape and Backspace keys).
 * Returns MP_UI_ACT_NONE for other codes. */
MP_UI_API mp_ui_action mp_ui_action_from_evdev(const mp_ui *ui, uint16_t code);

/* True while the action's button is held (2.0.0-pre.5). since_us (may be NULL) receives when it went down. A
 * component that asks during a declaration is declared again when the button is released, so hold gestures (hold
 * to repeat, long presses, chords) need no timers of the host's own. */
MP_UI_API bool mp_ui_action_down(mp_ui *ui, mp_ui_action action, uint64_t *since_us);

/* Which button glyph an action shows in legends under the current policy:
 * an mp_ui_icon_id (MP_UI_GLYPH_A ...), or 0 when it has none. */
MP_UI_API uint16_t mp_ui_action_glyph(const mp_ui *ui, mp_ui_action action);

/* ---- Inside the declare callback ----
 *
 * Routing: an action goes to the focused element and then to its ancestors,
 * up to the nearest modal layer, until one that declared it with
 * mp_ui_handles() takes it. A direction that nobody takes moves focus to the
 * nearest focusable element on that side. */

/* Declares that the element declared or opened last handles an action. The
 * legend (copied; NULL = none) appears in mp_ui_legend_bar() while the
 * element is on the focused path. */
MP_UI_API void mp_ui_handles(mp_ui *ui, mp_ui_action action, const char *legend);
/* True once when the action was routed to the element declared or opened last. */
MP_UI_API bool mp_ui_took(mp_ui *ui, mp_ui_action action);
/* True when the element declared or opened last has focus. */
MP_UI_API bool mp_ui_is_focused(const mp_ui *ui);
/* True when the element has focus, or (within) contains the focused element.
 * Works before the element is declared: pass mp_ui_id_of(ui, key, index). */
MP_UI_API bool mp_ui_has_focus(const mp_ui *ui, mp_ui_id id, bool within);
/* Moves focus to an element. A group or any other non-focusable element
 * focuses its remembered or first focusable descendant. */
MP_UI_API void mp_ui_focus(mp_ui *ui, mp_ui_id id);
/* The focused element, or 0. */
MP_UI_API mp_ui_id mp_ui_focused(const mp_ui *ui);

MP_UI_END_DECLS

#endif
