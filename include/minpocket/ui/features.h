/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#ifndef MINPOCKET_UI_FEATURES_H
#define MINPOCKET_UI_FEATURES_H

#include <stdbool.h>
#include <stdint.h>

#include <minpocket/ui/export.h>

MP_UI_BEGIN_DECLS

/* Feature identifiers for mp_ui_has().
 *
 * Applications link libminpocket-ui.so.2 by SONAME and must work with
 * whichever 2.x library the system provides. Instead of requiring a version,
 * they ask the loaded library whether it offers a feature.
 *
 * Rules:
 * - A value is assigned once and never reused or renumbered.
 * - New features are appended.
 * - An identifier the loaded library does not know returns false, so an
 *   application built against newer headers can fall back cleanly. */
typedef enum mp_ui_feature {
  MP_UI_FEATURE_NONE = 0, /* never available */
  MP_UI_FEATURE_CORE = 1,   /* mp_ui_version() and mp_ui_has() */
  MP_UI_FEATURE_TOKENS = 2, /* tokens.h: default theme and token lookups */
  MP_UI_FEATURE_STYLE = 3,  /* style.h: styles, recipes */
  MP_UI_FEATURE_ENGINE = 4, /* engine.h: declaration, Box/Row/Col/Stack/Text/Image/Spacer, layout */
  MP_UI_FEATURE_RENDER = 5, /* render.h: damage-tracked rendering into caller buffers */
  MP_UI_FEATURE_STEP = 6,   /* run.h: mp_ui_step() */
  MP_UI_FEATURE_PERF_HUD = 7, /* run.h: mp_ui_stats_get(), mp_ui_set_perf_hud() */
  MP_UI_FEATURE_INPUT = 8,    /* input.h: actions, focus, routing; style.focus and style.scroll */
  MP_UI_FEATURE_MOTION = 9,   /* motion.h: style.transition, style.presence, mp_ui_animate() */
  MP_UI_FEATURE_LAYERS = 10,  /* style.layer: modal layers that hold focus */
  MP_UI_FEATURE_ICONS = 11,   /* icons.h: built-in icons and button glyphs */
  MP_UI_FEATURE_SETTINGS_COMPONENTS = 12, /* components.h: page, rail, rows, dialogs, legend bar */
  MP_UI_FEATURE_ORIENTED_TARGETS = 13,    /* render.h: mp_ui_target.orientation, mp_ui_target_rect() */
  MP_UI_FEATURE_LAYER_CACHE = 14,         /* style.cache, layer figures in mp_ui_stats */
  MP_UI_FEATURE_OVERLAYS = 15,            /* toasts, Hud, toast layer, transparent targets, painted bounds, image fades, Backdrop, action dialog, task switcher */
  MP_UI_FEATURE_TEXT_INPUT = 16,          /* TextField and its Keyboard; SELECT/L2/R2 actions, mp_ui_action_down() */
  MP_UI_FEATURE_COLLECTIONS = 17,         /* 2.0.0-pre.6: List, ListItem, EmptyState, Progress, Spinner; 2.0.0-pre.7: Grid, GridTile, ImageViewer; 2.0.0-pre.8: flow grid, Drawer, InfoSection/InfoField; 2.0.0-pre.9: InfoTitle/InfoFact */
  MP_UI_FEATURE_CANVAS = 18,              /* 2.0.0-pre.10: engine.h Canvas, mp_ui_paint_*() */
  MP_UI_FEATURE_PICKER = 19,              /* 2.0.0-pre.11: components.h mp_ui_file_picker() */
  MP_UI_FEATURE_SCREEN_TONE = 20,         /* 2.0.0-pre.13: mp_ui_screen_end_tone(), mp_ui_tone; MP_UI_SZ_FIELD */
  MP_UI_FEATURE_HOME = 21,                /* 2.0.0-pre.15: style.opacity, Picture and external pictures, Shelf, NavRail, BackdropArt */
  MP_UI_FEATURE_MARKUP = 22,              /* 2.0.0-pre.16: markup.h theme screens; exact pixel style props, literal colours, style.position */
  MP_UI_FEATURE_LINE_HEIGHT = 23,         /* 2.0.0-pre.17: style.line_rows */
  MP_UI_FEATURE_MARKUP_OPTIONS = 24,      /* 2.0.0-pre.18: overflow SENTENCE, scroll Y_START, style.z/hidden/min_h_px, Shelf CENTER and wrap */
  MP_UI_FEATURE_HOME_ICONS = 25,          /* 2.0.0-pre.19: icons.h SEARCH, HOME, STAR, DENO, PLAY, STOP */
  MP_UI_FEATURE_ICON_FIT = 26,            /* 2.0.0-pre.20: style.icon_fit, markup icon_fit */
  MP_UI_FEATURE_MARKUP_SCREENS = 27,      /* 2.0.0-pre.25: mp_ui_markup_open, mp_ui_markup_back */
  MP_UI_FEATURE_STATUS_BAR = 28,          /* 2.0.0-pre.26: mp_ui_status_bar */
  MP_UI_FEATURE_STATUS_GLYPHS = 29,       /* 2.0.0-pre.27: StatusBar glyph items, tray icons in mp_ui_icon_id */
  MP_UI_FEATURE_SETTING_ROW = 30,         /* 2.0.0-pre.28: mp_ui_setting_row */
  MP_UI_FEATURE_SETTING_GLYPHS = 31,      /* 2.0.0-pre.29: setting row value_glyph, mp_ui_choice_dialog_glyphs */
  MP_UI_FEATURE_STATUS_METERS = 32,       /* 2.0.0-pre.30: status item meters (battery, Wi-Fi) */
  MP_UI_FEATURE_TEXT_FACE = 33,           /* 2.1.0: glyphs.h mp_ui_set_text_face */
  MP_UI_FEATURE_ICON_SOURCE = 34,         /* 2.1.0: glyphs.h mp_ui_set_icon_source */
  MP_UI_FEATURE_RAIL_LIST = 35,           /* 2.3.0: mp_ui_rail_with() list layout; MP_UI_STATUS_METER_USB */
  MP_UI_FEATURE_DATETIME = 36,            /* 2.4.0: date and time picker (mp_ui_datetime_*); MP_UI_GLYPH_UP/DOWN */
  MP_UI_FEATURE_BUTTON = 37,              /* 2.5.0: mp_ui_button() */
  MP_UI_FEATURE_PROGRESS_VIEW = 38,       /* 2.5.0: mp_ui_progress_view() */
  MP_UI_FEATURE_FOCUS_WRAP = 39,          /* 2.6.0: MP_UI_FOCUS_WRAP; pages and the rail wrap Up/Down */
  MP_UI_FEATURE_SEARCH = 40,              /* 2.7.0: mp_ui_keyboard, mp_ui_search_input, mp_ui_media_list; icons */
  MP_UI_FEATURE_LEVELS = 41,              /* 2.8.0: mp_ui_set_external, levels, mp_ui_render_level, placement */
  MP_UI_FEATURE_STEP_DOTS = 42,           /* 2.9.0: mp_ui_step_dots() */
  MP_UI_FEATURE_SKIP_DISABLED = 43,       /* 2.10.0: disabled rows are not focused; list/grid props enabled */
  MP_UI_FEATURE_CHOICE_CARDS = 44,        /* 2.10.0: mp_ui_choice_cards() */
  MP_UI_FEATURE_STEP_PAGE = 45,           /* 2.10.0: mp_ui_step_page_begin/end() */
  MP_UI_FEATURE_ROW_ACCEPT = 46,          /* 2.10.0: mp_ui_row_props.accept */
  MP_UI_FEATURE_LAYOUT_CHECK = 47,        /* 2.11.0: mp_ui_layout_issues(), MP_UI_LAYOUT_CHECK */
  MP_UI_FEATURE_STEP_ICON = 48,           /* 2.13.0: mp_ui_step_page_props.picture_icon; MP_UI_ICON_CLOCK */
  MP_UI_FEATURE_ICON_TEXT = 49,           /* 2.13.0: mp_ui_icon_text(); MP_UI_LAYOUT_ICON_TEXT; headers keep it */
  MP_UI_FEATURE_STATUS_AREA = 50,         /* 2.14.0: the MP_UI_SZ_STATUS_AREA size token */
  MP_UI_FEATURE_BATTERY_METER = 51,       /* 2.14.0: mp_ui_battery_meter() */
  MP_UI_FEATURE_TEXT_CUT = 52,            /* 2.15.0: MP_UI_LAYOUT_TEXT_CUT */
  MP_UI_FEATURE_SHELF_ICON = 53,          /* 2.17.0: mp_ui_shelf_card_props icon, icon_tone and label */
  MP_UI_FEATURE_USAGE_ROW = 54,           /* 2.19.0: mp_ui_usage_row() */
  MP_UI_FEATURE_MOTION_ENGINE = 55,       /* 2.20.0: motion.h curves, mp_ui_tween(), mp_ui_loop(), Animations setting */
  MP_UI_FEATURE_MOTION_PICTURES = 56,     /* 2.20.0: mp_ui_picture_props.motion, mp_ui_picture_motion(), markup "motion" */
  MP_UI_FEATURE_SELECTION_MOTION = 57,    /* 2.21.0: mp_ui_set_selection_motion(), the comets highlight */
} mp_ui_feature;

/* Returns true when the loaded library implements the feature. Safe to call
 * at any time, from any thread, before any other initialisation. */
MP_UI_API bool mp_ui_has(uint32_t feature);

MP_UI_END_DECLS

#endif
