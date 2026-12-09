/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#include "canvas.h"

#include "monogram-data.h"

#include <string.h>

/* Decodes one UTF-8 sequence. Invalid bytes decode as U+FFFD and advance by
 * one byte, so malformed input can never loop or read past the terminator. */
static uint32_t next_codepoint(const unsigned char **cursor) {
  const unsigned char *s = *cursor;
  uint32_t cp;
  int extra;
  if (s[0] < 0x80) {
    *cursor = s + 1;
    return s[0];
  }
  if ((s[0] & 0xe0) == 0xc0) {
    cp = s[0] & 0x1fu;
    extra = 1;
  } else if ((s[0] & 0xf0) == 0xe0) {
    cp = s[0] & 0x0fu;
    extra = 2;
  } else if ((s[0] & 0xf8) == 0xf0) {
    cp = s[0] & 0x07u;
    extra = 3;
  } else {
    *cursor = s + 1;
    return 0xfffd;
  }
  for (int i = 1; i <= extra; ++i) {
    if ((s[i] & 0xc0) != 0x80) {
      *cursor = s + 1;
      return 0xfffd;
    }
    cp = (cp << 6) | (s[i] & 0x3fu);
  }
  *cursor = s + 1 + extra;
  return cp;
}

static const uint8_t *glyph_rows(uint32_t cp) {
  size_t low = 0, high = sizeof(monogram_glyphs) / sizeof(monogram_glyphs[0]);
  while (low < high) {
    size_t mid = low + (high - low) / 2;
    if (monogram_glyphs[mid].codepoint == cp)
      return monogram_glyphs[mid].rows;
    if (monogram_glyphs[mid].codepoint < cp)
      low = mid + 1;
    else
      high = mid;
  }
  return cp == '?' ? NULL : glyph_rows('?');
}

int mp_ui__text_width(const char *utf8, int scale) {
  const unsigned char *s = (const unsigned char *)utf8;
  int count = 0;
  if (scale < 1)
    scale = 1;
  while (*s) {
    (void)next_codepoint(&s);
    ++count;
  }
  return count * MP_UI__GLYPH_ADVANCE * scale;
}

int mp_ui__draw_text(mp_ui__canvas *canvas, int x, int y, const char *utf8, int scale, uint32_t argb) {
  const unsigned char *s = (const unsigned char *)utf8;
  int pen = x;
  if (scale < 1)
    scale = 1;
  while (*s) {
    const uint8_t *rows = glyph_rows(next_codepoint(&s));
    if (rows) {
      for (int row = 0; row < MP_UI__GLYPH_HEIGHT; ++row)
        for (int bit = 0; bit < 8; ++bit)
          if (rows[row] & (1u << bit))
            mp_ui__fill_rect(canvas, pen + bit * scale, y + row * scale, scale, scale, argb);
    }
    pen += MP_UI__GLYPH_ADVANCE * scale;
  }
  return pen - x;
}

/* 2.1.0: text in a host's face (glyphs.h). */

static int face_metrics(const mp_ui_text_face *face, int scale, mp_ui_face_metrics *m) {
  m->line_px = 0;
  m->baseline_px = 0;
  if (face->metrics(face->user, MP_UI__CAP_ROWS * scale, m) != 0 || m->line_px < 1) {
    m->line_px = MP_UI__GLYPH_HEIGHT * scale;
    m->baseline_px = MP_UI__GLYPH_BASELINE * scale;
  }
  return m->line_px;
}

int mp_ui__face_cell(const mp_ui_text_face *face, int scale, int *baseline) {
  if (scale < 1)
    scale = 1;
  if (!mp_ui__has_face(face)) {
    if (baseline)
      *baseline = MP_UI__GLYPH_BASELINE * scale;
    return MP_UI__GLYPH_HEIGHT * scale;
  }
  mp_ui_face_metrics m;
  face_metrics(face, scale, &m);
  if (baseline)
    *baseline = m.baseline_px;
  return m.line_px;
}

int mp_ui__face_line(const mp_ui_text_face *face, int line_rows, int scale) {
  if (scale < 1)
    scale = 1;
  if (!mp_ui__has_face(face))
    return line_rows * scale;
  int cell = mp_ui__face_cell(face, scale, NULL);
  int line = (line_rows * cell + MP_UI__GLYPH_HEIGHT / 2) / MP_UI__GLYPH_HEIGHT;
  return line > 0 ? line : 1;
}

static int is_space(uint32_t cp) { return cp == ' ' || cp == '\n' || cp == '\t' || cp == 0xa0; }

/* Walks the text, calling draw (when canvas is set) for each glyph; returns the advance. Kerning applies only between
 * two non-space code points, so a line measures as the sum of its words and spaces, as Clay measures it. */
static int face_run(mp_ui__canvas *canvas, const mp_ui_text_face *face, int x, int y, const char *utf8, int32_t len,
                    int scale, uint32_t argb) {
  const unsigned char *s = (const unsigned char *)utf8, *end = s + (len < 0 ? (int32_t)strlen(utf8) : len);
  int cap = MP_UI__CAP_ROWS * scale, baseline = 0, pen = x;
  if (canvas)
    mp_ui__face_cell(face, scale, &baseline);
  uint32_t prev = 0;
  while (s < end && *s) {
    uint32_t cp = next_codepoint(&s);
    if (face->kern && prev && !is_space(prev) && !is_space(cp))
      pen += face->kern(face->user, prev, cp, cap);
    prev = cp;
    mp_ui_glyph g = {0};
    if (face->glyph(face->user, cp, cap, &g)) {
      if (canvas && g.coverage && g.width > 0 && g.height > 0)
        mp_ui__fill_coverage(canvas, pen + g.left, y + baseline + g.top, g.width, g.height, g.coverage,
                             g.stride > 0 ? g.stride : g.width, argb);
      pen += g.advance;
      continue;
    }
    /* not in the face: built-in Monogram on the same baseline */
    const uint8_t *rows = glyph_rows(cp);
    if (canvas && rows) {
      int top = y + baseline - MP_UI__GLYPH_BASELINE * scale;
      for (int row = 0; row < MP_UI__GLYPH_HEIGHT; ++row)
        for (int bit = 0; bit < 8; ++bit)
          if (rows[row] & (1u << bit))
            mp_ui__fill_rect(canvas, pen + bit * scale, top + row * scale, scale, scale, argb);
    }
    pen += MP_UI__GLYPH_ADVANCE * scale;
  }
  return pen - x;
}

int mp_ui__face_width(const mp_ui_text_face *face, const char *utf8, int32_t len, int scale) {
  if (!utf8)
    return 0;
  if (scale < 1)
    scale = 1;
  if (!mp_ui__has_face(face)) {
    const unsigned char *s = (const unsigned char *)utf8, *end = s + (len < 0 ? (int32_t)strlen(utf8) : len);
    int count = 0;
    while (s < end && *s) {
      (void)next_codepoint(&s);
      ++count;
    }
    return count * MP_UI__GLYPH_ADVANCE * scale;
  }
  return face_run(NULL, face, 0, 0, utf8, len, scale, 0);
}

int mp_ui__face_draw(mp_ui__canvas *canvas, const mp_ui_text_face *face, int x, int y, const char *utf8, int32_t len,
                     int scale, uint32_t argb) {
  if (!utf8)
    return 0;
  if (scale < 1)
    scale = 1;
  if (!mp_ui__has_face(face)) {
    if (len < 0)
      return mp_ui__draw_text(canvas, x, y, utf8, scale, argb);
    char buffer[1024];
    int32_t n = len < (int32_t)sizeof(buffer) - 1 ? len : (int32_t)sizeof(buffer) - 1;
    memcpy(buffer, utf8, (size_t)n);
    buffer[n] = 0;
    return mp_ui__draw_text(canvas, x, y, buffer, scale, argb);
  }
  return face_run(canvas, face, x, y, utf8, len, scale, argb);
}
