/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Legend bar: derived from the actions declared along the focused path. */
#include "components-internal.h"

#include <string.h>

/* Left to right, after the D-pad pair (2.0.0-pre.7: Left and Right legends share one item, "Browse"). Select
 * (2.0.0-pre.6) leads, as the v1 file manager's Places; L2/R2 follow the shoulders. */
static const uint8_t order[] = {MP_UI_ACT_SELECT,    MP_UI_ACT_INFO,      MP_UI_ACT_SECONDARY, MP_UI_ACT_MENU,
                                MP_UI_ACT_ACCEPT,    MP_UI_ACT_BACK,      MP_UI_ACT_PAGE_PREV, MP_UI_ACT_PAGE_NEXT,
                                MP_UI_ACT_L2,        MP_UI_ACT_R2};

/* Nearest legend for each action from node up to its modal layer. */
static void collect(const mp_ui *ui, mp_ui_id focus, const char *legend[MP_UI_ACT_COUNT_]) {
  int32_t f = mp_ui__find_node(ui, focus);
  if (f >= 0) {
    for (int32_t i = f; i >= 0; i = ui->nodes[i].parent) {
      for (int h = 0; h < ui->handler_count; ++h)
        if (ui->handlers[h].node == i && !legend[ui->handlers[h].action])
          legend[ui->handlers[h].action] = ui->handlers[h].legend;
      if (ui->nodes[i].style.layer == MP_UI_LAYER_MODAL)
        break;
    }
    return;
  }
  /* Not declared yet in this declaration: use the last layout. */
  for (int32_t i = 0; i < ui->prev_count; ++i) {
    if (ui->prev[i].id != focus)
      continue;
    for (int32_t n = i; n >= 0; n = ui->prev[n].parent) {
      for (int h = 0; h < ui->prev_handler_count; ++h)
        if (ui->prev_handlers[h].node == n && !legend[ui->prev_handlers[h].action])
          legend[ui->prev_handlers[h].action] = ui->prev_handlers[h].legend;
      if (ui->prev[n].layer == MP_UI_LAYER_MODAL)
        break;
    }
    return;
  }
}

void mp_ui_legend_bar(mp_ui *ui, const char *key, const mp_ui_legend_props *props) {
  if (!ui || !ui->declaring)
    return;
  mp_ui_legend_props p = {0};
  if (props) {
    size_t n = props->size ? (props->size < sizeof(p) ? props->size : sizeof(p)) : sizeof(p);
    memcpy(&p, props, n);
  }
  bool slots = p.layout == MP_UI_LEGEND_SLOTS, inline_ = p.layout == MP_UI_LEGEND_INLINE;
  int32_t parent = ui->open_depth ? ui->open_stack[ui->open_depth - 1] : -1;
  bool in_layer = parent >= 0 && mp_ui__in_layer(ui, parent);
  const char *legend[MP_UI_ACT_COUNT_] = {0};
  collect(ui, mp_ui__legend_focus(ui, in_layer), legend);
  /* Top insets put the label's capitals on the glyph's centre line; the inline layout centres both instead. */
  uint8_t glyph_inset = inline_ ? MP_UI_SP_0 : MP_UI_SP_2_5, label_inset = inline_ ? MP_UI_SP_0 : MP_UI_SP_1;
  uint8_t across = inline_ ? MP_UI_ALIGN_CENTER : MP_UI_ALIGN_START;
  /* 2.15.0: as tall as what it shows (the glyph's inset and the label's line, 40 px), and 40 when empty, so it never
   * changes height; it was 32 with its content 8 px below it, which every screen padded with a spacer. */
  MP_UI_ROW(ui, key, .w = MP_UI_GROW(1), .h = MP_UI_FIT, .exact = inline_ ? 0 : MP_UI_PX_MIN_H, .min_h_px = 40,
            .pr = slots ? MP_UI_SP_0 : MP_UI_SP_2_5, .justify = MP_UI_ALIGN_END, .align = across,
            .fg = MP_UI_C_FG_MUTED, .type = MP_UI_T_SM) {
    MP_UI_ROW(ui, "items", .w = slots ? MP_UI_FIXED(MP_UI_SZ_LEGEND_SLOTS) : MP_UI_FIT,
              .h = inline_ ? MP_UI_FIT : MP_UI_GROW(1), .align = across) {
      const char *pair = legend[MP_UI_ACT_LEFT] ? legend[MP_UI_ACT_LEFT] : legend[MP_UI_ACT_RIGHT];
      if (pair) {
        mp_ui_open(ui, "item", MP_UI_ACT_LEFT,
                   ST(.dir = MP_UI_DIR_ROW, .w = slots ? MP_UI_GROW(1) : MP_UI_FIT,
                      .pl = slots ? MP_UI_SP_1_5 : MP_UI_SP_4, .gap = slots ? MP_UI_SP_2_5 : MP_UI_SP_1_5, .align = across));
        MP_UI_ROW(ui, "glyph", .pt = glyph_inset, .gap = MP_UI_SP_1) {
          if (legend[MP_UI_ACT_LEFT])
            mp_ui_icon(ui, "left", MP_UI_GLYPH_LEFT, NULL);
          if (legend[MP_UI_ACT_RIGHT])
            mp_ui_icon(ui, "right", MP_UI_GLYPH_RIGHT, NULL);
        }
        mp_ui_text(ui, "label", pair, ST(.lines = 1, .pt = label_inset));
        mp_ui_close(ui);
      }
      for (unsigned k = 0; k < sizeof(order); ++k) {
        const char *text = legend[order[k]];
        if (!text)
          continue;
        mp_ui_open(ui, "item", order[k],
                   ST(.dir = MP_UI_DIR_ROW, .w = slots ? MP_UI_GROW(1) : MP_UI_FIT,
                      .pl = slots ? MP_UI_SP_1_5 : MP_UI_SP_4, .gap = slots ? MP_UI_SP_2_5 : MP_UI_SP_1_5, .align = across));
        MP_UI_COL(ui, "glyph", .pt = glyph_inset) {
          mp_ui_icon(ui, "icon", mp_ui_action_glyph(ui, (mp_ui_action)order[k]), NULL);
        }
        mp_ui_text(ui, "label", text, ST(.lines = 1, .pt = label_inset));
        mp_ui_close(ui);
      }
    }
  }
}
