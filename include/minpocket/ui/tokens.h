/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#ifndef MINPOCKET_UI_TOKENS_H
#define MINPOCKET_UI_TOKENS_H

#include <stdint.h>

#include <minpocket/ui/export.h>

MP_UI_BEGIN_DECLS

/* Design tokens. Every enum reserves 0 for "unset": a zero-initialised style
 * inherits or uses the default. Values are never renumbered; new tokens are
 * appended. Tokens resolve to pixels through the active theme and the
 * engine's integer UI scale. */

typedef enum mp_ui_color {
  MP_UI_C_NONE = 0, /* unset / transparent */
  MP_UI_C_BG,
  MP_UI_C_SURFACE,
  MP_UI_C_SURFACE_2,
  MP_UI_C_OVERLAY,
  MP_UI_C_BORDER,
  MP_UI_C_BORDER_STRONG,
  MP_UI_C_FG,
  MP_UI_C_FG_MUTED,
  MP_UI_C_FG_SUBTLE,
  MP_UI_C_ACCENT,
  MP_UI_C_ACCENT_FG,
  MP_UI_C_FOCUS,
  MP_UI_C_FOCUS_BG,
  MP_UI_C_FOCUS_FG,
  MP_UI_C_SELECTION,
  MP_UI_C_INFO,
  MP_UI_C_DANGER,
  MP_UI_C_WARNING,
  MP_UI_C_SUCCESS,
  MP_UI_C_SCRIM, /* 2.0.0-pre.3: translucent; dims what a modal layer covers */
  MP_UI_C_TRACK, /* 2.0.0-pre.3: unfilled part of a slider */
  MP_UI_C_SCRIM_LIGHT, /* 2.0.0-pre.5: light dim under a docked panel that keeps the page readable (keyboard) */
  MP_UI_C_INPUT,       /* 2.0.0-pre.5: background of keys and other raised input controls */
  MP_UI_C_GLASS,       /* 2.0.0-pre.8: translucent surface (80 %) for panels laid over pictures, such as drawers */
  MP_UI_C_COUNT_ /* not a colour; may grow */
} mp_ui_color;

typedef enum mp_ui_space {
  MP_UI_SP_UNSET = 0,
  MP_UI_SP_0,
  MP_UI_SP_1,
  MP_UI_SP_1_5,
  MP_UI_SP_2,
  MP_UI_SP_2_5,
  MP_UI_SP_3,
  MP_UI_SP_4,
  MP_UI_SP_5,
  MP_UI_SP_6,
  MP_UI_SP_8,
  MP_UI_SP_10,
  MP_UI_SP_12,
  MP_UI_SP_16,
  MP_UI_SP_COUNT_
} mp_ui_space;

typedef enum mp_ui_type {
  MP_UI_T_UNSET = 0, /* inherit; the root default is MD */
  MP_UI_T_XS,
  MP_UI_T_SM,
  MP_UI_T_MD,
  MP_UI_T_LG,
  MP_UI_T_XL,
  MP_UI_T_2XL,
  MP_UI_T_COUNT_
} mp_ui_type;

typedef enum mp_ui_radius {
  MP_UI_R_UNSET = 0,
  MP_UI_R_NONE,
  MP_UI_R_SM,
  MP_UI_R_MD,
  MP_UI_R_LG,
  MP_UI_R_FULL,
  MP_UI_R_COUNT_
} mp_ui_radius;

typedef enum mp_ui_border {
  MP_UI_B_UNSET = 0,
  MP_UI_B_0,
  MP_UI_B_1,
  MP_UI_B_2,
  MP_UI_B_3,
  MP_UI_B_COUNT_
} mp_ui_border;

typedef enum mp_ui_size {
  MP_UI_SZ_UNSET = 0,
  MP_UI_SZ_ICON_SM,
  MP_UI_SZ_ICON_MD,
  MP_UI_SZ_ICON_LG,
  MP_UI_SZ_ROW_SM,
  MP_UI_SZ_ROW_MD,
  MP_UI_SZ_ROW_LG,
  MP_UI_SZ_RAIL,
  MP_UI_SZ_RAIL_EXPANDED,
  MP_UI_SZ_HEADER,
  MP_UI_SZ_PAGE_TOP,
  MP_UI_SZ_INSET,
  MP_UI_SZ_LEGEND,
  /* 2.0.0-pre.3: component sizes */
  MP_UI_SZ_ROW_SETTING, /* settings row height */
  MP_UI_SZ_RAIL_ITEM,   /* rail item height */
  MP_UI_SZ_TRACK,       /* slider track length */
  MP_UI_SZ_SWITCH_W,
  MP_UI_SZ_SWITCH_H,
  MP_UI_SZ_DIALOG,     /* standard dialog width */
  MP_UI_SZ_DIALOG_MIN, /* text dialog width range */
  MP_UI_SZ_DIALOG_MAX,
  MP_UI_SZ_GLYPH, /* button glyph cell */
  MP_UI_SZ_LEGEND_SLOTS, /* width shared by slotted legend items */
  MP_UI_SZ_ROW_LIST,     /* 2.0.0-pre.6: list row height */
  MP_UI_SZ_TRAY,         /* 2.0.0-pre.8: height of the system tray bar's row at the top of the screen */
  MP_UI_SZ_DRAWER,       /* 2.0.0-pre.8: drawer width */
  MP_UI_SZ_FIELD,        /* 2.0.0-pre.13: widest TextField value in a settings row */
  MP_UI_SZ_STATUS_AREA,  /* 2.14.0: the top band the system status bar covers on the device; a screen's own content
                          * starts below it (mp_ui_has(MP_UI_FEATURE_STATUS_AREA)) */
  MP_UI_SZ_COUNT_
} mp_ui_size;

typedef enum mp_ui_duration {
  MP_UI_DUR_UNSET = 0,
  MP_UI_DUR_INSTANT,
  MP_UI_DUR_FAST,
  MP_UI_DUR_BASE,
  MP_UI_DUR_SLOW,
  MP_UI_DUR_PAGE,
  MP_UI_DUR_DRAWER, /* 2.0.0-pre.9: a drawer sliding in or out (500 ms) */
  MP_UI_DUR_COUNT_
} mp_ui_duration;

typedef enum mp_ui_spring {
  MP_UI_SPRING_UNSET = 0,
  MP_UI_SPRING_SNAPPY,
  MP_UI_SPRING_SMOOTH,
  MP_UI_SPRING_GENTLE,
  MP_UI_SPRING_BOUNCY,
  MP_UI_SPRING_COUNT_
} mp_ui_spring;

/* An immutable set of resolved token values. */
typedef struct mp_ui_theme mp_ui_theme;

/* The built-in default theme (MinPocket Default, Tokyo Night Storm). No I/O,
 * never NULL, never freed. */
MP_UI_API const mp_ui_theme *mp_ui_theme_default(void);

/* Loads a compiled token file. Returns NULL and sets *error (if not NULL) to
 * an errno value on failure. There is no compiled token file format yet
 * (2.1.0), so it always fails with ENOSYS. */
MP_UI_API mp_ui_theme *mp_ui_theme_load(const char *path, int *error);
/* Frees a theme from mp_ui_theme_load(). Ignores NULL and the default theme. */
MP_UI_API void mp_ui_theme_free(mp_ui_theme *theme);

/* Token lookups at scale 1. Unknown or unset tokens return 0. */
MP_UI_API uint32_t mp_ui_theme_color(const mp_ui_theme *theme, mp_ui_color role); /* 0xAARRGGBB */
MP_UI_API int mp_ui_theme_space(const mp_ui_theme *theme, mp_ui_space step);
MP_UI_API int mp_ui_theme_size(const mp_ui_theme *theme, mp_ui_size size);
MP_UI_API int mp_ui_theme_type_scale(const mp_ui_theme *theme, mp_ui_type type); /* font pixel multiplier */
MP_UI_API int mp_ui_theme_duration_ms(const mp_ui_theme *theme, mp_ui_duration duration);
/* 2.0.0-pre.3: a spring's duration in ms and bounce in permille (0 = no overshoot). Returns 0, or -1 for an
 * unknown spring. */
MP_UI_API int mp_ui_theme_spring(const mp_ui_theme *theme, mp_ui_spring spring, int *duration_ms, int *bounce_permille);

MP_UI_END_DECLS

#endif
