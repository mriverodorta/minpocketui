/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#ifndef MINPOCKET_UI_GLYPHS_H
#define MINPOCKET_UI_GLYPHS_H

#include <stdint.h>

#include <minpocket/ui/engine.h>
#include <minpocket/ui/export.h>
#include <minpocket/ui/icons.h>

MP_UI_BEGIN_DECLS

/* 2.1.0 (MP_UI_FEATURE_TEXT_FACE, MP_UI_FEATURE_ICON_SOURCE): glyph sources.
 *
 * By default the engine draws text in its built-in Monogram and icons from its built-in Pixelarticons. A host can
 * hand it a text face and an icon source instead (for example a TrueType font and an icon family chosen by the
 * user). The library never reads files or rasterizes outlines itself: the host supplies 8-bit coverage, and the
 * engine measures, lays out, clips and blends it.
 *
 * Sizes. A text type token of pixel scale s (mp_ui_theme_type_scale() times the UI scale) asks the face for a
 * capital height of 7 * s pixels, the capital height of Monogram at that scale, so the same token reads at the same
 * size in every face. The face's own line box sets the text's height and line spacing: style.line_rows keeps its
 * meaning as twelfths of that line box (12 = the face's natural line, Monogram's 12-row cell). */

/* One glyph's coverage. coverage is width x height bytes, row stride `stride` (0 = width), 0 = clear, 255 = full;
 * it is borrowed and must stay valid until the next call to the same source. left is the bitmap's offset from the
 * pen; top is the offset of its first row from the baseline (negative above it). advance moves the pen. */
typedef struct mp_ui_glyph {
  const uint8_t *coverage;
  int stride;
  int width, height;
  int left, top;
  int advance;
} mp_ui_glyph;

/* The face's line at one capital height: line_px is the full line box (ascent + descent + line gap), baseline_px
 * the baseline's distance from the line box's top. Both in pixels, line_px >= 1. */
typedef struct mp_ui_face_metrics {
  int line_px;
  int baseline_px;
} mp_ui_face_metrics;

typedef struct mp_ui_text_face {
  uint32_t size; /* sizeof(mp_ui_text_face); 0 is accepted for literals */
  void *user;    /* passed back to every callback */
  /* Required. 0 on success. */
  int (*metrics)(void *user, int cap_px, mp_ui_face_metrics *out);
  /* Required. Returns 1 and fills out when the face has the code point, 0 when it does not (that glyph then falls
   * back to built-in Monogram, aligned on the same baseline). */
  int (*glyph)(void *user, uint32_t codepoint, int cap_px, mp_ui_glyph *out);
  /* Optional: kerning between two code points in pixels (usually <= 0). Applied inside words only, so a measured
   * word and the drawn line agree. */
  int (*kern)(void *user, uint32_t left, uint32_t right, int cap_px);
} mp_ui_text_face;

typedef struct mp_ui_icon_source {
  uint32_t size; /* sizeof(mp_ui_icon_source); 0 is accepted for literals */
  void *user;
  /* Required. Coverage for icon `id` fitted in an edge_px square. Returns 1 and fills out (advance unused) when the
   * source has the icon, 0 to keep the built-in glyph for it. The engine centres the coverage in the icon's box. */
  int (*icon)(void *user, mp_ui_icon_id id, int edge_px, mp_ui_glyph *out);
} mp_ui_icon_source;

/* Sets the engine's text face; NULL restores built-in Monogram. The structure is copied. Every call (even with the
 * same values) counts as a new face: the next step lays out and redraws all text, so call it again whenever the
 * face behind the callbacks changes. Returns 0, or -1 when a required callback is missing. */
MP_UI_API int mp_ui_set_text_face(mp_ui *ui, const mp_ui_text_face *face);
/* Sets the engine's icon source; NULL restores built-in Pixelarticons. Copied; every call redraws all icons.
 * Returns 0, or -1 when the callback is missing. */
MP_UI_API int mp_ui_set_icon_source(mp_ui *ui, const mp_ui_icon_source *source);

MP_UI_END_DECLS

#endif
