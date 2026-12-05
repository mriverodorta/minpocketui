/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#include "canvas.h"

#include "monogram-data.h"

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
