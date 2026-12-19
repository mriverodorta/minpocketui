/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Usage row (2.19.0, MP_UI_FEATURE_USAGE_ROW): a value row under its key, then the bar as the box (key, 1) right
 * under it and as wide; the bar lights more pixels as percent grows, percent is clamped to 0-100, the row takes
 * focus by its key like a value row, and nothing is cut or outside its parent. */
#include <minpocket/ui/ui.h>

#include <stdio.h>
#include <stdlib.h>

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);                                         \
      return 1;                                                                                                        \
    }                                                                                                                  \
  } while (0)

enum { W = 480, H = 240 };
static int percent;

static void declare(mp_ui *ui, void *user) {
  (void)user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .p = MP_UI_SP_2) {
    mp_ui_usage_row(ui, "card", "Games card", "82.1 of 119 GB", percent, NULL);
    mp_ui_value_row(ui, "after", "Next", "row", NULL);
  }
}

static uint32_t px[W * H];
static uint64_t now = 1000000;

/* Renders; returns the count of pixels inside the bar's box that are not the bar's empty track colour, or -1. */
static int draw(mp_ui *ui, int p, mp_ui_rect *row, mp_ui_rect *bar) {
  percent = p;
  mp_ui_step(ui, declare, NULL, now += 33333);
  mp_ui_target t = {.size = sizeof t, .pixels = px, .width = W, .height = H, .stride = W};
  mp_ui_invalidate(ui);
  if (mp_ui_render(ui, &t, NULL, 0) < 0)
    return -1;
  mp_ui_id root = mp_ui_id_of(ui, "root", 0);
  if (mp_ui_element_box(ui, mp_ui_id_child(root, "card", 0), row) != 0 ||
      mp_ui_element_box(ui, mp_ui_id_child(root, "card", 1), bar) != 0)
    return -1;
  uint32_t track = px[bar->y * W + bar->x + bar->w - 1]; /* the right end: empty below 100 % */
  int lit = 0;
  for (int y = bar->y; y < bar->y + bar->h; ++y)
    for (int x = bar->x; x < bar->x + bar->w; ++x)
      lit += px[y * W + x] != track;
  return lit;
}

int main(void) {
  CHECK(mp_ui_has(MP_UI_FEATURE_USAGE_ROW));
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = W, .height = H});
  CHECK(ui);
  mp_ui_rect row, bar;
  int none = draw(ui, 0, &row, &bar);
  CHECK(none == 0);
  CHECK(bar.y >= row.y + row.h && bar.h > 0); /* under the row */
  CHECK(bar.x == row.x && bar.w == row.w);    /* as wide as the row */
  int some = draw(ui, 30, &row, &bar);
  int most = draw(ui, 69, &row, &bar);
  CHECK(some > 0 && most > some);
  CHECK(draw(ui, -5, &row, &bar) == none); /* clamped */
  int full = draw(ui, 100, &row, &bar);
  CHECK(draw(ui, 150, &row, &bar) == full);
  CHECK(mp_ui_layout_issues(ui, NULL, 0) == 0);
  /* focus by its key, like a value row */
  mp_ui_focus(ui, mp_ui_id_child(mp_ui_id_of(ui, "root", 0), "card", 0));
  draw(ui, 69, &row, &bar);
  CHECK(mp_ui_focused(ui) == mp_ui_id_child(mp_ui_id_of(ui, "root", 0), "card", 0));
  mp_ui_destroy(ui);
  puts("usage-row: ok");
  return 0;
}
