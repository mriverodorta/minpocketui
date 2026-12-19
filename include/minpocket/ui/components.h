/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#ifndef MINPOCKET_UI_COMPONENTS_H
#define MINPOCKET_UI_COMPONENTS_H

#include <stdbool.h>
#include <stddef.h>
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
  /* Shown dimmed and does not change. 2.10.0 (MP_UI_FEATURE_SKIP_DISABLED): never focused either: Up/Down go past it
   * to the next enabled element, and a focused row that becomes disabled hands focus to the nearest enabled one. Its
   * info can no longer be opened: say why it is disabled on the screen. (Before 2.10.0 it was focusable.) */
  bool disabled;
  /* 2.10.0 (MP_UI_FEATURE_ROW_ACCEPT): Accept's legend on a switch, slider, select or nav row ("Next" on a row that
   * moves on); NULL = the row's own word (Toggle, Change, Open). */
  const char *accept;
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

/* 2.3.0 (MP_UI_FEATURE_RAIL_LIST): the rail with options. By default the items share the rail's height; with list
 * set they are a plain list from the top, one item's height each, for rails with few categories. */
typedef struct mp_ui_rail_props {
  uint32_t size; /* sizeof(mp_ui_rail_props); 0 is accepted for literals */
  bool list;
} mp_ui_rail_props;

/* props may be NULL: the same as mp_ui_rail(). */
MP_UI_API bool mp_ui_rail_with(mp_ui *ui, const char *key, unsigned *selected, const mp_ui_rail_item *items,
                               unsigned count, mp_ui_id content, const mp_ui_rail_props *props);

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
/* A button (2.5.0, MP_UI_FEATURE_BUTTON): its label in a box of its own width, for an action that is not a list
 * entry. Focusable; Accept's legend is the label; returns true once when Accept was pressed. props: size and
 * disabled only (a disabled button is muted and ignores Accept); NULL is enabled. */
MP_UI_API bool mp_ui_button(mp_ui *ui, const char *key, const char *label, const mp_ui_row_props *props);
/* A read-only row with a value. */
MP_UI_API void mp_ui_value_row(mp_ui *ui, const char *key, const char *label, const char *value,
                               const mp_ui_row_props *props);
/* A usage row (2.19.0, MP_UI_FEATURE_USAGE_ROW): a value row ("82.1 of 119 GB") with a full-width bar under it
 * filled to percent (clamped to 0-100), for space used on a card, a partition or a quota. Focus, Info and disabled
 * as mp_ui_value_row(), under the same key; the bar is the box (key, 1) after it, in the same parent. */
MP_UI_API void mp_ui_usage_row(mp_ui *ui, const char *key, const char *label, const char *value, int percent,
                               const mp_ui_row_props *props);

/* ---- Setting row (2.0.0-pre.28, MP_UI_FEATURE_SETTING_ROW): a row of the family above drawn from a given state,
 * not focusable and reading no input, for hosts that handle the input themselves (a markup `setting` node inside a
 * collection, whose collection holds focus). It fills its box. ---- */
typedef enum mp_ui_setting_row_kind {
  MP_UI_SETTING_ROW_VALUE = 0, /* value_text, read-only look */
  MP_UI_SETTING_ROW_NAV,       /* value_text and a chevron */
  MP_UI_SETTING_ROW_SWITCH,    /* on */
  MP_UI_SETTING_ROW_SLIDER,    /* value in minimum..maximum; value_text after the track (NULL = a percentage) */
  MP_UI_SETTING_ROW_SELECT,    /* value_text (the chosen label) */
} mp_ui_setting_row_kind;

typedef struct mp_ui_setting_row_props {
  uint32_t size;      /* sizeof(mp_ui_setting_row_props); 0 is accepted for literals */
  uint8_t kind;       /* mp_ui_setting_row_kind */
  bool focused;       /* drawn as the focused row */
  bool disabled;
  bool on;            /* switch */
  int value, minimum, maximum; /* slider */
  const char *value_text;
  const char *note;   /* optional text before the value, e.g. "Running" */
  uint32_t note_rgb, note_focused_rgb; /* 0xRRGGBB; 0 = the value colour */
  /* 2.0.0-pre.29 (MP_UI_FEATURE_SETTING_GLYPHS): an mp_ui_icon_id (a button glyph such as MP_UI_GLYPH_L2) shown as
   * the value of a VALUE or SELECT row in place of value_text; 0 = none. */
  uint16_t value_glyph;
} mp_ui_setting_row_props;

MP_UI_API void mp_ui_setting_row(mp_ui *ui, const char *key, const char *label, const mp_ui_setting_row_props *props);

/* ---- Dialogs: modal layers over a scrim. *open is the screen's state; the
 * dialog clears it when it closes. ---- */

/* Title, text and a Close legend; Back, Accept or Info closes it. */
MP_UI_API void mp_ui_info_dialog(mp_ui *ui, const char *key, bool *open, const char *title, const char *text);
/* Cancel and an accept button. Returns true on the declaration where the
 * accept button was chosen. */
MP_UI_API bool mp_ui_confirm_dialog(mp_ui *ui, const char *key, bool *open, const char *title, const char *text,
                                    const char *accept);
/* A list of choices for a setting; it opens on the choice whose value is *value. Accept picks the focused one into
 * *value and closes; returns true when that changed *value. */
MP_UI_API bool mp_ui_choice_dialog(mp_ui *ui, const char *key, bool *open, const char *title, int *value,
                                   const mp_ui_choice *choices, unsigned count);
/* 2.0.0-pre.29 (MP_UI_FEATURE_SETTING_GLYPHS): the choice dialog with an mp_ui_icon_id before each label (a button
 * glyph for a button assignment); glyphs holds count ids, 0 = none for that choice; NULL is the plain dialog. */
MP_UI_API bool mp_ui_choice_dialog_glyphs(mp_ui *ui, const char *key, bool *open, const char *title, int *value,
                                          const mp_ui_choice *choices, const uint16_t *glyphs, unsigned count);
/* Menu dialog (2.0.0-pre.6, MP_UI_FEATURE_COLLECTIONS): the same list for commands (Places, Actions): it opens on the
 * choice whose value is *value (the first one when none matches), and Accept returns true for every pick, also of
 * the choice it opened on, with the picked value in *value. */
MP_UI_API bool mp_ui_menu_dialog(mp_ui *ui, const char *key, bool *open, const char *title, int *value,
                                 const mp_ui_choice *choices, unsigned count);

/* ---- Legend bar: the actions the focused element and its ancestors handle,
 * with their button glyphs, right-aligned. The legends themselves come from
 * mp_ui_handles(); only the arrangement is chosen here. ---- */
typedef enum mp_ui_legend_layout {
  MP_UI_LEGEND_COMPACT = 0, /* items sized to their text (app screens) */
  MP_UI_LEGEND_SLOTS = 1,   /* equal slots across the legend-slots width (settings pages) */
  /* 2.0.0-pre.8: items sized to their text, as tall as their content and centred on one line with the glyphs, for
   * strips that set their own padding (the image viewer, drawers). */
  MP_UI_LEGEND_INLINE = 2,
} mp_ui_legend_layout;

typedef struct mp_ui_legend_props {
  uint32_t size; /* sizeof(mp_ui_legend_props); 0 is accepted for literals */
  uint8_t layout; /* mp_ui_legend_layout */
} mp_ui_legend_props;

/* props may be NULL (compact). */
MP_UI_API void mp_ui_legend_bar(mp_ui *ui, const char *key, const mp_ui_legend_props *props);

/* ---- Toasts (2.0.0-pre.5, MP_UI_FEATURE_OVERLAYS) ----
 * Short messages in the upper right corner, above everything else on the screen, that never take focus. A stack
 * shows at most three at a time and queues up to eight; each stays for its duration once it is shown, then fades out
 * and the next one moves up. A toast equal to one already on the stack (type, text and icon) is dropped. */
typedef enum mp_ui_toast_type {
  MP_UI_TOAST_NEUTRAL = 0,
  MP_UI_TOAST_INFO,
  MP_UI_TOAST_ALERT,
  MP_UI_TOAST_WARNING,
  MP_UI_TOAST_ERROR,
} mp_ui_toast_type;

enum { MP_UI_TOAST_TEXT_MAX = 384, MP_UI_TOAST_ICON_SIZE = 32, MP_UI_TOAST_VISIBLE = 3, MP_UI_TOAST_QUEUE = 8 };

typedef struct mp_ui_toast {
  uint32_t size;        /* sizeof(mp_ui_toast); 0 is accepted for literals */
  uint8_t type;         /* mp_ui_toast_type; the colour of its accent and glyph */
  const char *message;  /* UTF-8, at most MP_UI_TOAST_TEXT_MAX bytes after leading spaces; copied */
  const uint8_t *icon;  /* optional MP_UI_TOAST_ICON_SIZE squared alpha mask, drawn in the accent colour; copied.
                         * NULL shows the type's glyph (none for NEUTRAL). */
  uint32_t duration_ms; /* 0: 2 s for up to 16 characters, 25 ms more per character, at most 5 s */
} mp_ui_toast;

typedef struct mp_ui_toast_stack_props {
  uint32_t size; /* sizeof(mp_ui_toast_stack_props); 0 is accepted for literals */
  int top;       /* logical pixels kept free above the stack, for example a status bar; 0 = the margin */
} mp_ui_toast_stack_props;

/* Queues a toast on the stack named key. Callable at any time, also outside a declaration (a host posts from its
 * events); the stack shows it on its next declaration. Returns false for an invalid toast, a duplicate or a full
 * queue. */
MP_UI_API bool mp_ui_toast_post(mp_ui *ui, const char *key, const mp_ui_toast *toast);
/* Toasts shown and queued on the stack. */
MP_UI_API unsigned mp_ui_toast_count(const mp_ui *ui, const char *key);
/* Removes every toast of the stack at once, without fading. */
MP_UI_API void mp_ui_toast_clear(mp_ui *ui, const char *key);
/* Declares the stack: a layer over the whole output (style.layer = MP_UI_LAYER_TOAST). Declare it last, at the
 * root, every frame; while nothing is shown it adds no pixels. props may be NULL. */
MP_UI_API void mp_ui_toast_stack(mp_ui *ui, const char *key, const mp_ui_toast_stack_props *props);

/* ---- Hud (2.0.0-pre.5, MP_UI_FEATURE_OVERLAYS) ----
 * A level indicator for volume or brightness: label, track and percentage in a 380x54 panel that slides down from
 * the top edge (in the toast layer, never focused). The host sets *visible when the level changes; the Hud clears
 * it after hide_after_ms without a change and slides away. A new value restarts the time and moves the fill. */
typedef enum mp_ui_hud_kind { MP_UI_HUD_VOLUME = 0, MP_UI_HUD_BRIGHTNESS } mp_ui_hud_kind;

typedef struct mp_ui_hud_props {
  uint32_t size;          /* sizeof(mp_ui_hud_props); 0 is accepted for literals */
  uint8_t kind;           /* mp_ui_hud_kind: the label */
  int value, minimum, maximum;
  uint32_t hide_after_ms; /* 0 = 2 s */
  int x;                  /* logical pixels from the left edge; 0 = 96 */
} mp_ui_hud_props;

/* Declare it at the root, every frame, after the page (before or after a toast stack). */
MP_UI_API void mp_ui_hud(mp_ui *ui, const char *key, bool *visible, const mp_ui_hud_props *props);

/* ---- StatusBar (2.0.0-pre.26, MP_UI_FEATURE_STATUS_BAR) ----
 * The system tray: a row at the top right with the host's status items. Reserved items (battery, Wi-Fi, clock) sit
 * at the right in the caller's order and keep the width of their widest text (reserve), so a changing value never
 * moves its neighbours. Extra items (task progress, app items, readouts) go to their left, newest first, while the
 * row stays within max_width; the rest wait hidden until space frees. An item that appears or goes slides in or out
 * by its own width (out-cubic over transition_ms), clipped. Text is MD in fg; ALERT draws it in danger, SELECTED in
 * accent. The host draws the icons (an image each, shown at its own size) and owns blink and glyph choice. The row
 * has no background: declare it on a transparent output or over the page.
 * 2.0.0-pre.30 (MP_UI_FEATURE_STATUS_METERS): instead of an image, an item can carry a meter, the battery or Wi-Fi
 * pixel art (Pixelarticons) that UI 2 draws from plain values in the theme's icon palette. The host still owns the
 * timing: it passes the blink and fade step of each moment. */
typedef enum mp_ui_status_meter {
  MP_UI_STATUS_METER_NONE = 0,
  MP_UI_STATUS_METER_BATTERY, /* glyph_size + 8 wide; level = filled bars 0-3 */
  MP_UI_STATUS_METER_WIFI,    /* glyph_size + 2 wide; level = lit arcs 0-3 */
  MP_UI_STATUS_METER_USB      /* 2.3.0 (MP_UI_FEATURE_RAIL_LIST): a cable connection, glyph_size + 2 wide */
} mp_ui_status_meter;

typedef enum mp_ui_status_meter_state {
  MP_UI_STATUS_METER_NORMAL = 0,
  MP_UI_STATUS_METER_ALERT,   /* battery: the whole glyph in danger (critical) */
  MP_UI_STATUS_METER_BLANK,   /* battery: nothing drawn, the item keeps its width (the off half of a blink) */
  MP_UI_STATUS_METER_JOINING, /* Wi-Fi: arcs up to level lit, the arc at level fading in by stage 0-4 */
  MP_UI_STATUS_METER_OFFLINE  /* Wi-Fi: unlit arcs crossed by a slash */
} mp_ui_status_meter_state;
typedef enum mp_ui_status_tone {
  MP_UI_STATUS_TONE_NORMAL = 0,
  MP_UI_STATUS_TONE_ALERT,
  MP_UI_STATUS_TONE_SELECTED
} mp_ui_status_tone;

typedef struct mp_ui_status_item {
  uint32_t size;            /* sizeof(mp_ui_status_item); 0 is accepted for literals */
  const char *key;          /* stable identity of the item, e.g. "battery" */
  const char *text;         /* NULL or "" = icon only */
  const char *reserve;      /* reserved items: the widest text, e.g. "100%"; NULL = text */
  const mp_ui_image *icon;  /* NULL = text only; drawn right of the text */
  uint8_t tone;             /* mp_ui_status_tone, for the text */
  uint8_t reserved;         /* 1 = reserved item (right side, keeps its width), 0 = extra item */
  uint8_t visible;          /* 0 = slides out (or stays out) */
  /* ---- 2.0.0-pre.27 (MP_UI_FEATURE_STATUS_GLYPHS) ---- */
  uint16_t glyph;           /* mp_ui_icon_id drawn in the tone colour at props.glyph_size, when icon is NULL; 0 = none */
  /* ---- 2.0.0-pre.30 (MP_UI_FEATURE_STATUS_METERS) ---- */
  uint8_t meter;            /* mp_ui_status_meter, drawn when icon is NULL (before glyph); 0 = none */
  uint8_t meter_level;      /* 0-3 */
  uint8_t meter_state;      /* mp_ui_status_meter_state */
  uint8_t meter_stage;      /* MP_UI_STATUS_METER_JOINING: fade step 0-4 of the arc at level */
  /* The theme's icon palette, 13 colours 0xRRGGBB (index 0 unused: transparent; unlit arcs 3, lit art 5, the
   * offline slash 6, fade steps 12, 11, 10). NULL = the Storm palette. It and the item array stay valid until the
   * next declaration, as image pixels do: the meter is painted from them at render. */
  const uint32_t *meter_palette;
} mp_ui_status_item;

typedef struct mp_ui_status_bar_props {
  uint32_t size;            /* sizeof(mp_ui_status_bar_props); 0 is accepted for literals */
  int margin_top;           /* logical pixels; 0 = 10 */
  int margin_right;         /* logical pixels; 0 = 10 */
  int gap;                  /* between items and between text and icon; 0 = 18 */
  int max_width;            /* row budget for all shown items; 0 = 640 */
  uint32_t transition_ms;   /* slide time; 0 = 800 */
  uint8_t reduced_motion;   /* 1 = items appear and go at once */
  /* ---- 2.0.0-pre.27 (MP_UI_FEATURE_STATUS_GLYPHS) ---- */
  int glyph_size;           /* logical pixels of a glyph's square; 0 = 30 */
} mp_ui_status_bar_props;

/* Declare it every frame, as a child of a box as wide as the output (it grows to that width and aligns right). At
 * most 16 items; props may be NULL. */
MP_UI_API void mp_ui_status_bar(mp_ui *ui, const char *key, const mp_ui_status_item *items, unsigned count,
                                const mp_ui_status_bar_props *props);

/* BatteryMeter (2.14.0, MP_UI_FEATURE_BATTERY_METER): the status bar's battery art on its own, for a screen about
 * the battery (the charging screen). A square of 48 logical pixels times `scale`, nearest-neighbour, so the art stays
 * the tray's pixel art at any whole size. The host decides each moment's level and blink, as for the tray's meter.
 * 2.14.1+: the meter keeps a copy of what it paints, so props may be a compound literal (2.14.0 painted from props at
 * render: keep them valid until the next declaration there). */
typedef struct mp_ui_battery_meter_props {
  uint32_t size;            /* sizeof(mp_ui_battery_meter_props); 0 is accepted for literals */
  uint8_t level;            /* filled bars 0-3 */
  uint8_t state;            /* mp_ui_status_meter_state: NORMAL, ALERT (all in danger) or BLANK (keeps its size) */
  uint8_t scale;            /* 48 px times scale; 0 = 1 */
  const uint32_t *palette;  /* the theme's 13 icon colours 0xRRGGBB, as the tray's meter_palette; NULL = Storm */
} mp_ui_battery_meter_props;
MP_UI_API void mp_ui_battery_meter(mp_ui *ui, const char *key, const mp_ui_battery_meter_props *props);

/* ---- Backdrop (MP_UI_FEATURE_OVERLAYS): a blurred copy of the screen below a modal, as the MinPocket power dialog
 * and task switcher show it. The host captures the screen once when the modal opens and passes it here; the
 * component copies it, blurs the copy once, and fades the blurred copy in over the sharp one. ---- */
typedef struct mp_ui_backdrop_props {
  uint32_t size;              /* sizeof(mp_ui_backdrop_props); 0 is accepted for literals */
  const mp_ui_image *source;  /* the screen below in output pixels, opaque (its alpha is ignored); copied again only
                               * when its pixels pointer, size or generation changes. NULL declares nothing. */
  uint8_t blur;               /* box blur radius in output pixels; 0 = 6 */
  /* 2.8.0: a host that composes pictures (MP_UI_EXTERNAL_PICTURES) and made both copies itself (a GPU) names them
   * here: the screen below and the same blurred with the radius above, as picture handles (mp_ui_picture). Then
   * nothing is copied or blurred here and source may be NULL; without external pictures source is used. */
  uint32_t sharp, blurred;
} mp_ui_backdrop_props;

/* Fills the open element (declare it first in a stack) with one opaque image: the copy of the source at once, then
 * (from the next step) a crossfade to the blurred copy over 500 ms, composed from the cached copies so the output is
 * never read back. The copies are freed about a second after the backdrop was last declared. */
MP_UI_API void mp_ui_backdrop(mp_ui *ui, const char *key, const mp_ui_backdrop_props *props);

/* ---- Action dialog (MP_UI_FEATURE_OVERLAYS): a title, a message and up to three actions on A, X and B, with their
 * button legends, as the MinPocket power dialog. B closes it; A and X are returned to the caller, which may show a
 * pending state (no legends, the buttons ignored) while it carries the action out. ---- */
typedef enum mp_ui_dialog_choice {
  MP_UI_DIALOG_NONE = 0,
  MP_UI_DIALOG_ACCEPT,    /* A (the confirm button) */
  MP_UI_DIALOG_ALTERNATE, /* X */
  MP_UI_DIALOG_BACK,      /* B (the cancel button); the dialog clears *open */
} mp_ui_dialog_choice;

typedef struct mp_ui_action_dialog_props {
  uint32_t size;          /* sizeof(mp_ui_action_dialog_props); 0 is accepted for literals */
  const char *title, *message;
  const char *accept, *alternate, *back; /* legends; NULL hides one and ignores its button */
  bool pending;           /* an action is under way: no legends, every button ignored */
  const mp_ui_backdrop_props *backdrop;  /* NULL: the usual scrim */
} mp_ui_action_dialog_props;

/* Returns the button taken this declaration (mp_ui_dialog_choice), MP_UI_DIALOG_NONE otherwise. */
MP_UI_API int mp_ui_action_dialog(mp_ui *ui, const char *key, bool *open, const mp_ui_action_dialog_props *props);

/* ---- Task switcher (MP_UI_FEATURE_OVERLAYS): the open applications as a row of icons with the selected one's
 * name and state above, as the MinPocket task manager. Left/Up and Right/Down move with wraparound; A switches, X
 * closes, Y stops a background job, X while the host reports SELECT held force-closes, B goes back (and clears
 * *open). Each legend appears only when the selected task allows it. ---- */
enum {
  MP_UI_TASK_CLOSABLE = 1u << 0,  /* X closes it */
  MP_UI_TASK_STOPPABLE = 1u << 1, /* Y stops its background job */
  MP_UI_TASK_FORCEABLE = 1u << 2, /* SELECT+X force-closes it */
};

typedef struct mp_ui_task {
  uint32_t size;            /* sizeof(mp_ui_task); 0 is accepted for literals */
  const char *title;        /* NULL or "": the switcher's title stands in */
  const char *status;       /* shown after the name, "Scraper (45%)"; NULL: none */
  const mp_ui_image *icon;  /* ARGB; fitted into 56x56 (whole multiples when smaller); NULL draws the initial */
  const char *accept;       /* this task's A legend in place of the switcher's ("Open"); "" hides A; NULL keeps it */
  uint8_t flags;            /* MP_UI_TASK_* */
} mp_ui_task;

typedef enum mp_ui_task_action {
  MP_UI_TASK_NONE = 0,
  MP_UI_TASK_SWITCH,
  MP_UI_TASK_CLOSE,
  MP_UI_TASK_STOP,
  MP_UI_TASK_FORCE,
  MP_UI_TASK_BACK,
} mp_ui_task_action;

typedef struct mp_ui_task_switcher_props {
  uint32_t size;          /* sizeof(mp_ui_task_switcher_props); 0 is accepted for literals */
  const char *title;      /* name for a task without one */
  const char *accept, *close, *stop, *force, *back; /* legends; NULL hides one and ignores its button */
  bool select_held;       /* the host's SELECT state: X force-closes instead of closing */
  const mp_ui_backdrop_props *backdrop; /* NULL: the usual scrim */
} mp_ui_task_switcher_props;

/* *selected is the selected task (kept in range). Returns the action taken this declaration (mp_ui_task_action);
 * every action but MP_UI_TASK_BACK refers to *selected and leaves *open to the caller. */
MP_UI_API int mp_ui_task_switcher(mp_ui *ui, const char *key, bool *open, unsigned *selected, const mp_ui_task *tasks,
                                  unsigned count, const mp_ui_task_switcher_props *props);

/* ---- TextField and Keyboard (MP_UI_FEATURE_TEXT_INPUT) ---- */

typedef enum mp_ui_text_kind {
  MP_UI_TEXT_PLAIN = 0,
  MP_UI_TEXT_PASSWORD, /* shown as '*'; Select held reveals it in the keyboard; no copy, cut or suggestions */
  MP_UI_TEXT_PIN,      /* digits only, on the number pad; shown as '*' */
} mp_ui_text_kind;

typedef struct mp_ui_text_field_props {
  uint32_t size;           /* sizeof(mp_ui_text_field_props); 0 is accepted for literals */
  uint8_t kind;            /* mp_ui_text_kind */
  bool select_all;         /* the keyboard opens with the whole text selected, so typing replaces it */
  bool disabled;           /* shown, focusable, but does not open */
  const char *title;       /* over the text in the keyboard; NULL = "PocketKeys" */
  const char *confirm;     /* Start's legend; NULL = "Done" */
  const char *placeholder; /* the row's value while the text is empty */
  const char *info;        /* text of the row's Info dialog (Y); NULL = no Info */
  /* Called on Start with the edited text: NULL commits it; a message keeps the keyboard open and shows it. */
  const char *(*validate)(void *user, const char *text);
  void *user;
  const char *cancel;      /* 2.7.0: B's legend; NULL = "Cancel" */
} mp_ui_text_field_props;

/* A settings row with the text as its value. Accept opens the Keyboard (PocketKeys) as a modal layer docked at the
 * bottom with the text in a panel above it; Start commits (after validate) and B cancels, and focus returns to the
 * row. text is written only when committed, as UTF-8 of at most capacity - 1 bytes (255 at most). Returns true once,
 * when it was committed. Hosts feed SELECT, L2 and R2 as well as the usual actions; the keyboard's own help (Select)
 * lists its buttons. */
MP_UI_API bool mp_ui_text_field(mp_ui *ui, const char *key, const char *label, char *text, size_t capacity,
                                const mp_ui_text_field_props *props);

/* ---- Date and time picker (2.4.0, MP_UI_FEATURE_DATETIME) ----
 * A date or a time entered field by field: Left/Right move between the fields, Up/Down step the focused field (with
 * the engine's hold-to-repeat) and wrap inside it, A or Start sets, B cancels. The picker only ever shows a valid
 * value inside min..max. UI 2 holds the value only: no time zone, clock or seconds. */

/* A date and a time of day, proleptic Gregorian. A plain value: it has no size field and never grows. */
typedef struct mp_ui_datetime {
  int16_t year;   /* 1970..9999 */
  uint8_t month;  /* 1..12 */
  uint8_t day;    /* 1..the month's length */
  uint8_t hour;   /* 0..23; 12-hour is display only */
  uint8_t minute; /* 0..59 */
} mp_ui_datetime;

typedef enum mp_ui_datetime_mode {
  MP_UI_DATETIME_DATE = 0, /* year, month, day; hour and minute are kept as they are */
  MP_UI_DATETIME_TIME,     /* hour, minute (and AM/PM with hour12); the date is kept as it is */
} mp_ui_datetime_mode;

typedef struct mp_ui_datetime_props {
  uint32_t size;       /* sizeof(mp_ui_datetime_props); 0 is accepted for literals */
  uint8_t mode;        /* mp_ui_datetime_mode */
  bool hour12;         /* 12-hour display with an AM/PM field; the value stays 24-hour */
  bool disabled;       /* the row is shown and focusable but does not open */
  const char *title;   /* the picker's title; NULL = "Date" or "Time" by mode */
  const char *confirm; /* the A legend; NULL = "Set" */
  const char *info;    /* text of the row's Info dialog (Y); NULL = no Info */
  mp_ui_datetime min;  /* earliest value; all zero = 1970-01-01 00:00 */
  mp_ui_datetime max;  /* latest value; all zero = 9999-12-31 23:59 */
  /* Called on commit with the value: NULL commits it; a message keeps the picker open and shows it (one line, the
   * first 39 bytes). */
  const char *(*validate)(void *user, const mp_ui_datetime *value);
  void *user;
} mp_ui_datetime_props;

/* A settings row with the formatted value (mp_ui_datetime_format). Accept opens the picker as a modal layer; A or
 * Start commits (after the range and validate), B cancels, and focus returns to the row. *value is written only when
 * committed, and only the mode's part of it. Returns true once, when it was committed. */
MP_UI_API bool mp_ui_datetime_field(mp_ui *ui, const char *key, const char *label, mp_ui_datetime *value,
                                    const mp_ui_datetime_props *props);

/* The picker without a row: while *open it shows the picker; commit returns true once; commit and cancel clear *open
 * and give focus back. *value is read when it opens and written only when committed. props may be NULL (a date). */
MP_UI_API bool mp_ui_datetime_dialog(mp_ui *ui, const char *key, bool *open, mp_ui_datetime *value,
                                     const mp_ui_datetime_props *props);

/* The text a row shows: "2026-12-10" in date mode, "14:05" or "2:05 PM" in time mode. props may be NULL (a date).
 * Writes at most capacity bytes with a terminating zero and returns the full length, as snprintf does. */
MP_UI_API int mp_ui_datetime_format(const mp_ui_datetime *value, const mp_ui_datetime_props *props, char *out,
                                    size_t capacity);

/* ---- Collections (2.0.0-pre.6, MP_UI_FEATURE_COLLECTIONS) ---- */

/* EmptyState: an icon, a title and a hint, centred in the space it is given (an empty folder, no screenshots yet). */
typedef struct mp_ui_empty_state_props {
  uint32_t size;     /* sizeof(mp_ui_empty_state_props); 0 is accepted for literals */
  uint16_t icon;     /* mp_ui_icon_id; 0 = none */
  const char *title; /* wraps, centred */
  const char *hint;  /* wraps; NULL = none */
} mp_ui_empty_state_props;

MP_UI_API void mp_ui_empty_state(mp_ui *ui, const char *key, const mp_ui_empty_state_props *props);

/* List: a column of rows for long collections. The list is one focusable element that keeps *focused (the focused
 * row's index) itself, and declares only the rows that fit: row(ui, index, user) is called for each of them, inside a
 * row box the list has opened and lit, so a folder of thousands of entries costs the same as a page of them. It
 * scrolls by whole rows to keep *focused in view and shows a scrollbar when not every row fits. Up and Down move (the
 * engine repeats them while held); on the first or last row they are left to the screen, so focus can move on, unless
 * wrap is set. */
typedef void (*mp_ui_list_row_fn)(mp_ui *ui, unsigned index, void *user);
/* Declares the list's own further actions for the focused row with mp_ui_handles()/mp_ui_took(): the list element is
 * the one open (X to mark, Y for actions...). */
typedef void (*mp_ui_list_actions_fn)(mp_ui *ui, unsigned focused, void *user);
/* 2.10.0 (MP_UI_FEATURE_SKIP_DISABLED): whether row or tile index can be focused, with the row or cell callback's
 * user; called for any index, also outside the view. */
typedef bool (*mp_ui_enabled_fn)(unsigned index, void *user);

/* Which buttons move a list by a page (the rows that fit). */
typedef enum mp_ui_list_pages {
  MP_UI_LIST_PAGES_NONE = 0,
  MP_UI_LIST_PAGES_SHOULDERS = 1, /* L1/R1 */
  MP_UI_LIST_PAGES_TRIGGERS = 2,  /* L2/R2, for screens whose shoulders switch panes */
} mp_ui_list_pages;

typedef struct mp_ui_list_props {
  uint32_t size;                        /* sizeof(mp_ui_list_props); 0 is accepted for literals */
  uint8_t row_height;                   /* mp_ui_size; 0 = MP_UI_SZ_ROW_LIST */
  uint8_t gap;                          /* mp_ui_space between rows; 0 = none */
  bool wrap; /* deprecated in 2.0.0-pre.21: a list always wraps Up/Down at its ends (it never leaves by spatial move) */
  uint8_t pages;                        /* mp_ui_list_pages; true = MP_UI_LIST_PAGES_SHOULDERS */
  const char *accept;                   /* Accept's legend on a row; NULL: the list leaves Accept to the screen */
  mp_ui_list_actions_fn actions;        /* may be NULL */
  void *actions_user;
  const mp_ui_empty_state_props *empty; /* shown when count is 0; NULL = nothing */
  bool stripes;                         /* alternate row backgrounds */
  bool scroll_titles;                   /* Left/Right scroll the focused row's ListItem title two characters at a
                                         * time, as far as its end, in place of moving focus; it starts over when
                                         * focus moves to another row or leaves the list */
  /* 2.10.0 (MP_UI_FEATURE_SKIP_DISABLED): rows it returns false for are never focused: Up/Down and pages go past
   * them, *focused is moved off them (to the next enabled row, else the one before), and Accept is not taken there;
   * a list with no enabled row is not focusable. NULL = every row can be focused (ListItem's disabled only dims). */
  mp_ui_enabled_fn enabled;
} mp_ui_list_props;

/* *focused is kept in range (0 when count is 0). Returns true on the declaration where Accept was taken on the row
 * *focused (only with props->accept). props may be NULL. */
MP_UI_API bool mp_ui_list(mp_ui *ui, const char *key, unsigned count, unsigned *focused, mp_ui_list_row_fn row,
                          void *user, const mp_ui_list_props *props);

/* ListItem: the usual content of a list row: an icon or a small image, the title (one line, ellipsis) and a detail
 * on the right (a size, a date). selected marks the row for multi-select: a check in place of the icon and the title
 * in the success colour. Call it only inside a row callback of mp_ui_list(); it takes the row's focus look. */
typedef struct mp_ui_list_item_props {
  uint32_t size;            /* sizeof(mp_ui_list_item_props); 0 is accepted for literals */
  uint16_t icon;            /* mp_ui_icon_id; 0 = none */
  const mp_ui_image *image; /* ARGB, fitted into the icon cell, in place of icon; NULL = none */
  const char *title;
  const char *detail;       /* NULL = none */
  bool selected;
  bool disabled;            /* dimmed */
  uint16_t detail_width;    /* logical pixels kept for the detail, right-aligned, so titles line up; 0 = its own width */
  uint16_t title_skip;      /* characters left out at the start of the title, to scroll a long name into view (the
                             * list's scroll_titles does this for the focused row and wins over it there) */
} mp_ui_list_item_props;

MP_UI_API void mp_ui_list_item(mp_ui *ui, const mp_ui_list_item_props *props);

/* Progress: a bar for a known amount (percent 0-100), or a busy bar (percent < 0) whose segment sweeps back and forth.
 * style may set the width (default: grow); the height is the slider track's. While busy, the engine declares again
 * about 30 times a second; with reduced motion the segment stays still in the middle. */
MP_UI_API void mp_ui_progress(mp_ui *ui, const char *key, int percent, const mp_ui_style *style);

/* ---- Progress view (2.5.0, MP_UI_FEATURE_PROGRESS_VIEW): the middle of a screen for a long task (a restore, an
 * update), centred in the space it is given: a picture, the title (the step, or the result), a muted subtitle, then
 * while running the bar, the percentage and a hint, and when done or failed a message and a button. The screen keeps
 * its own tray, legend bar and Back. ---- */
typedef enum mp_ui_progress_state {
  MP_UI_PROGRESS_RUNNING = 0, /* the bar, the percentage and the hint */
  MP_UI_PROGRESS_DONE,        /* the message and the button */
  MP_UI_PROGRESS_FAILED,      /* the message in the danger colour and the button */
} mp_ui_progress_state;

typedef struct mp_ui_progress_view_props {
  uint32_t size;            /* sizeof(mp_ui_progress_view_props); 0 is accepted for literals */
  uint8_t state;            /* mp_ui_progress_state */
  const mp_ui_image *image; /* above the title at its own size times the UI scale; NULL = none */
  const char *title;        /* "Writing system", "Restored" */
  const char *subtitle;     /* muted, under the title ("Version 0.1.0"); NULL = none */
  int percent;              /* RUNNING: 0-100 shows the bar and the percentage; < 0 a busy bar and no percentage */
  const char *hint;         /* RUNNING: muted, under the percentage ("Keep the device on."); NULL = none */
  const char *message;      /* DONE and FAILED: what happened and what to do now; wraps to 6 lines (2.17.0, was
                             * 3), then ends in "..."; NULL = none */
  const char *action;       /* DONE and FAILED: the button's label; NULL = no button */
} mp_ui_progress_view_props;

/* Returns true once when the button was pressed. While running the view holds focus and takes no buttons (Back and
 * the rest go to the screen); when the state changes to done or failed, focus moves to the button. props may be NULL
 * (an empty running view). */
MP_UI_API bool mp_ui_progress_view(mp_ui *ui, const char *key, const mp_ui_progress_view_props *props);

/* ---- Step dots (2.9.0, MP_UI_FEATURE_STEP_DOTS): a row of small squares that says where a screen is in a short
 * sequence (steps), or that something is working (busy). The current dot is a wider bar in the accent colour, the
 * others the track colour; sizes come from the space scale (dot 3, gap 4, bar 3 + 1.5). Never focusable, takes no
 * input, has no labels. The host places it: in the footer row left of the legend bar, or centred under a title. ---- */
typedef enum mp_ui_step_dots_mode {
  MP_UI_STEP_DOTS_STEPS = 0, /* count dots, current lit; a change of current slides the bar (base duration, eased) */
  MP_UI_STEP_DOTS_BUSY,      /* three dots, the lit one moving 1-2-3 every 400 ms, not tied to progress; with reduced
                              * motion the middle one stays lit and nothing moves */
} mp_ui_step_dots_mode;

typedef struct mp_ui_step_dots_props {
  uint32_t size;   /* sizeof(mp_ui_step_dots_props); 0 is accepted for literals */
  uint8_t mode;    /* mp_ui_step_dots_mode */
  uint8_t count;   /* STEPS: how many dots; 0 draws nothing */
  uint8_t current; /* STEPS: the lit dot, 0-based (clamped to count - 1) */
} mp_ui_step_dots_props;

/* props may be NULL (nothing drawn: steps with no dots). The engine wakes only while the bar slides or, in busy mode
 * without reduced motion, once per step. */
MP_UI_API void mp_ui_step_dots(mp_ui *ui, const char *key, const mp_ui_step_dots_props *props);

/* ---- Choice cards (2.10.0, MP_UI_FEATURE_CHOICE_CARDS): a centred row of 2 to 4 square cards for a choice a screen
 * asks once (where to run, install or not). Each card: a picture or icon, a title (MD), up to two lines (SM, info
 * colour) and a tag (SM, "Recommended"). The focused card is the light block (focus colours); the others are the
 * surface colour; a disabled card is dimmed and never focused. Left/Right move between enabled cards and stop at the
 * ends; Up/Down leave the row by the engine's spatial focus; Accept on a card returns true.
 * Short texts only (owner, 2.17.0): at 960x720 a title fits 15 / 9 / 6 characters and a line or tag 21 / 12 / 8 with
 * 2 / 3 / 4 cards; longer ones end in "...". Write texts that fit the count; a choice that needs more words belongs
 * in a list. ---- */
typedef struct mp_ui_choice_card {
  const mp_ui_image *image;         /* over the title, at its size times the UI scale; NULL = icon or nothing */
  const mp_ui_image *image_focused; /* drawn in place of image on the focused card (a dark variant); NULL = image */
  uint16_t icon;                    /* mp_ui_icon_id, used when image is NULL; 0 = none */
  const char *title;                /* one line, ellipsis */
  const char *lines[2];             /* NULL = none */
  const char *tag;                  /* NULL = none */
  bool disabled;
} mp_ui_choice_card;

typedef struct mp_ui_choice_cards_props {
  uint32_t size;      /* sizeof(mp_ui_choice_cards_props); 0 is accepted for literals */
  const char *accept; /* Accept's legend on a card; NULL = "Choose" */
  uint16_t edge;      /* a card's side in logical pixels (squares); 0 = flexible (2.11.0): the cards share the row's width and are as tall as their content */
} mp_ui_choice_cards_props;

/* count is 1 to 4 (more are not shown). *focused is the focused card, kept on an enabled one (the screen keeps it
 * between visits). Returns true on the declaration where Accept was taken on card *focused. props may be NULL. */
MP_UI_API bool mp_ui_choice_cards(mp_ui *ui, const char *key, const mp_ui_choice_card *cards, unsigned count,
                                  unsigned *focused, const mp_ui_choice_cards_props *props);

/* ---- Step page (2.10.0, MP_UI_FEATURE_STEP_PAGE): a full-screen page of a short sequence (a first-run wizard, an
 * installer): an optional header (icon and title), a centred column (logo, title, busy dots, picture, lines, status),
 * an optional body the screen declares between begin and end (a list, rows, choice cards), and a footer with the step
 * dots on the left and the legend bar on the right. The page is focusable and a focus group that wraps Up/Down; while
 * it holds focus itself and its body has something focusable, focus moves into the body. Accept, Back and Info are
 * handled on the page when their legend is set, so a body element that takes the action itself wins. ---- */
typedef struct mp_ui_step_line {
  const char *text;
  uint8_t type; /* MP_UI_T_SM, _MD, _LG, _XL or _2XL (LG and XL since 2.11.0); 0 = MD */
  uint8_t tone; /* colour role (MP_UI_C_FG, _INFO, _SUCCESS, _DANGER, _FG_MUTED); 0 = FG */
} mp_ui_step_line;

typedef struct mp_ui_step_page_props {
  uint32_t size;                  /* sizeof(mp_ui_step_page_props); 0 is accepted for literals */
  const char *title;              /* LG: in the header when it has an icon, else centred in the column */
  uint16_t icon;                  /* header icon (mp_ui_icon_id), info colour; 0 = none */
  const mp_ui_image *icon_image;  /* header icon as a picture, in place of icon; NULL = none */
  const mp_ui_image *logo;        /* top of the column; not shown with a body */
  bool busy;                      /* busy step dots under the title */
  const mp_ui_image *picture;     /* in the column, at its size times the UI scale; NULL = none */
  const mp_ui_step_line *lines;   /* centred, in order */
  uint8_t line_count;             /* at most 8 */
  const char *status;             /* last in the column, small and subtle; NULL = none */
  bool body;                      /* the screen declares a body: the column fits at the top and the body, a scrolling
                                   * region (2.11.0), takes the rest down to the footer; false = the column is centred
                                   * on the page. Keep the column short with a body (it is cut, never pushes the footer) */
  uint8_t steps, step;            /* footer step dots: count and current; steps 0 = none */
  const char *accept, *back, *info; /* legends of the actions the page takes; NULL = not taken */
  /* 2.11.0 (MP_UI_FEATURE_LAYOUT_CHECK): the first lines_beside lines sit side by side in one centred row, on a
   * common baseline (a clock and its date); 0 or 1 = every line on its own row */
  uint8_t lines_beside;
  /* 2.13.0 (MP_UI_FEATURE_STEP_ICON): a UI 2 icon as the column's picture (a done check), in place of picture: 192
   * logical pixels square (8 times the icon grid) in colour role picture_tone (MP_UI_C_SUCCESS, _INFO, _DANGER, ...;
   * 0 = FG); 0 = none. It follows the icon source, like every icon. */
  uint16_t picture_icon;
  uint8_t picture_tone;
} mp_ui_step_page_props;

typedef enum mp_ui_step_event {
  MP_UI_STEP_NONE = 0,
  MP_UI_STEP_ACCEPT,
  MP_UI_STEP_BACK,
  MP_UI_STEP_INFO,
} mp_ui_step_event;

/* Opens the page; the body (if props->body) follows; mp_ui_step_page_end() closes it and declares the footer.
 * Returns the action the page took on this declaration. props may be NULL (an empty page). */
MP_UI_API mp_ui_step_event mp_ui_step_page_begin(mp_ui *ui, const char *key, const mp_ui_step_page_props *props);
MP_UI_API void mp_ui_step_page_end(mp_ui *ui);

/* ---- Icon beside text (2.13.0, MP_UI_FEATURE_ICON_TEXT): an icon and one line of text in a row, the icon as tall as
 * the text's capitals and centred on them in every face (a title with its icon). Every icon beside text follows this
 * rule; the layout check reports a pair that does not (MP_UI_LAYOUT_ICON_TEXT). ---- */
typedef struct mp_ui_icon_text_props {
  uint32_t size;   /* sizeof(mp_ui_icon_text_props); 0 is accepted for literals */
  uint8_t type;    /* the text's type token; 0 = MD */
  uint8_t fg;      /* colour role of both; 0 = inherited */
  uint8_t icon_fg; /* colour role of the icon; 0 = fg */
  bool grow;       /* the row takes the width it is given (the text is cut with an ellipsis); false = its own width */
} mp_ui_icon_text_props;

/* icon 0 = the text alone. props may be NULL. */
MP_UI_API void mp_ui_icon_text(mp_ui *ui, const char *key, uint16_t icon, const char *text,
                               const mp_ui_icon_text_props *props);

/* Spinner: eight pixel cells around a square, one lit cell going round, ten steps a second. style may set fg (the
 * lit cell's colour). */
MP_UI_API void mp_ui_spinner(mp_ui *ui, const char *key, const mp_ui_style *style);

/* Text dialog (2.0.0-pre.6, MP_UI_FEATURE_COLLECTIONS): the TextField's keyboard on its own, for an action that edits
 * text without a row (Rename in a file list). While *open it shows the keyboard as a modal layer with label over the
 * text; Start commits (after props->validate) and returns true once, B cancels; both clear *open and give focus back.
 * text is read when it opens and written only when committed. props may be NULL; the row fields (placeholder, info,
 * disabled) are ignored. */
MP_UI_API bool mp_ui_text_dialog(mp_ui *ui, const char *key, bool *open, const char *label, char *text,
                                 size_t capacity, const mp_ui_text_field_props *props);

/* Pane (2.0.0-pre.6, MP_UI_FEATURE_COLLECTIONS): one side of a two-pane screen: a header with a glyph (the shoulder
 * button that selects the pane) and a title, a body the caller fills (usually a List), and a summary line under it.
 * The active pane's header uses the focus colours. */
typedef struct mp_ui_pane_props {
  uint32_t size;     /* sizeof(mp_ui_pane_props); 0 is accepted for literals */
  const char *title; /* one line, ellipsis */
  uint16_t glyph;    /* mp_ui_icon_id, for example MP_UI_GLYPH_L; 0 = none */
  bool active;
} mp_ui_pane_props;

MP_UI_API void mp_ui_pane_begin(mp_ui *ui, const char *key, const mp_ui_pane_props *props);
/* Closes the body and adds the summary line (NULL = none). */
MP_UI_API void mp_ui_pane_end(mp_ui *ui, const char *summary);

/* Screen (2.0.0-pre.6, MP_UI_FEATURE_COLLECTIONS): an app screen: its title at the top left (the system status bar
 * stays on the right), a content area the caller fills, a status line (a path, a notice) and the legend bar. */
typedef struct mp_ui_screen_props {
  uint32_t size;      /* sizeof(mp_ui_screen_props); 0 is accepted for literals */
  const char *title;
  const char *detail; /* 2.0.0-pre.7: muted text after the title, such as "3 of 12"; NULL = none */
  /* 2.0.0-pre.8: the title is a label in the system tray bar's row, in the tray's text size, and the screen has no
   * status line (mp_ui_screen_end() ignores status); the legend bar is inline with even space above and below. For
   * screens whose content is the point, such as a picture grid. */
  bool compact;
} mp_ui_screen_props;

MP_UI_API void mp_ui_screen_begin(mp_ui *ui, const char *key, const mp_ui_screen_props *props);
/* Closes the content area, then the status line (NULL = empty; none on a compact screen) and the legend bar. */
MP_UI_API void mp_ui_screen_end(mp_ui *ui, const char *status);

/* 2.0.0-pre.13 (MP_UI_FEATURE_SCREEN_TONE): the tone of a Screen's status line, for notices. NEUTRAL is the muted
 * colour mp_ui_screen_end() uses; the others use the theme's info, success, warning and danger colours. */
typedef enum mp_ui_tone {
  MP_UI_TONE_NEUTRAL = 0,
  MP_UI_TONE_INFO,
  MP_UI_TONE_SUCCESS,
  MP_UI_TONE_WARNING,
  MP_UI_TONE_DANGER,
} mp_ui_tone;

/* mp_ui_screen_end() with the status line in a tone (an unknown tone is NEUTRAL). */
MP_UI_API void mp_ui_screen_end_tone(mp_ui *ui, const char *status, mp_ui_tone tone);

/* Grid (2.0.0-pre.7, MP_UI_FEATURE_COLLECTIONS): a page of tiles for a collection of pictures (screenshots). Like the
 * List it is one focusable element that keeps *focused itself and declares only the tiles on the page: cell(ui,
 * index, user) is called for each of them inside a cell box the grid has opened, usually to declare a GridTile. The
 * page scrolls by whole rows to keep *focused in view, with a scrollbar when not every row fits. The D-pad moves
 * (Left/Right through the order, also across rows; Up/Down a row; Down into a short last row lands on the last tile)
 * and stops at the ends, where the direction is left to the screen. The cells are sized from the last layout, so the
 * first frame declares none and the grid is declared again at once. */
typedef void (*mp_ui_grid_cell_fn)(mp_ui *ui, unsigned index, void *user);

/* 2.0.0-pre.8: how the grid lays out its tiles. */
typedef enum mp_ui_grid_layout {
  MP_UI_GRID_PAGES = 0, /* rows x columns cells with room for a caption; the page moves by whole rows (pre.7) */
  /* Pictures only: the tiles fill the width at the picture's shape with gap between them (0 = MP_UI_SP_2_5), and the
   * grid scrolls by pixels to keep the focused row whole, so the next row shows in part. rows and captions are
   * ignored; the focus ring is drawn inside the focused picture; there is no scrollbar. The view reports every
   * tile that is at least partly in view. 2.0.0-pre.12: the scroll eases to the focused row (snappy spring) unless
   * motion is reduced, and the view follows the drawn position. */
  MP_UI_GRID_FLOW = 1,
} mp_ui_grid_layout;

/* What the grid showed in its last declaration: decode these tiles first, at this size. */
typedef struct mp_ui_grid_view {
  uint32_t size;               /* sizeof(mp_ui_grid_view); 0 is accepted */
  unsigned first, shown;       /* the tiles on the page: first .. first + shown - 1 */
  unsigned columns;
  int image_width, image_height; /* a tile's picture box in output pixels; 0 before the first layout */
} mp_ui_grid_view;

typedef struct mp_ui_grid_props {
  uint32_t size;                        /* sizeof(mp_ui_grid_props); 0 is accepted for literals */
  uint8_t columns;                      /* 0 = 4, at most 8 */
  uint8_t rows;                         /* rows on a page; 0 = 3, at most 6 */
  uint8_t gap;                          /* mp_ui_space between tiles; 0 = MP_UI_SP_6 */
  uint8_t aspect_width, aspect_height;  /* the picture box's shape; 0 = 4:3 */
  const char *accept;                   /* Accept's legend on a tile; NULL leaves Accept to the screen */
  mp_ui_list_actions_fn actions;        /* the screen's own actions for the focused tile; may be NULL */
  void *actions_user;
  const mp_ui_empty_state_props *empty; /* shown when count is 0; NULL = nothing */
  mp_ui_grid_view *view;                /* written on each declaration; NULL = not wanted */
  uint8_t layout;                       /* 2.0.0-pre.8: mp_ui_grid_layout; 0 = pages */
  mp_ui_enabled_fn enabled;             /* 2.10.0: as mp_ui_list_props.enabled, for tiles; moves skip them */
} mp_ui_grid_props;

/* *focused is kept in range (0 when count is 0). Returns true on the declaration where Accept was taken on the tile
 * *focused (only with props->accept). props may be NULL. */
MP_UI_API bool mp_ui_grid(mp_ui *ui, const char *key, unsigned count, unsigned *focused, mp_ui_grid_cell_fn cell,
                          void *user, const mp_ui_grid_props *props);

/* GridTile: a picture over its caption, in a recessed box with a pixel shadow. The focused tile is a little larger,
 * framed in the focus colour, with its caption in the text colour. While image is NULL the box stays empty (loading);
 * failed shows a short notice in it. Call it only inside a cell callback of mp_ui_grid(). */
typedef struct mp_ui_grid_tile_props {
  uint32_t size;            /* sizeof(mp_ui_grid_tile_props); 0 is accepted for literals */
  const mp_ui_image *image; /* fitted into the box with its shape kept; NULL = none yet */
  const char *caption;      /* one line, ellipsis; NULL = none */
  bool failed;
  const char *failed_text;  /* NULL = "Cannot open" */
} mp_ui_grid_tile_props;

MP_UI_API void mp_ui_grid_tile(mp_ui *ui, const mp_ui_grid_tile_props *props);

/* Drawer (2.0.0-pre.8, MP_UI_FEATURE_COLLECTIONS): a panel that slides in from the right edge over the page as a
 * modal layer, on the opaque surface colour (2.17.0; it was the translucent glass colour, through which the page's
 * text showed behind the facts); the page left of it stays in view; the system tray bar's row at its top stays free. Call mp_ui_drawer_begin() on every declaration: it returns true while the drawer is open or sliding
 * out; then declare its content and call mp_ui_drawer_end(). Right after begin the open element is the drawer's
 * focusable content column: declare the drawer's own actions there first (mp_ui_handles(), mp_ui_took()), then its
 * rows (mp_ui_info_section(), mp_ui_info_field() or any other component). Back (and props->toggle, such as the
 * button that opened it) clear *open; focus returns to where it was at once while the drawer slides out. The legend
 * bar at its bottom is inline. With reduced motion it opens and closes without sliding.
 *
 * 2.0.0-pre.9: it slides over MP_UI_DUR_DRAWER (500 ms by default; it was MP_UI_DUR_BASE), its first frame is no
 * longer drawn fully open, and content taller than the room is clipped above the legend instead of pushing it off.
 * 2.17.0: content taller than the room scrolls with Up and Down when nothing in it takes focus. */
typedef struct mp_ui_drawer_props {
  uint32_t size;     /* sizeof(mp_ui_drawer_props); 0 is accepted for literals */
  uint8_t width;     /* mp_ui_size; 0 = MP_UI_SZ_DRAWER */
  const char *close; /* Back's legend; NULL = "Close" */
  uint8_t toggle;    /* another mp_ui_action that closes it, without a legend; 0 = none */
} mp_ui_drawer_props;

MP_UI_API bool mp_ui_drawer_begin(mp_ui *ui, const char *key, bool *open, const mp_ui_drawer_props *props);
MP_UI_API void mp_ui_drawer_end(mp_ui *ui);

/* InfoSection and InfoField (2.0.0-pre.8, MP_UI_FEATURE_COLLECTIONS): rows of facts about one thing, for drawers and
 * details panes. A section is a small accent title over a rule; a field is a muted label over its value, which wraps
 * within the width. */
MP_UI_API void mp_ui_info_section(mp_ui *ui, const char *key, unsigned index, const char *title);
MP_UI_API void mp_ui_info_field(mp_ui *ui, const char *key, unsigned index, const char *label, const char *value);
/* InfoTitle and InfoFact (2.0.0-pre.9, MP_UI_FEATURE_COLLECTIONS): the compact form, so a drawer fits without
 * scrolling. A title is the thing's name in small type, at most two lines, ellipsized after that; a fact is one line
 * of extra-small type, the muted label and then its value, ellipsized. Give the label its punctuation
 * ("System:"). */
MP_UI_API void mp_ui_info_title(mp_ui *ui, const char *key, unsigned index, const char *title);
MP_UI_API void mp_ui_info_fact(mp_ui *ui, const char *key, unsigned index, const char *label, const char *value);

/* ImageViewer (2.0.0-pre.7, MP_UI_FEATURE_COLLECTIONS): one picture of a collection over the whole output, as a modal
 * layer, with a caption strip on top and a strip with the position and the legends at the bottom. Left/Right step
 * through 0 .. count - 1 and stop at the ends, Info (Y) hides or shows the strips, Back closes it (clears *open) and
 * focus returns to where it was. The screen's own actions for the shown picture (X to delete...) come from
 * props->actions, declared on the viewer. image(ui, index, out, user) describes the picture at *index. Declare it
 * inside the screen, as the dialogs.
 *
 * 2.0.0-pre.8: the top strip leaves the system tray bar's row free and puts the caption on the left and the detail
 * on the right; the bottom strip's legends are inline (MP_UI_LEGEND_INLINE). props->toggle picks the button that
 * hides and shows the strips. With props->info, Info (Y) opens a Drawer for the shown picture that info() fills,
 * Accept (A) becomes the toggle by default, and the bottom strip hides its legends while the drawer is open (the
 * drawer shows its own). Open the viewer with *hidden set to start with the picture alone. */
typedef struct mp_ui_viewer_image {
  uint32_t size;              /* set by the viewer */
  const mp_ui_image *image;   /* NULL while it loads */
  const mp_ui_image *preview; /* drawn enlarged while image is NULL, such as the grid's thumbnail; NULL = none */
  bool failed;                /* the picture cannot be shown */
  const char *caption;        /* the top strip's title; NULL = none */
  const char *detail;         /* muted text after it, such as a date; NULL = none */
} mp_ui_viewer_image;
typedef void (*mp_ui_viewer_image_fn)(mp_ui *ui, unsigned index, mp_ui_viewer_image *out, void *user);
/* 2.0.0-pre.8: called inside the viewer's Drawer for the picture at index: declare the drawer's own actions first
 * (mp_ui_handles(), mp_ui_took()), then its rows (mp_ui_info_section(), mp_ui_info_field()). */
typedef void (*mp_ui_viewer_info_fn)(mp_ui *ui, unsigned index, void *user);

typedef struct mp_ui_image_viewer_props {
  uint32_t size;                 /* sizeof(mp_ui_image_viewer_props); 0 is accepted for literals */
  const char *browse;            /* Left/Right legend; NULL = "Browse" */
  const char *hide;              /* Info legend; NULL = "Hide" */
  const char *back;              /* Back legend; NULL = "Back" */
  const char *failed_text;       /* NULL = "This picture cannot be opened." */
  bool *hidden;                  /* the strips' state, kept by the caller across openings; NULL = shown on opening */
  mp_ui_list_actions_fn actions; /* may be NULL */
  void *actions_user;
  /* ---- 2.0.0-pre.8 ---- */
  uint8_t toggle;                /* mp_ui_action that hides and shows the strips; 0 = Info (Y), or Accept (A) when
                                  * info is set */
  const char *show;              /* the toggle's legend while the strips are hidden; NULL = "Show" */
  mp_ui_viewer_info_fn info;     /* fills the information drawer that Info (Y) opens; NULL = no drawer */
  void *info_user;
  const char *info_label;        /* Info's legend; NULL = "Info" */
  bool *info_open;               /* the drawer's state; NULL = kept by the viewer */
} mp_ui_image_viewer_props;

/* *index is kept in range. Returns true on the declaration where *index changed. props may be NULL. */
MP_UI_API bool mp_ui_image_viewer(mp_ui *ui, const char *key, bool *open, unsigned count, unsigned *index,
                                  mp_ui_viewer_image_fn image, void *user, const mp_ui_image_viewer_props *props);

/* ---- Picker (2.0.0-pre.11, MP_UI_FEATURE_PICKER) ----
 * A file or folder picker over the whole output, as a modal layer: a Screen with the title, a List of the entries of
 * one folder and the folder's location in the status line. UI 2 does not read the file system: the app keeps the
 * directory model (the OS SDK's mp_directory_*, or its own) and describes the shown folder through props; the picker
 * reports what the user asked for and the app changes the folder. The names differ from the v1 picker in
 * minpocket-picker.h (mp_ui_picker_open...), which v1 apps keep using.
 *
 * Buttons: Accept on a folder enters it; on a file (MP_UI_PICKER_FILES) chooses it. Back goes up while
 * props->can_go_up, otherwise it cancels. Start (Menu) chooses the shown folder (MP_UI_PICKER_FOLDERS) or cancels
 * (MP_UI_PICKER_FILES). Select opens Places when props->places is set. Choosing or cancelling clears *open and gives
 * focus back to where it was. Declare it inside the screen, as the dialogs. */
typedef enum mp_ui_picker_mode {
  MP_UI_PICKER_FILES = 0,   /* choose a file; folders are entered */
  MP_UI_PICKER_FOLDERS = 1, /* choose a folder (Start chooses the shown one); files are shown dimmed */
} mp_ui_picker_mode;

typedef enum mp_ui_picker_entry_kind {
  MP_UI_PICKER_ENTRY_FILE = 0,
  MP_UI_PICKER_ENTRY_FOLDER = 1,
} mp_ui_picker_entry_kind;

/* One entry of the shown folder, filled by the app. Strings must stay valid until the declaration ends. */
typedef struct mp_ui_picker_entry {
  uint32_t size;      /* set by the picker */
  const char *name;
  const char *detail; /* on the right, such as a size or a date; NULL = none */
  uint8_t kind;       /* mp_ui_picker_entry_kind */
  bool disabled;      /* shown dimmed; Accept does nothing on it */
} mp_ui_picker_entry;
/* Called only for the rows that fit (the List is virtualised). */
typedef void (*mp_ui_picker_entry_fn)(unsigned index, mp_ui_picker_entry *out, void *user);

/* What the user asked for on this declaration. */
typedef enum mp_ui_picker_event {
  MP_UI_PICKER_NONE = 0,
  MP_UI_PICKER_ENTER,         /* enter the folder at *focused; show it with *focused = 0 */
  MP_UI_PICKER_UP,            /* show the parent folder */
  MP_UI_PICKER_PLACE,         /* show the place *props->place (picked in Places) */
  MP_UI_PICKER_CHOSEN,        /* the file at *focused was chosen; *open is now false */
  MP_UI_PICKER_CHOSEN_FOLDER, /* the shown folder was chosen; *open is now false */
  MP_UI_PICKER_CANCELLED,     /* *open is now false */
} mp_ui_picker_event;

typedef struct mp_ui_picker_props {
  uint32_t size;               /* sizeof(mp_ui_picker_props); 0 is accepted for literals */
  uint8_t mode;                /* mp_ui_picker_mode */
  const char *title;           /* NULL = "Choose a file" or "Choose a folder" */
  const char *location;        /* the shown folder, in the status line (a path); NULL = none */
  unsigned count;              /* entries in the shown folder */
  mp_ui_picker_entry_fn entry; /* describes entry index */
  void *user;
  bool can_go_up;              /* the shown folder has a parent the user may open */
  const char *const *places;   /* names of the places (storage roots) for Select; NULL = no Places */
  unsigned place_count;
  unsigned *place;             /* the shown place; the picker writes the one picked in Places */
  const char *choose;          /* the choosing legend; NULL = "Choose" */
  const mp_ui_empty_state_props *empty; /* an empty folder; NULL = "This folder is empty" */
} mp_ui_picker_props;

/* *focused is the focused entry, kept in range. Returns what the user asked for (MP_UI_PICKER_NONE while *open is
 * false). props must not be NULL. */
MP_UI_API mp_ui_picker_event mp_ui_file_picker(mp_ui *ui, const char *key, bool *open, unsigned *focused,
                                               const mp_ui_picker_props *props);

/* ---- Home (2.0.0-pre.15, MP_UI_FEATURE_HOME) ----
 * The pieces of a launcher home screen. With external pictures (engine.h mp_ui_set_external_pictures()) the UI draws
 * text, fills and icons and the host composes the pictures under it; without, everything draws in software. */

/* Shelf: a horizontal row of fixed-size cards, virtualised (only the cards in view are declared). It is one
 * focusable element that keeps *focused: Left and Right move it (Left on the first card and Right on the last are
 * left to the screen, so focus can move on to a rail), Accept is taken with props->accept. The row scrolls by pixels
 * with a spring; the focused card grows around its centre while the shelf holds focus; cards cut by the edges are
 * clipped. The row is sized from the last layout, so the first declaration places no cards and the shelf is
 * declared again at once. */
typedef enum mp_ui_shelf_scroll {
  MP_UI_SHELF_END = 0, /* focus rests on the last whole card in view, as v1 Home: the row moves on every step past it */
  MP_UI_SHELF_START,   /* the focused card is the first in view (until the row's end is in view) */
  MP_UI_SHELF_NEAREST, /* the row moves only as far as needed to keep the focused card whole */
  /* 2.0.0-pre.18 (MP_UI_FEATURE_MARKUP_OPTIONS): the focused card is centred in the row, a carousel; with props->wrap
   * the cards repeat past both ends and a step from the last card to the first takes the short way. */
  MP_UI_SHELF_CENTER,
} mp_ui_shelf_scroll;

/* What the shelf showed in its last declaration, and what to have ready next (the preload hint). */
typedef struct mp_ui_shelf_view {
  uint32_t size;               /* sizeof(mp_ui_shelf_view); 0 is accepted */
  unsigned first, shown;       /* cards at least partly in view: first .. first + shown - 1 */
  unsigned preload_first, preload_count; /* the cards in view and props->preload more on each side, within count */
  int card_width, card_height; /* a card's box at rest, in output pixels */
} mp_ui_shelf_view;

/* One card, as the card callback gets it. */
typedef struct mp_ui_shelf_card {
  uint32_t size;      /* sizeof(mp_ui_shelf_card) */
  unsigned index;
  bool focused;       /* index is *focused */
  bool lit;           /* focused and the shelf holds focus */
  float grow;         /* 0 at rest .. 1 fully grown (eased) */
  int width, height;  /* the card's box at its growth, logical pixels: declare the card at this size */
} mp_ui_shelf_card;

/* Declares card->index's card inside the slot the shelf has opened: usually mp_ui_shelf_card_view(). */
typedef void (*mp_ui_shelf_card_fn)(mp_ui *ui, const mp_ui_shelf_card *card, void *user);

typedef struct mp_ui_shelf_props {
  uint32_t size;                /* sizeof(mp_ui_shelf_props); 0 is accepted for literals */
  int card_width, card_height;  /* logical pixels; 0 = 224 x 160 */
  uint8_t gap;                  /* mp_ui_space between cards; 0 = MP_UI_SP_6 */
  uint8_t focus_percent;        /* the grown card's size, percent of the card; 0 = 108, 100 = no growth */
  uint8_t scroll;               /* mp_ui_shelf_scroll; 0 = END */
  uint8_t spring;               /* mp_ui_spring of the scroll and the growth; 0 = MP_UI_SPRING_SNAPPY */
  unsigned preload;             /* cards past each side of the view in the view's preload window; 0 = 2 */
  const char *accept;           /* Accept's legend on a card; NULL leaves Accept to the screen */
  mp_ui_list_actions_fn actions; /* the screen's own actions for the focused card; may be NULL */
  void *actions_user;
  mp_ui_shelf_view *view;       /* written on each declaration; NULL = not wanted */
  /* ---- 2.0.0-pre.18 ---- */
  bool wrap; /* Left on the first card goes to the last and Right on the last to the first (then the shelf keeps
              * Left and Right). With MP_UI_SHELF_CENTER the row loops. */
} mp_ui_shelf_props;

/* The shelf grows along its parent's main axis like a spacer across, and is as tall as a grown card. *focused is
 * kept in range (0 when count is 0). Returns true on the declaration where Accept was taken (only with
 * props->accept). props may be NULL. */
MP_UI_API bool mp_ui_shelf(mp_ui *ui, const char *key, unsigned count, unsigned *focused, mp_ui_shelf_card_fn card,
                           void *user, const mp_ui_shelf_props *props);

/* The default card: a picture filling the card, framed in the focus colour while lit, and a caption band at its
 * bottom that fades out as the card grows. The card is a repaint boundary (style.cache).
 * 2.17.0 (MP_UI_FEATURE_SHELF_ICON): a card with no picture, such as the one card of an empty Home that says where
 * games go, can show a UI 2 icon instead: 96 logical pixels (4 times the 24 px icon grid) in colour role icon_tone,
 * centred on the surface colour, with a short label under it that stays while the card grows (SM, one line, ends
 * in dots). An older library ignores the fields and draws the empty picture. */
typedef struct mp_ui_shelf_card_props {
  uint32_t size;            /* sizeof(mp_ui_shelf_card_props); 0 is accepted for literals */
  const mp_ui_image *image; /* drawn stretched over the card; NULL = none (or the host's, by handle) */
  uint32_t handle;          /* the picture's handle for mp_ui_pictures() */
  const char *caption;      /* at most two lines; NULL = none */
  /* ---- 2.17.0 (MP_UI_FEATURE_SHELF_ICON) ---- */
  uint16_t icon;      /* mp_ui_icon_id drawn in place of the picture; 0 = the picture */
  uint8_t icon_tone;  /* the icon's and label's colour role (MP_UI_C_INFO, ...); 0 = MP_UI_C_INFO */
  const char *label;  /* with icon: one short line under it ("Roms folder"); NULL = none */
} mp_ui_shelf_card_props;
MP_UI_API void mp_ui_shelf_card_view(mp_ui *ui, const mp_ui_shelf_card *card, const mp_ui_shelf_card_props *props);

/* NavRail: a column of icons at the left of a screen, with a logo at the top. When focus enters it, it opens into
 * a drawer with labels (eased width) over the content; Up and Down move *selected, Accept returns it, Right and Back
 * close it and focus `content`. show_shortcuts fades in each item's button glyph beside its icon on a band (the
 * shortcut legend shown while a menu button is held); it does not change focus. Declare the rail as the last child
 * of a stack over the content, and leave `width` free at the content's left: the closed rail fills that strip. */
typedef struct mp_ui_nav_item {
  const char *label;
  uint16_t icon;  /* mp_ui_icon_id */
  uint16_t glyph; /* the item's shortcut button (MP_UI_GLYPH_*); 0 = none */
} mp_ui_nav_item;

typedef struct mp_ui_nav_rail_props {
  uint32_t size;                 /* sizeof(mp_ui_nav_rail_props); 0 is accepted for literals */
  const mp_ui_image *logo;       /* at the top of the closed rail; NULL = none */
  const mp_ui_image *logo_open;  /* at the top of the open drawer; NULL = logo */
  int width, open_width;         /* logical pixels; 0 = 60 and 288 */
  mp_ui_id content;              /* focused by Right and Back; 0 = focus stays */
  bool show_shortcuts;
  uint8_t spring;                /* opening, and the shortcuts' fade; 0 = MP_UI_SPRING_SNAPPY */
} mp_ui_nav_rail_props;

/* Returns the item Accept was taken on in this declaration, or -1. *selected is kept in range. */
MP_UI_API int mp_ui_nav_rail(mp_ui *ui, const char *key, unsigned *selected, const mp_ui_nav_item *items,
                             unsigned count, const mp_ui_nav_rail_props *props);

/* BackdropArt: a picture filling its parent (a stack's first child, under the screen), such as the focused game's
 * art. When the picture changes (another handle, or other pixels) it cross-fades with props->spring: the new picture
 * fades in over the old, whose pixels the caller keeps alive until the fade ends (about the spring's duration).
 * spring 0 switches at once (v1 Home). */
typedef struct mp_ui_backdrop_art_props {
  uint32_t size;            /* sizeof(mp_ui_backdrop_art_props); 0 is accepted for literals */
  const mp_ui_image *image; /* NULL = none (or the host's, by handle) */
  uint32_t handle;
  uint8_t fit;              /* mp_ui_fit; 0 = stretch */
  uint8_t spring;           /* mp_ui_spring of the cross-fade; 0 = none */
  uint8_t mask, mask_left, mask_inset; /* as mp_ui_picture_props */
  uint8_t fade[4];
} mp_ui_backdrop_art_props;
MP_UI_API void mp_ui_backdrop_art(mp_ui *ui, const char *key, const mp_ui_backdrop_art_props *props);

/* ---- Search (2.7.0, MP_UI_FEATURE_SEARCH) ----
 * Three pieces for a live search screen: a floating keyboard that edits a buffer the screen shows itself, a search
 * input that shows that buffer with a result count, and an expanding media list for the results. */

/* What mp_ui_keyboard() did in this declaration. */
typedef enum mp_ui_keyboard_event {
  MP_UI_KEYBOARD_IDLE = 0,  /* nothing */
  MP_UI_KEYBOARD_CHANGED,   /* the text changed (typed, deleted, space) */
  MP_UI_KEYBOARD_CONFIRMED, /* Start: *shown is now false */
  MP_UI_KEYBOARD_CANCELLED, /* B: *shown is now false; the text stays as typed */
} mp_ui_keyboard_event;

typedef struct mp_ui_keyboard_props {
  uint32_t size;       /* sizeof(mp_ui_keyboard_props); 0 is accepted for literals */
  const char *confirm; /* Start's legend; NULL = "Done" */
  const char *cancel;  /* B's legend (B still reports MP_UI_KEYBOARD_CANCELLED); NULL = "Cancel" */
} mp_ui_keyboard_props;

/* Floating keyboard: the PocketKeys keys alone (no title or text panel, no scrim), floating at the bottom centre over
 * the screen, which stays visible above and beside it. It edits text in place on every key, as UTF-8 of at most
 * capacity - 1 bytes (255 at most), always at the end of the text (no cursor, selection or clipboard: L2 does
 * nothing). Letters, accents on a held A, suggestions, L/R layouts, R2 space, X delete with repeat and Select help
 * work as in mp_ui_text_field().
 * While *shown it is a modal layer holding focus and every button; it slides up when *shown becomes true and down
 * when it becomes false. Start and B clear *shown and give focus back to the element that had it before, unless the
 * screen focuses another one (mp_ui_focus) in the same declaration. Declare it inside the screen's root element,
 * after the content. Returns
 * the mp_ui_keyboard_event of this declaration. props may be NULL. */
MP_UI_API int mp_ui_keyboard(mp_ui *ui, const char *key, bool *shown, char *text, size_t capacity,
                             const mp_ui_keyboard_props *props);

typedef struct mp_ui_search_input_props {
  uint32_t size;           /* sizeof(mp_ui_search_input_props); 0 is accepted for literals */
  const char *placeholder; /* shown muted while text is empty; NULL = none */
  bool active;             /* typing: accent frame and magnifier, a caret after the text */
  int count;               /* the result count at the right end; < 0 = none. Room is kept for count_digits */
  uint8_t count_digits;    /* digits the count keeps room for, right aligned; 0 = 4 */
} mp_ui_search_input_props;

/* Search input: a full-width box (64 px high at 960x720) with a magnifier, the text (one line; when it is longer than
 * the box, its end stays in view) and the count. It shows text only: it does not take focus or buttons (pair it with
 * mp_ui_keyboard()). props may be NULL. */
MP_UI_API void mp_ui_search_input(mp_ui *ui, const char *key, const char *text, const mp_ui_search_input_props *props);

/* A tag under the focused row's detail line: an icon and a label on a recessed chip. */
typedef struct mp_ui_media_tag {
  uint16_t icon;     /* mp_ui_icon_id; 0 = none */
  uint8_t color;     /* mp_ui_color of the icon and label; 0 = MP_UI_C_FG */
  const char *label; /* one line */
} mp_ui_media_tag;

/* One row of a media list, filled in by the screen's row callback. The list zeroes it and sets size before each call.
 * Strings are copied; images and the tag and match arrays must stay valid until the frame is drawn. */
typedef struct mp_ui_media_row {
  uint32_t size;                /* set by the list: sizeof(mp_ui_media_row) as the library knows it */
  const char *title;            /* the collapsed row's title: one line, ending in "..." when cut; also the focused
                                 * row's title when heading is NULL (then up to two lines) */
  const char *detail;           /* one line under the heading, shown while the row is focused; NULL = none */
  const mp_ui_media_tag *tags;  /* the location, left to right, in the row's bottom right corner: at the right end of
                                 * the brief line while collapsed, at the same place while focused */
  uint8_t tag_count;
  const mp_ui_image *thumb;     /* square box art, fitted (contain); NULL = the placeholder (still loading, or none) */
  const mp_ui_image *backdrop;  /* drawn over the right part of the row, covering it, faded toward the left and
                                 * stronger while focused; NULL = none */
  /* Matched characters of the title, for a fuzzy search: match_count [start, end) byte ranges in title, in order and
   * not overlapping. Drawn in the accent colour only when mp_ui_media_list_props.show_matches is set. */
  const uint16_t (*matches)[2];
  uint8_t match_count;
  const char *brief;            /* the collapsed row's second line (as "GBA / 2002"), the tags at its right end;
                                 * NULL = none (then the title alone, centred) */
  const char *heading;          /* the focused row's title, as given: "\n" between its two lines, each ending in "..."
                                 * when cut; NULL = title, wrapped. Matches are not drawn in it. */
} mp_ui_media_row;

typedef void (*mp_ui_media_row_fn)(mp_ui *ui, unsigned index, mp_ui_media_row *row, void *user);

typedef struct mp_ui_media_list_props {
  uint32_t size;                        /* sizeof(mp_ui_media_list_props); 0 is accepted for literals */
  const char *accept;                   /* Accept's legend on a row; NULL: the list leaves Accept to the screen */
  mp_ui_list_actions_fn actions;        /* the screen's further actions for the focused row; may be NULL */
  void *actions_user;
  const mp_ui_empty_state_props *empty; /* shown when count is 0; NULL = nothing */
  uint8_t pages;                        /* mp_ui_list_pages */
  bool show_matches;                    /* draw mp_ui_media_row.matches; off by default */
  uint16_t placeholder_icon;            /* drawn in the thumbnail's place when thumb is NULL; 0 = MP_UI_ICON_CARTRIDGE */
} mp_ui_media_list_props;

/* Media list: banner rows for a collection with art (game search results). A row is 100 px high at 960x720 with an
 * 84 px thumbnail, its title on one line and the brief line with the tags at its right end; the focused row grows to
 * 192 px with a 176 px thumbnail, the heading (two lines) and the detail line, the tags staying in the bottom right
 * corner, and is framed in the accent
 * colour while the list has focus. Titles are in the foreground colour, brief and detail in FG_SUBTLE. Growing and scrolling are animated; the list keeps the focused row in view.
 * Rows are inset 24 px on each side so the frame fits: give the list the screen's full width. It clips rows cut by
 * its top and bottom edges.
 * As mp_ui_list(): one focusable element that keeps *focused (in range; the screen keeps it between visits, which is
 * the list's focus memory) and calls row() only for the rows in view, so thousands of rows cost the same as a page;
 * Up/Down move and wrap at the ends, pages moves by the rows in view, accept and actions as there. Returns true on
 * the declaration where Accept was taken on the row *focused (only with props->accept). props may be NULL. */
MP_UI_API bool mp_ui_media_list(mp_ui *ui, const char *key, unsigned count, unsigned *focused, mp_ui_media_row_fn row,
                                void *user, const mp_ui_media_list_props *props);

/* Block macros. Do not leave the block with break, return or goto. */
#define MP_UI__BLOCK_END(open_expr, close_expr)                                                                        \
  for (int MP_UI__CAT(mp_ui__block_, __LINE__) = ((open_expr), 0); MP_UI__CAT(mp_ui__block_, __LINE__) == 0;          \
       MP_UI__CAT(mp_ui__block_, __LINE__) = 1, (close_expr))
#define MP_UI_PAGE(ui, key, back_to, ...)                                                                              \
  MP_UI__BLOCK_END(mp_ui_page_begin((ui), (key), &(mp_ui_page_props){.size = sizeof(mp_ui_page_props), __VA_ARGS__},  \
                                    (back_to)),                                                                        \
                   mp_ui_page_end(ui))
#define MP_UI_STEP_PAGE(ui, key, event, ...)                                                                           \
  MP_UI__BLOCK_END((event) = mp_ui_step_page_begin(                                                                    \
                       (ui), (key), &(mp_ui_step_page_props){.size = sizeof(mp_ui_step_page_props), __VA_ARGS__}),      \
                   mp_ui_step_page_end(ui))

MP_UI_END_DECLS

#endif
