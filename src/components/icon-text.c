/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Icon beside text (2.13.0, MP_UI_FEATURE_ICON_TEXT): an icon next to one line of text is as tall as the text's
 * capitals and centred on them, in every face. A box as tall as the text's line holds the icon, so a row that centres
 * its children keeps both on one middle. The layout check reports pairs that break this (MP_UI_LAYOUT_ICON_TEXT). */
#include "components-internal.h"
#include "../core/canvas.h"

#include <string.h>

void mp_ui__icon_beside_metrics(const mp_ui *ui, uint8_t type, int *line, int *edge, int *top) {
  int scale = ui->scale > 0 ? ui->scale : 1;
  int s = mp_ui__type_scale(ui, type);
  int baseline = 0;
  const mp_ui_text_face *face = mp_ui__has_face(&ui->face) ? &ui->face : NULL;
  int cell = mp_ui__face_cell(face, s, &baseline);
  int cap = MP_UI__CAP_ROWS * s;
  /* Icons are drawn in the middle 20 pixels of their 24 pixel grid: a box 6/5 of the capitals draws them as tall. */
  int e = (cap * 6 + 2) / 5;
  int t = baseline - cap / 2 - e / 2; /* the capitals' middle is cap/2 above the baseline */
  if (t < 0)
    t = 0;
  if (line)
    *line = (cell + scale - 1) / scale;
  if (edge)
    *edge = (e + scale / 2) / scale;
  if (top)
    *top = (t + scale / 2) / scale;
}

void mp_ui__icon_beside(mp_ui *ui, const char *key, uint16_t icon, uint8_t type, uint8_t fg) {
  int line = 0, edge = 0, top = 0;
  if (!type) { /* the type the open element passes on */
    int32_t parent = ui->open_depth ? ui->open_stack[ui->open_depth - 1] : -1;
    type = parent >= 0 && ui->nodes[parent].type ? ui->nodes[parent].type : MP_UI_T_MD;
  }
  mp_ui__icon_beside_metrics(ui, type, &line, &edge, &top);
  mp_ui_open(ui, key, 0,
             ST(.dir = MP_UI_DIR_COL, .w = MP_UI_FIT, .h = MP_UI_PX((uint16_t)line), .exact = MP_UI_PX_PAD,
                .pad_px = {0, 0, (uint16_t)top, 0}));
  mp_ui_icon(ui, "icon", icon, ST(.w = MP_UI_PX((uint16_t)edge), .h = MP_UI_PX((uint16_t)edge), .fg = fg, .icon_fit = 1));
  mp_ui_close(ui);
}

void mp_ui_icon_text(mp_ui *ui, const char *key, uint16_t icon, const char *text, const mp_ui_icon_text_props *props_in) {
  if (!ui || !key)
    return;
  mp_ui_icon_text_props p = {0};
  if (props_in)
    memcpy(&p, props_in, props_in->size && props_in->size < sizeof(p) ? props_in->size : sizeof(p));
  uint8_t type = p.type ? p.type : MP_UI_T_MD;
  MP_UI_ROW(ui, key, .w = p.grow ? MP_UI_GROW(1) : MP_UI_FIT, .align = MP_UI_ALIGN_CENTER, .gap = MP_UI_SP_3,
            .fg = p.fg) {
    if (icon)
      mp_ui__icon_beside(ui, "icon", icon, type, p.icon_fg);
    mp_ui_text(ui, "text", text ? text : "", ST(.type = type, .lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
  }
}
