/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Hud: a level indicator (volume, brightness) that slides down from the top edge, in the toast layer. */
#include "components-internal.h"

#include <stddef.h>
#include <stdio.h>

typedef struct hud_state {
  int value;
  uint64_t changed_us; /* last change of value or visibility */
  bool shown;          /* *visible at the last declaration */
} hud_state;

enum { HUD_W = 380, HUD_H = 54, HUD_X = 96, HUD_HIDE_MS = 2000 };

void mp_ui_hud(mp_ui *ui, const char *key, bool *visible, const mp_ui_hud_props *props) {
  if (!ui || !ui->declaring || !visible || !props)
    return;
  int minimum = props->minimum, maximum = props->maximum > props->minimum ? props->maximum : props->minimum + 1;
  int value = props->value < minimum ? minimum : props->value > maximum ? maximum : props->value;
  uint32_t hide_ms = props->hide_after_ms ? props->hide_after_ms : HUD_HIDE_MS;
  mp_ui_id id = mp_ui_id_of(ui, key, 0);
  bool created;
  hud_state *st = mp_ui__state_get(ui, mp_ui__hash_bytes(id, "hud", 3), sizeof(*st), &created);
  if (!st)
    return;
  if (created || st->value != value || st->shown != *visible) {
    st->value = value;
    st->changed_us = ui->now_us;
  }
  if (*visible && ui->now_us >= st->changed_us + (uint64_t)hide_ms * 1000u)
    *visible = false;
  st->shown = *visible;
  if (*visible)
    mp_ui__wake_at(ui, st->changed_us + (uint64_t)hide_ms * 1000u);
  /* The open height of a clip box at the top edge; the panel is pinned to its bottom, so it slides down. */
  mp_ui_open(ui, key, 0, ST(.layer = MP_UI_LAYER_TOAST, .dir = MP_UI_DIR_ROW));
  float shown = mp_ui_animate(ui, "slide", 0, *visible ? (float)HUD_H : 0.0f, MP_UI_SPRING_SNAPPY);
  int height = (int)(shown + 0.5f);
  if (height > 0) {
    int x = props->x ? props->x : HUD_X;
    MP_UI_BOX(ui, "inset", .w = MP_UI_PX(x), .h = MP_UI_PX(1)) {}
    MP_UI_COL(ui, "clip", .w = MP_UI_PX(HUD_W), .h = MP_UI_PX(height), .clip = 1, .justify = MP_UI_ALIGN_END) {
      int percent = (int)(((long)(value - minimum) * 100 + (maximum - minimum) / 2) / (maximum - minimum));
      char text[8];
      snprintf(text, sizeof text, "%d%%", percent);
      const char *label = props->kind == MP_UI_HUD_BRIGHTNESS ? "Brightness" : "Volume";
      MP_UI_ROW(ui, "panel", .w = MP_UI_GROW(1), .h = MP_UI_PX(HUD_H), .bg = MP_UI_C_SURFACE, .border = MP_UI_B_1,
                .border_color = MP_UI_C_BORDER, .px = MP_UI_SP_4, .gap = MP_UI_SP_4, .align = MP_UI_ALIGN_CENTER,
                .fg = MP_UI_C_FG, .type = MP_UI_T_SM) {
        mp_ui_text(ui, "label", label, ST(.lines = 1));
        MP_UI_ROW(ui, "track", .w = MP_UI_GROW(1), .h = MP_UI_PX(8), .bg = MP_UI_C_TRACK) {
          /* The fill is a share of the track and follows the value with a spring. */
          float fill = mp_ui_animate(ui, "fill", 0, (float)(value - minimum) / (float)(maximum - minimum),
                                     MP_UI_SPRING_SNAPPY);
          int pct = (int)(fill * 100.0f + 0.5f);
          if (pct > 0)
            MP_UI_BOX(ui, "fill", .w = MP_UI_PCT(pct > 100 ? 100 : pct), .h = MP_UI_GROW(1), .bg = MP_UI_C_ACCENT) {}
        }
        /* "100%" at its laid-out width (text_px counts the last glyph's ink only, the layout its whole advance). */
        int value_w = mp_ui__text_px(ui, "100%", MP_UI_T_SM) + mp_ui_theme_type_scale(ui->theme, MP_UI_T_SM);
        MP_UI_ROW(ui, "value", .w = MP_UI_PX(value_w), .justify = MP_UI_ALIGN_END) {
          mp_ui_text(ui, "text", text, ST(.lines = 1));
        }
      }
    }
  }
  mp_ui_close(ui);
}
