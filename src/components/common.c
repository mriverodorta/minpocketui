/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Helpers shared by the settings components, and the settings row. */
#include "components-internal.h"

#include <string.h>

#include "../core/canvas.h"

mp_ui_row_props mp_ui__row_props(const mp_ui_row_props *props) {
  mp_ui_row_props p;
  memset(&p, 0, sizeof(p));
  if (props) {
    size_t n = props->size ? (props->size < sizeof(p) ? props->size : sizeof(p)) : sizeof(p);
    memcpy(&p, props, n);
  }
  p.size = sizeof(p);
  return p;
}

bool *mp_ui__flag(mp_ui *ui, mp_ui_id id, const char *what) {
  static bool spare;
  bool *flag = mp_ui__state_get(ui, mp_ui__hash_bytes(id, what, strlen(what)), sizeof(bool), NULL);
  if (flag)
    return flag;
  spare = false; /* the store is full: behave as a flag that never stays set */
  return &spare;
}

int mp_ui__text_px(const mp_ui *ui, const char *text, uint8_t type) {
  int scale = mp_ui_theme_type_scale(ui->theme, type ? type : MP_UI_T_MD);
  if (mp_ui__face_of(ui)) /* 2.1.0: a host face's advance (its ink is not known here) */
    return mp_ui__face_width(mp_ui__face_of(ui), text, -1, scale);
  int count = 0;
  for (const unsigned char *s = (const unsigned char *)text; s && *s; ++s)
    count += (*s & 0xc0) != 0x80;
  return count ? ((count - 1) * MP_UI__GLYPH_ADVANCE + (MP_UI__GLYPH_ADVANCE - 1)) * scale : 0;
}

bool mp_ui__row_begin(mp_ui *ui, const char *key, const mp_ui_row_props *props) {
  mp_ui_id id = mp_ui_id_of(ui, key, 0);
  bool lit = mp_ui_has_focus(ui, id, true);
  /* Muted, as mp_ui_setting_row(): FG_SUBTLE is the value colour in the theme roles. */
  uint8_t ink = props->disabled ? MP_UI_C_FG_MUTED : (lit ? MP_UI_C_FOCUS_FG : MP_UI_C_FG);
  mp_ui_open(ui, key, 0,
             ST(.dir = MP_UI_DIR_ROW, .w = MP_UI_GROW(1), .h = MP_UI_FIXED(MP_UI_SZ_ROW_SETTING), .px = MP_UI_SP_2,
                .align = MP_UI_ALIGN_CENTER, .focus = props->disabled ? 0 : MP_UI_FOCUSABLE, /* 2.10.0: skipped */
                .bg = lit ? MP_UI_C_FOCUS_BG : MP_UI_C_BG,
                .fg = ink, .type = MP_UI_T_SM, .transition = MP_UI__FOCUS_SPRING));
  return lit;
}

bool *mp_ui__row_info(mp_ui *ui, const mp_ui_row_props *props) {
  if (!props->info || !*props->info)
    return NULL;
  bool *open = mp_ui__flag(ui, mp_ui_last_id(ui), "info-open");
  mp_ui_handles(ui, MP_UI_ACT_INFO, "Info");
  if (mp_ui_took(ui, MP_UI_ACT_INFO))
    *open = true;
  return open;
}

void mp_ui__row_label(mp_ui *ui, const char *label) {
  /* 2.15.0: at least 16 px between a label that ends in dots and its value (they were one space apart) */
  mp_ui_text(ui, "label", label, ST(.lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
  mp_ui_spacer(ui, "space");
  mp_ui_open(ui, "gap", 0, ST(.w = MP_UI_PX(16), .h = MP_UI_PX(1)));
  mp_ui_close(ui);
}

void mp_ui__row_end(mp_ui *ui, const char *label, const mp_ui_row_props *props, bool *info_open) {
  if (info_open && *info_open)
    mp_ui_info_dialog(ui, "info", info_open, label, props->info);
  mp_ui_close(ui);
}

uint8_t mp_ui__row_value_color(bool lit, const mp_ui_row_props *props) {
  if (props->disabled)
    return MP_UI_C_BORDER_STRONG;
  return lit ? MP_UI_C_FOCUS_FG : MP_UI_C_FG_SUBTLE;
}

/* A piece's width as the layout counts it: whole advances (2.18.1; the ink width is a pixel per scale shorter, so a
 * piece that just fitted by ink wrapped again in the layout and left a blank line). */
static int piece_px(const mp_ui *ui, const char *piece, uint8_t type) {
  int px = mp_ui__text_px(ui, piece, type);
  return px && !mp_ui__face_of(ui) ? px + mp_ui_theme_type_scale(ui->theme, type) : px;
}

/* 2.15.0: text with a line break inside every word wider than width (logical pixels), after the last letter that
 * fits, so a path or a code without spaces wraps like the rest; text itself when no word needs one (or it is longer
 * than out holds). */
const char *mp_ui__break_long_words(const mp_ui *ui, const char *text, int width, uint8_t type, char *out, size_t size) {
  size_t len = text ? strlen(text) : 0;
  if (width <= 0 || !len || 2 * len + 1 > size)
    return text;
  char piece[256];
  bool changed = false;
  size_t o = 0;
  for (const char *s = text; *s;) {
    if (*s == ' ' || *s == '\n') {
      out[o++] = *s++;
      continue;
    }
    size_t word = strcspn(s, " \n");
    bool wide = word >= sizeof piece;
    if (!wide) {
      memcpy(piece, s, word);
      piece[word] = '\0';
      wide = piece_px(ui, piece, type) > width;
    }
    for (size_t start = 0; start < word;) {
      size_t fit = word;
      if (wide) { /* the longest run of whole code points from start that fits (at least one) */
        fit = start;
        for (size_t next = start; next < word;) {
          size_t after = next + 1;
          while (after < word && ((unsigned char)s[after] & 0xc0) == 0x80)
            ++after;
          if (after - start >= sizeof piece)
            break;
          memcpy(piece, s + start, after - start);
          piece[after - start] = '\0';
          if (fit > start && piece_px(ui, piece, type) > width)
            break;
          fit = next = after;
        }
      }
      memcpy(out + o, s + start, fit - start);
      o += fit - start;
      start = fit;
      if (start < word) {
        out[o++] = '\n';
        changed = true;
      }
    }
    s += word;
  }
  out[o] = '\0';
  return changed ? out : text;
}
