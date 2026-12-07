/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Collections through the public API: a virtualised List (only the rows that fit are declared, whatever the count),
 * moving, holding, paging, wrapping and leaving at the ends, Accept and the screen's own actions, the empty state,
 * and the timers of Progress and Spinner. Ends with the long-list benchmark: a step costs the same with 50 and with
 * 5,000 entries. */
#include <minpocket/ui/ui.h>

#include <stdio.h>
#include <string.h>
#include <time.h>

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);                                         \
      return 1;                                                                                                        \
    }                                                                                                                  \
  } while (0)

typedef struct model {
  unsigned count, focused, rows_declared, lowest, highest;
  bool menu_open, wrap, opened, busy, spinner, renaming, renamed, long_title, scroll;
  uint8_t pages;
  char name[64];
  int refusals, menu_value, menu_picks;
  unsigned marked, marks;
  mp_ui_id list, button;
} model;

static void row(mp_ui *ui, unsigned index, void *user) {
  model *m = user;
  m->rows_declared++;
  if (index < m->lowest)
    m->lowest = index;
  if (index > m->highest)
    m->highest = index;
  char title[128];
  if (m->long_title && index == 0)
    snprintf(title, sizeof(title), "A very long file name that cannot fit in one row of this list, ending here.txt");
  else
    snprintf(title, sizeof(title), "Entry %u", index);
  mp_ui_list_item(ui, &(mp_ui_list_item_props){.size = sizeof(mp_ui_list_item_props), .icon = MP_UI_ICON_FOLDER,
                                                .title = title, .detail = "4 KiB", .selected = index == m->marked});
}

static void actions(mp_ui *ui, unsigned focused, void *user) {
  model *m = user;
  mp_ui_handles(ui, MP_UI_ACT_SECONDARY, "Mark");
  if (mp_ui_took(ui, MP_UI_ACT_SECONDARY)) {
    m->marked = focused;
    m->marks++;
  }
}

static const char *refuse_once(void *user, const char *text) {
  model *m = user;
  (void)text;
  return m->refusals++ ? NULL : "That name already exists.";
}

static void declare(mp_ui *ui, void *user) {
  model *m = user;
  m->rows_declared = 0;
  m->lowest = ~0u;
  m->highest = 0;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM) {
    m->button = mp_ui_id_of(ui, "above", 0);
    mp_ui_open(ui, "above", 0, &(mp_ui_style){.size = sizeof(mp_ui_style), .h = MP_UI_PX(30), .w = MP_UI_GROW(1),
                                               .focus = MP_UI_FOCUSABLE});
    mp_ui_close(ui);
    m->list = mp_ui_id_of(ui, "list", 0);
    if (mp_ui_list(ui, "list", m->count, &m->focused, row, m,
                   &(mp_ui_list_props){.size = sizeof(mp_ui_list_props), .wrap = m->wrap, .pages = m->pages, .scroll_titles = m->scroll,
                                       .accept = "Open", .actions = actions, .actions_user = m,
                                       .empty = &(mp_ui_empty_state_props){.title = "Empty folder"}}))
      m->opened = true;
    if (mp_ui_text_dialog(ui, "rename", &m->renaming, "Current name", m->name, sizeof(m->name),
                          &(mp_ui_text_field_props){.size = sizeof(mp_ui_text_field_props), .select_all = true,
                                                    .title = "Rename file", .confirm = "Save",
                                                    .validate = refuse_once, .user = m}))
      m->renamed = true;
    static const mp_ui_choice commands[] = {{"View details", 0}, {"Rename", 1}, {"Refresh folder", 2}};
    if (mp_ui_menu_dialog(ui, "menu", &m->menu_open, "Actions", &m->menu_value, commands, 3))
      m->menu_picks++;
    if (m->busy)
      mp_ui_progress(ui, "busy", -1, NULL);
    if (m->spinner)
      mp_ui_spinner(ui, "spinner", NULL);
    mp_ui_legend_bar(ui, "legend", NULL);
  }
}

static uint64_t now = 1000000;

static int64_t settle(mp_ui *ui, model *m) {
  int64_t due = mp_ui_step(ui, declare, m, now);
  for (int i = 0; i < 20 && due == 0; ++i)
    due = mp_ui_step(ui, declare, m, now += 1);
  return due;
}

/* Steps until nothing moves (title scrolling, progress, spinners), then returns the step's answer. */
static int64_t rest(mp_ui *ui, model *m) {
  int64_t due = settle(ui, m);
  for (int i = 0; i < 100 && due != MP_UI_IDLE && due <= 33334; ++i)
    due = mp_ui_step(ui, declare, m, now += (uint64_t)(due > 0 ? due : 1));
  return due;
}

static void press(mp_ui *ui, model *m, mp_ui_action action) {
  now += 200000;
  mp_ui_input(ui, action, true, now);
  mp_ui_input(ui, action, false, now);
  mp_ui_step(ui, declare, m, now);
  settle(ui, m);
}

/* The fastest of 30 forced layouts, in microseconds (the minimum is the least noisy). */
static double layout_us(mp_ui *ui, model *m) {
  double best = 1e9;
  for (int i = 0; i < 30; ++i) {
    mp_ui_invalidate(ui);
    mp_ui_step(ui, declare, m, now += 1000);
    mp_ui_stats stats = {.size = sizeof(stats)};
    mp_ui_stats_get(ui, &stats);
    if (stats.layout_us < best)
      best = stats.layout_us;
  }
  return best;
}

static mp_ui_id row_id(const model *m, unsigned index) {
  return mp_ui_id_child(mp_ui_id_child(m->list, "rows", 0), "row", index);
}

static bool declared(const mp_ui *ui, const model *m, unsigned index) {
  mp_ui_rect box;
  return mp_ui_element_box(ui, row_id(m, index), &box) == 0;
}

/* Renders the whole frame once things rest and returns a hash of it. */
static uint64_t frame_hash(mp_ui *ui, model *m) {
  static uint32_t px[640 * 600];
  rest(ui, m);
  mp_ui_rect rects[MP_UI_MAX_DAMAGE_RECTS];
  mp_ui_target target = {.size = sizeof(mp_ui_target), .pixels = px, .width = 640, .height = 600, .age = 0};
  mp_ui_render(ui, &target, rects, MP_UI_MAX_DAMAGE_RECTS);
  uint64_t h = 1469598103934665603ull;
  for (size_t i = 0; i < sizeof(px) / sizeof(px[0]); ++i)
    h = (h ^ px[i]) * 1099511628211ull;
  return h;
}

static double step_us(mp_ui *ui, model *m, int presses) {
  struct timespec a, b;
  clock_gettime(CLOCK_MONOTONIC, &a);
  for (int i = 0; i < presses; ++i) {
    now += 200000;
    mp_ui_input(ui, MP_UI_ACT_DOWN, true, now);
    mp_ui_input(ui, MP_UI_ACT_DOWN, false, now);
    mp_ui_step(ui, declare, m, now);
  }
  clock_gettime(CLOCK_MONOTONIC, &b);
  return ((b.tv_sec - a.tv_sec) * 1e9 + (b.tv_nsec - a.tv_nsec)) / 1e3 / presses;
}

int main(void) {
  /* 600 logical pixels: 30 above, the legend bar below, 39-pixel rows. */
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.width = 640, .height = 600});
  CHECK(ui);
  model m = {.count = 5000, .marked = ~0u};
  settle(ui, &m);
  CHECK(mp_ui_last_error(ui) == 0);
  mp_ui_focus(ui, m.list);
  settle(ui, &m);
  CHECK(mp_ui_has_focus(ui, m.list, false));

  /* Only the rows that fit are declared, from the top. */
  unsigned fit = m.rows_declared;
  CHECK(fit >= 10 && fit <= 15);
  CHECK(m.lowest == 0 && m.highest == fit - 1);
  CHECK(declared(ui, &m, 0) && declared(ui, &m, fit - 1) && !declared(ui, &m, fit));

  /* Down to the last visible row keeps the window; one more scrolls it by one row. */
  for (unsigned i = 0; i + 1 < fit; ++i)
    press(ui, &m, MP_UI_ACT_DOWN);
  CHECK(m.focused == fit - 1 && m.lowest == 0);
  press(ui, &m, MP_UI_ACT_DOWN);
  CHECK(m.focused == fit && m.lowest == 1 && m.highest == fit);
  CHECK(declared(ui, &m, fit));
  CHECK(m.rows_declared == fit);

  /* Holding Down repeats (400 ms, then every 80 ms) and the window follows. */
  unsigned before = m.focused;
  now += 200000;
  mp_ui_input(ui, MP_UI_ACT_DOWN, true, now);
  mp_ui_step(ui, declare, &m, now);
  for (int i = 0; i < 20; ++i)
    mp_ui_step(ui, declare, &m, now += 50000); /* 1 s held */
  mp_ui_input(ui, MP_UI_ACT_DOWN, false, now);
  settle(ui, &m);
  CHECK(m.focused >= before + 6 && m.focused <= before + 10);
  CHECK(m.highest == m.focused && m.rows_declared == fit);

  /* 2.0.0-pre.14: a step moves the focus look at once, so nothing is left to animate after the press's frame. */
  now += 200000;
  mp_ui_input(ui, MP_UI_ACT_UP, true, now);
  mp_ui_input(ui, MP_UI_ACT_UP, false, now);
  CHECK(settle(ui, &m) == MP_UI_IDLE);

  /* Accept opens; X (the screen's action) marks the focused row. */
  press(ui, &m, MP_UI_ACT_ACCEPT);
  CHECK(m.opened);
  press(ui, &m, MP_UI_ACT_SECONDARY);
  CHECK(m.marks == 1 && m.marked == m.focused);

  /* Up on the first row leaves the list (focus moves to the element above). */
  m.focused = 1;
  mp_ui_invalidate(ui);
  settle(ui, &m);
  CHECK(m.lowest == 1);
  press(ui, &m, MP_UI_ACT_UP);
  CHECK(m.focused == 0 && mp_ui_has_focus(ui, m.list, false));
  press(ui, &m, MP_UI_ACT_UP);
  CHECK(m.focused == 0 && mp_ui_has_focus(ui, m.button, false));
  mp_ui_focus(ui, m.list);
  settle(ui, &m);

  /* With wrap, Up on the first row goes to the last one, and the window ends there. */
  m.wrap = true;
  mp_ui_invalidate(ui);
  settle(ui, &m);
  press(ui, &m, MP_UI_ACT_UP);
  CHECK(m.focused == m.count - 1 && m.highest == m.count - 1 && m.lowest == m.count - fit);
  press(ui, &m, MP_UI_ACT_DOWN);
  CHECK(m.focused == 0 && m.lowest == 0);
  m.wrap = false;

  /* Pages: L1/R1 move by the rows that fit. */
  m.pages = true;
  mp_ui_invalidate(ui);
  settle(ui, &m);
  press(ui, &m, MP_UI_ACT_PAGE_NEXT);
  CHECK(m.focused == fit);
  press(ui, &m, MP_UI_ACT_PAGE_NEXT);
  CHECK(m.focused == 2 * fit);
  press(ui, &m, MP_UI_ACT_PAGE_PREV);
  CHECK(m.focused == fit);
  /* With MP_UI_LIST_PAGES_TRIGGERS, L2/R2 page instead (a two-pane screen keeps L1/R1 for its panes). */
  m.pages = MP_UI_LIST_PAGES_TRIGGERS;
  mp_ui_invalidate(ui);
  settle(ui, &m);
  press(ui, &m, MP_UI_ACT_PAGE_NEXT);
  CHECK(m.focused == fit);
  press(ui, &m, MP_UI_ACT_R2);
  CHECK(m.focused == 2 * fit);
  press(ui, &m, MP_UI_ACT_L2);
  CHECK(m.focused == fit);
  m.pages = MP_UI_LIST_PAGES_NONE;

  /* scroll_titles: Right scrolls the focused long title, stops at its end, Left comes back at once, and moving to
   * another row starts over. Focus stays on the list. */
  m.focused = 0;
  m.long_title = m.scroll = true;
  mp_ui_invalidate(ui);
  uint64_t plain = frame_hash(ui, &m);
  press(ui, &m, MP_UI_ACT_RIGHT);
  uint64_t scrolled = frame_hash(ui, &m);
  CHECK(scrolled != plain && m.focused == 0 && mp_ui_has_focus(ui, m.list, false));
  for (int i = 0; i < 60; ++i)
    press(ui, &m, MP_UI_ACT_RIGHT);
  uint64_t end = frame_hash(ui, &m);
  press(ui, &m, MP_UI_ACT_RIGHT);
  CHECK(frame_hash(ui, &m) == end && end != scrolled);
  press(ui, &m, MP_UI_ACT_LEFT);
  CHECK(frame_hash(ui, &m) != end);
  press(ui, &m, MP_UI_ACT_DOWN);
  press(ui, &m, MP_UI_ACT_UP);
  CHECK(m.focused == 0 && frame_hash(ui, &m) == plain);
  press(ui, &m, MP_UI_ACT_LEFT); /* at the start: taken, nothing moves */
  CHECK(frame_hash(ui, &m) == plain && mp_ui_has_focus(ui, m.list, false));
  m.long_title = m.scroll = false;
  m.focused = fit;

  /* A shorter collection keeps *focused in range; an empty one shows the empty state and no rows. */
  m.count = 3;
  mp_ui_invalidate(ui);
  settle(ui, &m);
  CHECK(m.focused == 2 && m.rows_declared == 3);
  m.count = 0;
  mp_ui_invalidate(ui);
  settle(ui, &m);
  CHECK(m.focused == 0 && m.rows_declared == 0);
  mp_ui_rect box;
  CHECK(mp_ui_element_box(ui, mp_ui_id_child(mp_ui_id_child(m.list, "rows", 0), "empty", 0), &box) == 0);
  CHECK(mp_ui_last_error(ui) == 0);

  /* The text dialog: the keyboard over the list; B cancels and gives focus back, Start commits after validate. */
  m.count = 50;
  snprintf(m.name, sizeof(m.name), "notes.txt");
  mp_ui_invalidate(ui);
  settle(ui, &m);
  m.renaming = true;
  mp_ui_invalidate(ui);
  settle(ui, &m);
  CHECK(!mp_ui_has_focus(ui, m.list, true));
  press(ui, &m, MP_UI_ACT_BACK);
  CHECK(!m.renaming && !m.renamed && mp_ui_has_focus(ui, m.list, false));
  m.renaming = true;
  mp_ui_invalidate(ui);
  settle(ui, &m);
  press(ui, &m, MP_UI_ACT_MENU); /* refused once: stays open */
  CHECK(m.renaming && !m.renamed);
  press(ui, &m, MP_UI_ACT_MENU);
  CHECK(!m.renaming && m.renamed && !strcmp(m.name, "notes.txt") && mp_ui_has_focus(ui, m.list, false));
  CHECK(mp_ui_last_error(ui) == 0);

  /* The menu dialog reports every pick, also of the choice it opened on (the choice dialog only reports changes). */
  m.menu_value = 1;
  m.menu_open = true;
  mp_ui_invalidate(ui);
  settle(ui, &m);
  press(ui, &m, MP_UI_ACT_ACCEPT);
  CHECK(!m.menu_open && m.menu_picks == 1 && m.menu_value == 1 && mp_ui_has_focus(ui, m.list, false));
  m.menu_open = true;
  mp_ui_invalidate(ui);
  settle(ui, &m);
  press(ui, &m, MP_UI_ACT_DOWN);
  press(ui, &m, MP_UI_ACT_ACCEPT);
  CHECK(m.menu_picks == 2 && m.menu_value == 2);
  m.menu_open = true;
  mp_ui_invalidate(ui);
  settle(ui, &m);
  press(ui, &m, MP_UI_ACT_BACK);
  CHECK(!m.menu_open && m.menu_picks == 2 && m.menu_value == 2);

  /* Idle lists need no wakeups; a busy bar asks for about 30 frames a second, a spinner for ten steps. */
  m.count = 50;
  mp_ui_invalidate(ui);
  CHECK(rest(ui, &m) == MP_UI_IDLE);
  m.busy = true;
  mp_ui_invalidate(ui);
  int64_t due = settle(ui, &m);
  CHECK(due > 0 && due <= 33334);
  m.busy = false;
  m.spinner = true;
  mp_ui_invalidate(ui);
  due = settle(ui, &m);
  CHECK(due > 0 && due <= 100000);
  m.spinner = false;
  mp_ui_invalidate(ui);
  CHECK(rest(ui, &m) == MP_UI_IDLE);
  CHECK(mp_ui_last_error(ui) == 0);
  mp_ui_destroy(ui);

  /* Long-list benchmark: Down steps (declare, layout, diff) with 50 and 5,000 entries. */
  double cost[2];
  unsigned counts[2] = {50, 5000};
  for (int k = 0; k < 2; ++k) {
    mp_ui *bench = mp_ui_create(&(mp_ui_config){.width = 640, .height = 600});
    model b = {.count = counts[k], .marked = ~0u, .wrap = true};
    settle(bench, &b);
    mp_ui_focus(bench, b.list);
    settle(bench, &b);
    step_us(bench, &b, 20); /* warm up */
    cost[k] = step_us(bench, &b, 400);
    CHECK(b.rows_declared == fit);
    mp_ui_destroy(bench);
  }
  printf("list step: %.1f us with 50 entries, %.1f us with 5000 (rows declared: %u)\n", cost[0], cost[1], fit);

  /* 2.0.0-pre.14: layout keeps its cost after 4,000 different rows were shown. Each one-line title is a clip element
   * in Clay; their records were never dropped before, which made a 4,000-row walk about four times slower per step. */
  {
    mp_ui *walk = mp_ui_create(&(mp_ui_config){.width = 640, .height = 600});
    model w = {.count = 5000, .marked = ~0u};
    settle(walk, &w);
    mp_ui_focus(walk, w.list);
    settle(walk, &w);
    double fresh = layout_us(walk, &w);
    for (unsigned i = 0; i < 4000; ++i) {
      mp_ui_input(walk, MP_UI_ACT_DOWN, true, now += 100000);
      mp_ui_input(walk, MP_UI_ACT_DOWN, false, now);
      settle(walk, &w);
    }
    CHECK(w.focused == 4000);
    double walked = layout_us(walk, &w);
    printf("layout: %.1f us fresh, %.1f us after 4000 rows\n", fresh, walked);
    CHECK(walked < fresh * 2 + 20);
    mp_ui_destroy(walk);
  }
  CHECK(cost[1] < cost[0] * 3 + 50); /* virtualised: no cost per entry */
  puts("collections: virtualised list, focus, repeat, pages, wrap, actions, empty state and timers passed (with trigger pages and title scrolling).");
  return 0;
}
