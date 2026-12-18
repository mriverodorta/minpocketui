/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* 2.12.0: ids that stop being declared leave the layout. A list walked from its first row to its last declares
 * thousands of row ids over time (each window of rows has its own), and a screen that changes page makes new ids for
 * everything on it. Clay's element map kept every id it had ever seen and, once full, left new elements out without an
 * error: their boxes could not be found, so focus, scrolling and the layout check stopped working for them. After a
 * long walk and many page changes, every element on screen must still have its box. */
#include <minpocket/ui/ui.h>

#include <stdio.h>

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);                                         \
      return 1;                                                                                                        \
    }                                                                                                                  \
  } while (0)

enum { COUNT = 3000 };
static unsigned focus, page;

static void row(mp_ui *ui, unsigned index, void *user) {
  (void)user;
  char title[32];
  snprintf(title, sizeof title, "Row %u", index);
  mp_ui_list_item(ui, &(mp_ui_list_item_props){.size = sizeof(mp_ui_list_item_props), .title = title,
                                               .detail = "Detail"});
}

static void declare(mp_ui *ui, void *user) {
  (void)user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG) {
    mp_ui_open(ui, "page", page,
               &(mp_ui_style){.size = sizeof(mp_ui_style), .dir = MP_UI_DIR_COL, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)});
    mp_ui_list(ui, "rows", COUNT, &focus, row, NULL,
               &(mp_ui_list_props){.size = sizeof(mp_ui_list_props), .accept = "Open",
                                   .pages = MP_UI_LIST_PAGES_SHOULDERS});
    mp_ui_close(ui);
  }
}

static void settle(mp_ui *ui, uint64_t *now) {
  int64_t due = mp_ui_step(ui, declare, NULL, *now += 33333);
  for (int i = 0; i < 40 && due != MP_UI_IDLE && due < 400000; ++i)
    due = mp_ui_step(ui, declare, NULL, *now += (uint64_t)(due > 0 ? due : 1));
}

int main(void) {
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 960, .height = 720});
  CHECK(ui);
  uint64_t now = 1000000;
  settle(ui, &now);
  mp_ui_id rows = mp_ui_id_child(mp_ui_id_child(mp_ui_id_of(ui, "root", 0), "page", 0), "rows", 0);
  mp_ui_focus(ui, rows);
  /* the page changes keep focus on the list: each new page's list takes it */
  settle(ui, &now);
  /* down a page at a time to the last row: every window of rows declares new ids */
  for (int i = 0; i < COUNT && focus + 1 < COUNT; ++i) {
    mp_ui_input(ui, MP_UI_ACT_PAGE_NEXT, true, now += 1000);
    mp_ui_step(ui, declare, NULL, now += 1000);
    mp_ui_input(ui, MP_UI_ACT_PAGE_NEXT, false, now += 1000);
    settle(ui, &now);
  }
  if (focus != COUNT - 1)
    fprintf(stderr, "the walk stopped at row %u of %u\n", focus, COUNT);
  CHECK(focus == COUNT - 1);
  /* and many page changes: everything on each page has new ids */
  for (page = 1; page <= 64; ++page) {
    mp_ui_invalidate(ui); /* a screen that changed its state declares again */
    settle(ui, &now);
  }
  --page;
  rows = mp_ui_id_child(mp_ui_id_child(mp_ui_id_of(ui, "root", 0), "page", page), "rows", 0);
  mp_ui_rect box;
  CHECK(mp_ui_element_box(ui, rows, &box) == 0 && box.h > 0);
  CHECK(mp_ui_element_box(ui, mp_ui_id_child(mp_ui_id_child(rows, "rows", 0), "row", focus), &box) == 0 && box.h > 0);
  CHECK(mp_ui_layout_issues(ui, NULL, 0) == 0);
  mp_ui_destroy(ui);
  puts("id-churn ok");
  return 0;
}
