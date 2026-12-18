/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Page (header + scrolling rows) and Rail (category list). */
#include "components-internal.h"

#include <string.h>

void mp_ui_page_begin(mp_ui *ui, const char *key, const mp_ui_page_props *props, mp_ui_id back_to) {
  mp_ui_page_props p;
  memset(&p, 0, sizeof(p));
  if (props) {
    size_t n = props->size ? (props->size < sizeof(p) ? props->size : sizeof(p)) : sizeof(p);
    memcpy(&p, props, n);
  }
  mp_ui_open(ui, key, 0,
             ST(.dir = MP_UI_DIR_COL, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .gap = MP_UI_SP_3,
                .focus = MP_UI_FOCUS_GROUP | MP_UI_FOCUS_WRAP)); /* 2.6.0: Up/Down wrap and stay in the page */
  if (back_to) {
    mp_ui_handles(ui, MP_UI_ACT_BACK, "Back");
    if (mp_ui_took(ui, MP_UI_ACT_BACK))
      mp_ui_focus(ui, back_to);
  }
  MP_UI_ROW(ui, "header", .w = MP_UI_GROW(1), .h = MP_UI_PX(40), .pl = MP_UI_SP_2, .gap = MP_UI_SP_5,
            .align = MP_UI_ALIGN_CENTER, .fg = MP_UI_C_FG_SUBTLE) {
    if (p.icon) /* 2.13.0: as tall as the title's capitals and centred on them */
      mp_ui__icon_beside(ui, "icon", p.icon, MP_UI_T_MD, 0);
    mp_ui_text(ui, "title", p.title ? p.title : "",
               ST(.type = MP_UI_T_MD, .lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
  }
  mp_ui_open(ui, "rows", 0,
             ST(.dir = MP_UI_DIR_COL, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .gap = MP_UI_SP_1_5,
                .scroll = MP_UI_SCROLL_Y));
}

void mp_ui_page_end(mp_ui *ui) {
  mp_ui_close(ui); /* rows */
  mp_ui_close(ui); /* page */
}

bool mp_ui_rail(mp_ui *ui, const char *key, unsigned *selected, const mp_ui_rail_item *items, unsigned count,
                mp_ui_id content) {
  return mp_ui_rail_with(ui, key, selected, items, count, content, NULL);
}

bool mp_ui_rail_with(mp_ui *ui, const char *key, unsigned *selected, const mp_ui_rail_item *items, unsigned count,
                     mp_ui_id content, const mp_ui_rail_props *props) {
  if (!ui || !selected || !items || !count)
    return false;
  bool list = props && props->list;
  unsigned before = *selected;
  if (*selected >= count)
    *selected = count - 1;
  mp_ui_id rail_id = mp_ui_id_of(ui, key, 0);
  mp_ui_id items_id = mp_ui__make_id(rail_id, "items", 0);
  bool created = false;
  mp_ui__state_get(ui, mp_ui__hash_bytes(rail_id, "seen", 4), 1, &created);
  bool *info_open = mp_ui__flag(ui, rail_id, "info-open");
  /* Expanded while an item or its info dialog has focus. The rail is not
   * declared yet in this pass, so look for its items by ID; the first
   * declaration focuses the selected item, so it starts expanded. */
  bool within = created || (info_open && *info_open);
  for (unsigned i = 0; i < count && !within; ++i)
    within = mp_ui_has_focus(ui, mp_ui__make_id(mp_ui__make_id(items_id, "cell", i), "item", 0), false);
  int inset = mp_ui_theme_space(ui->theme, MP_UI_SP_1_5);
  float target = (float)(mp_ui_theme_size(ui->theme, within ? MP_UI_SZ_RAIL_EXPANDED : MP_UI_SZ_RAIL) + inset);
  int width = (int)(mp_ui_animate(ui, "width", 0, target, MP_UI_SPRING_SNAPPY) + 0.5f);
  bool labels = width > mp_ui_theme_size(ui->theme, MP_UI_SZ_RAIL) + 2 * inset;
  unsigned *info_item = mp_ui__state_get(ui, mp_ui__hash_bytes(rail_id, "info-item", 9), sizeof(unsigned), NULL);

  MP_UI_ROW(ui, key, .h = MP_UI_GROW(1), .fg = MP_UI_C_FG) {
    MP_UI_COL(ui, "items", .w = MP_UI_PX(width), .h = MP_UI_GROW(1), .pt = MP_UI_SP_0, .gap = list ? MP_UI_SP_1_5 : MP_UI_SP_UNSET, .clip = 1,
              .focus = MP_UI_FOCUS_GROUP | MP_UI_FOCUS_WRAP, .type = MP_UI_T_SM) {
      for (unsigned i = 0; i < count; ++i) {
        mp_ui_open(ui, "cell", i, ST(.w = MP_UI_GROW(1), .h = list ? MP_UI_FIT : MP_UI_GROW(1), .pl = MP_UI_SP_1_5));
        mp_ui_id item_id = mp_ui_id_of(ui, "item", 0);
        bool lit = mp_ui_has_focus(ui, item_id, false);
        int item_w = width - 3 * inset;
        mp_ui_open(ui, "item", 0,
                   ST(.dir = MP_UI_DIR_ROW, .w = MP_UI_PX(item_w > 0 ? item_w : 0),
                      .h = MP_UI_FIXED(MP_UI_SZ_RAIL_ITEM), .pl = MP_UI_SP_2_5, .gap = MP_UI_SP_6,
                      .align = MP_UI_ALIGN_CENTER, .focus = MP_UI_FOCUSABLE, .bg = lit ? MP_UI_C_FOCUS_BG : MP_UI_C_BG,
                      .fg = lit ? MP_UI_C_FOCUS_FG : MP_UI_C_FG, .transition = MP_UI__FOCUS_SPRING));
        mp_ui_handles(ui, MP_UI_ACT_ACCEPT, "Open");
        if (mp_ui_took(ui, MP_UI_ACT_ACCEPT) && content)
          mp_ui_focus(ui, content);
        if (items[i].info && *items[i].info) {
          mp_ui_handles(ui, MP_UI_ACT_INFO, "Info");
          if (mp_ui_took(ui, MP_UI_ACT_INFO) && info_item) {
            *info_open = true;
            *info_item = i;
          }
        }
        if (lit)
          *selected = i; /* selection follows focus */
        if (created && i == *selected)
          mp_ui_focus(ui, item_id); /* first declaration: start on the selected category */
        uint8_t icon_ink = lit ? MP_UI_C_FOCUS_FG : MP_UI_C_FG;
        mp_ui__icon_beside(ui, "icon", items[i].icon, 0, icon_ink); /* 2.13.0: the labels' capitals */
        if (labels)
          mp_ui_text(ui, "label", items[i].label ? items[i].label : "", ST(.lines = 1));
        mp_ui_close(ui);
        mp_ui_close(ui);
      }
    }
    mp_ui_open(ui, "divider", 0, ST(.w = MP_UI_PX(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BORDER));
    mp_ui_close(ui);
    mp_ui_open(ui, "gutter", 0, ST(.w = MP_UI_PX(inset), .h = MP_UI_PX(1)));
    mp_ui_close(ui);
    if (*info_open && info_item && *info_item < count)
      mp_ui_info_dialog(ui, "info", info_open, items[*info_item].label, items[*info_item].info);
  }
  return *selected != before;
}
