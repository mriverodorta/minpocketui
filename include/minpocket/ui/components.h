/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#ifndef MINPOCKET_UI_COMPONENTS_H
#define MINPOCKET_UI_COMPONENTS_H

#include <stdbool.h>
#include <stdint.h>

#include <minpocket/ui/engine.h>
#include <minpocket/ui/export.h>
#include <minpocket/ui/input.h>

MP_UI_BEGIN_DECLS

/* Settings components (2.0.0-pre.3, MP_UI_FEATURE_SETTINGS_COMPONENTS).
 *
 * Every component is controlled: the screen owns the value, passes a pointer
 * to it and gets true back on the declaration where input changed it.
 * Components declare their own focus, actions and legends, and their dialogs
 * as modal layers, so a screen only supplies content, state and actions.
 * Call them only inside the declare callback of mp_ui_step(). */

/* Optional props shared by the rows. */
typedef struct mp_ui_row_props {
  uint32_t size;          /* sizeof(mp_ui_row_props); 0 is accepted for literals */
  const char *info;       /* text of the Info dialog (Y); NULL = no Info */
  const char *value_text; /* slider: text after the track; NULL = a percentage */
  bool disabled;          /* shown, focusable, but does not change */
} mp_ui_row_props;

typedef struct mp_ui_choice {
  const char *label;
  int value;
} mp_ui_choice;

/* ---- Page: a header (icon and title) over a scrolling column of rows ---- */
typedef struct mp_ui_page_props {
  uint32_t size; /* sizeof(mp_ui_page_props); 0 is accepted for literals */
  const char *title;
  uint16_t icon; /* mp_ui_icon_id */
} mp_ui_page_props;

/* A page is a focus group that handles Back by returning focus to back_to
 * (for example the rail); with back_to == 0 Back goes on to the ancestors. */
MP_UI_API void mp_ui_page_begin(mp_ui *ui, const char *key, const mp_ui_page_props *props, mp_ui_id back_to);
MP_UI_API void mp_ui_page_end(mp_ui *ui);

/* ---- Rail: the category list on the left; it shows labels while it has focus ---- */
typedef struct mp_ui_rail_item {
  const char *label;
  uint16_t icon; /* mp_ui_icon_id */
  const char *info;
} mp_ui_rail_item;

/* Selection follows focus. Accept or Right moves focus to `content` (a page).
 * Returns true when *selected changed. */
MP_UI_API bool mp_ui_rail(mp_ui *ui, const char *key, unsigned *selected, const mp_ui_rail_item *items,
                          unsigned count, mp_ui_id content);

/* ---- Rows ---- */

/* Left/Right step the value; Accept opens an editor dialog. */
MP_UI_API bool mp_ui_slider_row(mp_ui *ui, const char *key, const char *label, int *value, int minimum, int maximum,
                                int step, const mp_ui_row_props *props);
/* Left/Right cycle the choices; Accept opens a choice dialog. */
MP_UI_API bool mp_ui_select_row(mp_ui *ui, const char *key, const char *label, int *value, const mp_ui_choice *choices,
                                unsigned count, const mp_ui_row_props *props);
/* Accept toggles; Left turns off and Right turns on. */
MP_UI_API bool mp_ui_switch_row(mp_ui *ui, const char *key, const char *label, bool *on, const mp_ui_row_props *props);
/* A row that opens something: returns true when Accept was pressed. value may be NULL. */
MP_UI_API bool mp_ui_nav_row(mp_ui *ui, const char *key, const char *label, const char *value,
                             const mp_ui_row_props *props);
/* A read-only row with a value. */
MP_UI_API void mp_ui_value_row(mp_ui *ui, const char *key, const char *label, const char *value,
                               const mp_ui_row_props *props);

/* ---- Dialogs: modal layers over a scrim. *open is the screen's state; the
 * dialog clears it when it closes. ---- */

/* Title, text and a Close legend; Back, Accept or Info closes it. */
MP_UI_API void mp_ui_info_dialog(mp_ui *ui, const char *key, bool *open, const char *title, const char *text);
/* Cancel and an accept button. Returns true on the declaration where the
 * accept button was chosen. */
MP_UI_API bool mp_ui_confirm_dialog(mp_ui *ui, const char *key, bool *open, const char *title, const char *text,
                                    const char *accept);
/* A list of choices; Accept picks the focused one into *value and returns true. */
MP_UI_API bool mp_ui_choice_dialog(mp_ui *ui, const char *key, bool *open, const char *title, int *value,
                                   const mp_ui_choice *choices, unsigned count);

/* ---- Legend bar: the actions the focused element and its ancestors handle,
 * with their button glyphs, right-aligned. The legends themselves come from
 * mp_ui_handles(); only the arrangement is chosen here. ---- */
typedef enum mp_ui_legend_layout {
  MP_UI_LEGEND_COMPACT = 0, /* items sized to their text (app screens) */
  MP_UI_LEGEND_SLOTS = 1,   /* equal slots across the legend-slots width (settings pages) */
} mp_ui_legend_layout;

typedef struct mp_ui_legend_props {
  uint32_t size; /* sizeof(mp_ui_legend_props); 0 is accepted for literals */
  uint8_t layout; /* mp_ui_legend_layout */
} mp_ui_legend_props;

/* props may be NULL (compact). */
MP_UI_API void mp_ui_legend_bar(mp_ui *ui, const char *key, const mp_ui_legend_props *props);

/* Block macros. Do not leave the block with break, return or goto. */
#define MP_UI__BLOCK_END(open_expr, close_expr)                                                                        \
  for (int MP_UI__CAT(mp_ui__block_, __LINE__) = ((open_expr), 0); MP_UI__CAT(mp_ui__block_, __LINE__) == 0;          \
       MP_UI__CAT(mp_ui__block_, __LINE__) = 1, (close_expr))
#define MP_UI_PAGE(ui, key, back_to, ...)                                                                              \
  MP_UI__BLOCK_END(mp_ui_page_begin((ui), (key), &(mp_ui_page_props){.size = sizeof(mp_ui_page_props), __VA_ARGS__},  \
                                    (back_to)),                                                                        \
                   mp_ui_page_end(ui))

MP_UI_END_DECLS

#endif
