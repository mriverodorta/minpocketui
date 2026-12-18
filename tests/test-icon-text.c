/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Icon beside text (2.13.0, MP_UI_FEATURE_ICON_TEXT): mp_ui_icon_text() makes the icon as tall as the text's capitals
 * and centres it on them at every type size, and the layout check reports an icon beside text that is not. */
#include <minpocket/ui/ui.h>

#include <stdio.h>

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);                                         \
      return 1;                                                                                                        \
    }                                                                                                                  \
  } while (0)

static int scene;

static void declare(mp_ui *ui, void *user) {
  (void)user;
  static const uint8_t types[] = {MP_UI_T_SM, MP_UI_T_MD, MP_UI_T_LG, MP_UI_T_XL, MP_UI_T_2XL};
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .gap = MP_UI_SP_4) {
    if (scene == 0) {
      for (unsigned i = 0; i < sizeof types; ++i) {
        mp_ui_open(ui, "line", i, NULL);
        mp_ui_icon_text(ui, "pair", MP_UI_ICON_CLOCK, "Date & time",
                        &(mp_ui_icon_text_props){.size = sizeof(mp_ui_icon_text_props), .type = types[i],
                                                 .fg = MP_UI_C_INFO});
        mp_ui_close(ui);
      }
    } else { /* a hand-sized icon in a row with a title: too big and centred on the line, not the capitals */
      MP_UI_ROW(ui, "header", .align = MP_UI_ALIGN_CENTER, .gap = MP_UI_SP_3) {
        /* mpui-lint: allow MPUI003 -- the misfit the layout check must report */
        mp_ui_icon(ui, "icon", MP_UI_ICON_CLOCK, &(mp_ui_style){.size = sizeof(mp_ui_style), .w = MP_UI_PX(48), .h = MP_UI_PX(48), .icon_fit = 1});
        mp_ui_text(ui, "title", "Date & time", &(mp_ui_style){.size = sizeof(mp_ui_style), .type = MP_UI_T_LG, .lines = 1});
      }
    }
  }
}

int main(void) {
  CHECK(mp_ui_has(MP_UI_FEATURE_ICON_TEXT));
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 960, .height = 720});
  CHECK(ui);
  uint64_t now = 1000000;
  for (int i = 0; i < 3; ++i)
    mp_ui_step(ui, declare, NULL, now += 33333);
  CHECK(mp_ui_layout_issues(ui, NULL, 0) == 0);
  mp_ui_id root = mp_ui_id_of(ui, "root", 0);
  for (unsigned i = 0; i < 5; ++i) { /* the icon's box: 6/5 of the capitals (7 font rows), centred on them */
    mp_ui_id pair = mp_ui_id_child(mp_ui_id_child(root, "line", i), "pair", 0);
    mp_ui_rect icon = {0}, text = {0};
    CHECK(mp_ui_element_box(ui, mp_ui_id_child(mp_ui_id_child(pair, "icon", 0), "icon", 0), &icon) == 0);
    CHECK(mp_ui_element_box(ui, mp_ui_id_child(pair, "text", 0), &text) == 0);
    int s = (int)(text.h / 12), cap = 7 * s, cap_top = text.y + 3 * s; /* Monogram: capitals on rows 3 to 9 */
    CHECK(icon.h - (cap * 6 + 2) / 5 >= -1 && icon.h - (cap * 6 + 2) / 5 <= 1);
    int d = (2 * icon.y + icon.h) - (2 * cap_top + cap);
    CHECK(d >= -2 && d <= 2);
  }
  scene = 1;
  mp_ui_invalidate(ui);
  for (int i = 0; i < 3; ++i)
    mp_ui_step(ui, declare, NULL, now += 33333);
  mp_ui_layout_issue issue[4];
  CHECK(mp_ui_layout_issues(ui, issue, 4) == 1);
  CHECK(issue[0].kind == MP_UI_LAYOUT_ICON_TEXT);
  mp_ui_destroy(ui);
  return 0;
}
