/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Shared helpers of the settings components. Not public. */
#ifndef MP_UI_COMPONENTS_INTERNAL_H
#define MP_UI_COMPONENTS_INTERNAL_H

#include "../internal.h"

/* A style literal with its size set. */
#define ST(...) (&(mp_ui_style){.size = sizeof(mp_ui_style), __VA_ARGS__})

/* 2.0.0-pre.14 (owner, 2026-12-07): the focus look changes at once, without the colour fade the RFC's "snappy
 * focus" had. A fade made every D-pad step draw and lay out about seven frames instead of one (File Manager: 12.5 ms
 * of CPU per step against v1's 1.5 ms). MP_UI_SPRING_UNSET is "no transition". */
#define MP_UI__FOCUS_SPRING MP_UI_SPRING_UNSET

mp_ui_row_props mp_ui__row_props(const mp_ui_row_props *props);
/* A per-element boolean that survives frames (false the first time). */
bool *mp_ui__flag(mp_ui *ui, mp_ui_id id, const char *what);
/* Width of one line of text at a type token, in logical pixels: the advance
 * of every code point but the last, plus the last one's ink. */
int mp_ui__text_px(const mp_ui *ui, const char *text, uint8_t type);
/* text with a line break inside every word wider than width logical pixels (in out), or text itself when none is. */
const char *mp_ui__break_long_words(const mp_ui *ui, const char *text, int width, uint8_t type, char *out, size_t size);

/* A settings row, in this order:
 *   lit = mp_ui__row_begin()  opens the focusable row; lit while it or its dialog has focus
 *   mp_ui_handles()/took()    the row's own actions (the row is the last element)
 *   info = mp_ui__row_info()  Y Info when props->info is set
 *   mp_ui__row_label()        label and the space before the trailing part
 *   ...trailing part...
 *   mp_ui__row_end()          the Info dialog when open, then closes the row */
bool mp_ui__row_begin(mp_ui *ui, const char *key, const mp_ui_row_props *props);
bool *mp_ui__row_info(mp_ui *ui, const mp_ui_row_props *props);
void mp_ui__row_label(mp_ui *ui, const char *label);
void mp_ui__row_end(mp_ui *ui, const char *label, const mp_ui_row_props *props, bool *info_open);
/* Colour of a row's value text. */
uint8_t mp_ui__row_value_color(bool lit, const mp_ui_row_props *props);

/* The dialog layer over a scrim; returns the open panel's parent. The caller
 * closes it with mp_ui_close(). */
void mp_ui__layer_open(mp_ui *ui, const char *key);
/* A modal layer over a Backdrop (a stack: the backdrop, then a centred column the caller fills), or over the
 * scrim when backdrop is NULL; close it with mp_ui__overlay_close(). */
void mp_ui__overlay_open(mp_ui *ui, const char *key, const mp_ui_backdrop_props *backdrop);
/* True when the Backdrop declares something for these props: a source, or the host's own copies (2.8.0). */
bool mp_ui__backdrop_declares(const mp_ui *ui, const mp_ui_backdrop_props *props);
void mp_ui__overlay_close(mp_ui *ui, const mp_ui_backdrop_props *backdrop);
/* A button legend: glyph (and a second one for a chord) and its label, in a row. */
void mp_ui__legend(mp_ui *ui, const char *key, unsigned index, uint16_t glyph, uint16_t glyph2, const char *label);
/* An editor dialog: title, a large value text, Cancel and accept buttons.
 * Left/Right call adjust with -1/+1 when it is set. Returns 1 when accepted,
 * -1 when cancelled, 0 otherwise. */
int mp_ui__edit_dialog(mp_ui *ui, const char *key, const char *title, const char *body, bool body_large,
                       const char *accept, void (*adjust)(void *user, int direction), void *user);

/* 2.13.0 (icon-text.c): an icon beside one line of text of type token `type`: the line's height, and the icon's edge and
 * top in that line, in logical pixels (as tall as the capitals, centred on them); and that icon declared in a box of
 * the line's height (fg 0 inherits; type 0 = the type the open element passes on). */
void mp_ui__icon_beside_metrics(const mp_ui *ui, uint8_t type, int *line, int *edge, int *top);
void mp_ui__icon_beside(mp_ui *ui, const char *key, uint16_t icon, uint8_t type, uint8_t fg);

#endif
