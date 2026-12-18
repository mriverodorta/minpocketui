/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#ifndef MINPOCKET_UI_ICONS_H
#define MINPOCKET_UI_ICONS_H

#include <stdint.h>

#include <minpocket/ui/engine.h>
#include <minpocket/ui/export.h>

MP_UI_BEGIN_DECLS

/* Built-in 1-bit icons (2.0.0-pre.3, MP_UI_FEATURE_ICONS), drawn in the
 * element's foreground colour at the UI scale.
 *
 * MP_UI_ICON_* are Pixelarticons (MIT, Gerrit Halfmann), 24x24. MP_UI_GLYPH_*
 * are MinPocket's own controller button glyphs, 28x28. Values are never
 * renumbered; new icons are appended. */
typedef enum mp_ui_icon_id {
  MP_UI_ICON_NONE = 0,
  MP_UI_ICON_MONITOR,
  MP_UI_ICON_VOLUME,
  MP_UI_ICON_POWER,
  MP_UI_ICON_WIFI,
  MP_UI_ICON_GAMEPAD,
  MP_UI_ICON_ALBUM,
  MP_UI_ICON_BOOK_OPEN,
  MP_UI_ICON_GRID,
  MP_UI_ICON_TOOLS,
  MP_UI_ICON_FOLDER,
  MP_UI_ICON_GLOBE,
  MP_UI_ICON_SLIDERS,
  MP_UI_ICON_CHEVRON_RIGHT,
  MP_UI_ICON_CHECK,
  MP_UI_ICON_CLOSE,
  MP_UI_ICON_INFO,
  MP_UI_ICON_FILE, /* 2.0.0-pre.6 */
  /* 2.0.0-pre.19 (MP_UI_FEATURE_HOME_ICONS): the Home navigation and preview video icons. */
  MP_UI_ICON_SEARCH,
  MP_UI_ICON_HOME,
  MP_UI_ICON_STAR,
  MP_UI_ICON_DENO,
  MP_UI_ICON_PLAY,
  MP_UI_ICON_STOP,
  MP_UI_ICON_HEADPHONE, /* 2.0.0-pre.27 (MP_UI_FEATURE_STATUS_GLYPHS): tray items */
  MP_UI_ICON_VOLUME_X,
  MP_UI_ICON_DOWNLOAD,
  MP_UI_ICON_TASK, /* Pixelarticons clipboard-note */
  MP_UI_ICON_WARNING, /* Pixelarticons warning-diamond */
  MP_UI_ICON_CARTRIDGE, /* 2.7.0: MinPocket's own: a game cartridge (art not loaded) */
  MP_UI_ICON_SD_CARD,   /* 2.7.0: MinPocket's own: an SD card */
  MP_UI_ICON_HANDHELD,  /* 2.7.0: MinPocket's own: the handheld (on device) */
  MP_UI_ICON_CLOCK,     /* 2.13.0 (MP_UI_FEATURE_STEP_ICON): MinPocket's own: a clock (date and time) */
  MP_UI_GLYPH_A = 0x100,
  MP_UI_GLYPH_B,
  MP_UI_GLYPH_X,
  MP_UI_GLYPH_Y,
  MP_UI_GLYPH_L,
  MP_UI_GLYPH_R,
  MP_UI_GLYPH_START,
  MP_UI_GLYPH_SELECT,
  MP_UI_GLYPH_L2, /* 2.0.0-pre.5 */
  MP_UI_GLYPH_R2, /* 2.0.0-pre.5 */
  MP_UI_GLYPH_LEFT,  /* 2.0.0-pre.7: D-pad left and right */
  MP_UI_GLYPH_RIGHT, /* 2.0.0-pre.7 */
  MP_UI_GLYPH_UP,    /* 2.4.0 (MP_UI_FEATURE_DATETIME): D-pad up and down */
  MP_UI_GLYPH_DOWN,  /* 2.4.0 */
} mp_ui_icon_id;

/* An icon element. A FIT size is the icon's own size times the UI scale;
 * style.fg colours it (inherited like text). Unknown ids draw nothing. */
MP_UI_API void mp_ui_icon(mp_ui *ui, const char *key, uint16_t icon, const mp_ui_style *style);

/* Size of an icon in logical pixels; returns -1 for an unknown id. */
MP_UI_API int mp_ui_icon_size(uint16_t icon, int *width, int *height);

MP_UI_END_DECLS

#endif
