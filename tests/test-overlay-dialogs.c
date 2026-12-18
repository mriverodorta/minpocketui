/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* The action dialog, the task switcher and the Backdrop through the public API: choices and the pending state,
 * focus kept from the page below, moves with wraparound, actions per task, force with SELECT held, and the
 * backdrop's blur and its release after the exit fade. */
#include <minpocket/ui/ui.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);                                         \
      return 1;                                                                                                        \
    }                                                                                                                  \
  } while (0)

enum { W = 640, H = 400 };
static uint32_t screen[W * H];
static mp_ui_image source = {.size = sizeof(mp_ui_image), .pixels = screen, .width = W, .height = H, .generation = 1};

typedef struct model {
  bool dialog, switcher, pending, select_held, with_backdrop;
  int choice, action, page_accepts;
  unsigned selected;
} model;

static const mp_ui_task tasks[] = {
    {.title = "Home"},
    {.title = "Files", .flags = MP_UI_TASK_CLOSABLE},
    {.title = "Scraper", .status = "45%", .flags = MP_UI_TASK_CLOSABLE | MP_UI_TASK_STOPPABLE | MP_UI_TASK_FORCEABLE},
    {.title = "Game", .accept = "", .flags = MP_UI_TASK_CLOSABLE},
};

static void declare(mp_ui *ui, void *user) {
  model *m = user;
  mp_ui_backdrop_props backdrop = {.size = sizeof(backdrop), .source = &source};
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM) {
    MP_UI_ROW(ui, "button", .w = MP_UI_PX(200), .h = MP_UI_PX(40), .focus = MP_UI_FOCUSABLE) {
      mp_ui_handles(ui, MP_UI_ACT_ACCEPT, "Press");
      if (mp_ui_took(ui, MP_UI_ACT_ACCEPT))
        m->page_accepts++;
      mp_ui_text(ui, "label", "Button", NULL);
    }
    int c = mp_ui_action_dialog(ui, "power", &m->dialog,
                                &(mp_ui_action_dialog_props){.title = "Power", .message = "Choose a power action.",
                                                             .accept = "Power off", .alternate = "Restart",
                                                             .back = "Cancel", .pending = m->pending,
                                                             .backdrop = m->with_backdrop ? &backdrop : NULL});
    if (c)
      m->choice = c;
    int a = mp_ui_task_switcher(ui, "switcher", &m->switcher, &m->selected, tasks, 4,
                                &(mp_ui_task_switcher_props){.accept = "Switch", .close = "Close", .stop = "Stop job",
                                                             .force = "Force close", .back = "Back",
                                                             .select_held = m->select_held});
    if (a)
      m->action = a;
  }
}

static uint64_t now = 1000000;

static int64_t step(mp_ui *ui, model *m, uint64_t advance_us) {
  now += advance_us;
  return mp_ui_step(ui, declare, m, now);
}

static void settle(mp_ui *ui, model *m) {
  for (int i = 0; i < 30; ++i)
    step(ui, m, 33333);
}

static void press(mp_ui *ui, model *m, mp_ui_action action) {
  now += 1000;
  mp_ui_input(ui, action, true, now);
  mp_ui_input(ui, action, false, now);
  mp_ui_step(ui, declare, m, now);
}

static int action_dialog(void) {
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.width = W, .height = H});
  CHECK(ui);
  model m = {0};
  settle(ui, &m);
  m.dialog = true;
  mp_ui_invalidate(ui);
  settle(ui, &m);
  /* A and X are returned and leave the dialog open; the page below never sees them. */
  press(ui, &m, MP_UI_ACT_ACCEPT);
  CHECK(m.choice == MP_UI_DIALOG_ACCEPT && m.dialog && m.page_accepts == 0);
  m.choice = 0;
  press(ui, &m, MP_UI_ACT_SECONDARY);
  CHECK(m.choice == MP_UI_DIALOG_ALTERNATE && m.dialog);
  /* Pending: every button is held and ignored. */
  m.choice = 0, m.pending = true;
  mp_ui_invalidate(ui);
  settle(ui, &m);
  press(ui, &m, MP_UI_ACT_ACCEPT);
  press(ui, &m, MP_UI_ACT_BACK);
  CHECK(m.choice == 0 && m.dialog && m.page_accepts == 0);
  /* B closes it; then the page has focus again. */
  m.pending = false;
  mp_ui_invalidate(ui);
  settle(ui, &m);
  press(ui, &m, MP_UI_ACT_BACK);
  CHECK(m.choice == MP_UI_DIALOG_BACK && !m.dialog);
  settle(ui, &m);
  press(ui, &m, MP_UI_ACT_ACCEPT);
  CHECK(m.page_accepts == 1);
  mp_ui_destroy(ui);
  return 0;
}

static int task_switcher(void) {
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.width = 960, .height = 720});
  CHECK(ui);
  model m = {.switcher = true, .selected = 9};
  settle(ui, &m);
  CHECK(m.selected == 0); /* kept in range */
  press(ui, &m, MP_UI_ACT_LEFT);
  CHECK(m.selected == 3); /* wraps */
  press(ui, &m, MP_UI_ACT_DOWN);
  CHECK(m.selected == 0);
  /* Home: A switches; X does nothing (not closable). */
  press(ui, &m, MP_UI_ACT_SECONDARY);
  CHECK(m.action == 0);
  press(ui, &m, MP_UI_ACT_ACCEPT);
  CHECK(m.action == MP_UI_TASK_SWITCH && m.switcher);
  /* Scraper: X closes, Y stops, X with SELECT held forces. */
  m.action = 0;
  press(ui, &m, MP_UI_ACT_RIGHT);
  press(ui, &m, MP_UI_ACT_RIGHT);
  CHECK(m.selected == 2);
  press(ui, &m, MP_UI_ACT_SECONDARY);
  CHECK(m.action == MP_UI_TASK_CLOSE);
  press(ui, &m, MP_UI_ACT_INFO);
  CHECK(m.action == MP_UI_TASK_STOP);
  m.select_held = true;
  press(ui, &m, MP_UI_ACT_SECONDARY);
  CHECK(m.action == MP_UI_TASK_FORCE);
  m.select_held = false;
  /* Game hides A ("" accept): A does nothing. Files cannot stop or be forced. */
  m.action = 0;
  press(ui, &m, MP_UI_ACT_RIGHT);
  press(ui, &m, MP_UI_ACT_ACCEPT);
  CHECK(m.action == 0);
  press(ui, &m, MP_UI_ACT_RIGHT);
  press(ui, &m, MP_UI_ACT_RIGHT);
  CHECK(m.selected == 1);
  m.select_held = true;
  press(ui, &m, MP_UI_ACT_SECONDARY);
  press(ui, &m, MP_UI_ACT_INFO);
  CHECK(m.action == 0);
  /* B goes back and closes. */
  press(ui, &m, MP_UI_ACT_BACK);
  CHECK(m.action == MP_UI_TASK_BACK && !m.switcher);
  CHECK(m.page_accepts == 0);
  mp_ui_destroy(ui);
  return 0;
}

/* The blurred copy differs from the source at the grid; after the dialog closes the engine wakes once more within
 * about a second to free the copies, then idles. Under ASan this also checks that the exit fade never reads freed
 * copies. */
static int backdrop(void) {
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++)
      screen[y * W + x] = x % 80 < 4 || y % 80 < 4 ? 0x969696u : 0x1e2846u;
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.width = W, .height = H});
  uint32_t *pixels = calloc((size_t)W * H, sizeof(*pixels));
  CHECK(ui && pixels);
  model m = {.with_backdrop = true};
  settle(ui, &m);
  m.dialog = true;
  mp_ui_invalidate(ui);
  settle(ui, &m);
  mp_ui_target target = {.size = sizeof(target), .pixels = pixels, .width = W, .height = H, .stride = W};
  CHECK(mp_ui_render(ui, &target, NULL, 0) >= 0);
  uint32_t edge = pixels[2 * W + 2] & 0xffffffu, cell = pixels[40 * W + 40] & 0xffffffu;
  CHECK(edge != 0x969696u && edge != 0x1e2846u); /* the grid line spread into its neighbours */
  CHECK(cell == 0x1e2846u);                      /* far from the grid nothing changes */
  press(ui, &m, MP_UI_ACT_BACK);
  CHECK(!m.dialog);
  int64_t due = 0;
  int wakes = 0;
  for (int i = 0; i < 100 && due != MP_UI_IDLE; ++i) {
    due = step(ui, &m, due > 0 && due < 2000000 ? (uint64_t)due : 33333);
    CHECK(mp_ui_render(ui, &target, NULL, 0) >= 0);
    wakes += due > 100000;
  }
  CHECK(due == MP_UI_IDLE);
  CHECK(wakes == 1); /* one long wait: the release */
  free(pixels);
  mp_ui_destroy(ui);
  return 0;
}

/* 2.15.0: Left on the first of eight tasks selects the last, and the row is a full page ending at it (it showed only
 * the last page, the last tasks alone). */
static bool switcher_open = true;
static unsigned switcher_selected;
static const mp_ui_task eight[] = {{.title = "A"}, {.title = "B"}, {.title = "C"}, {.title = "D"},
                                   {.title = "E"}, {.title = "F"}, {.title = "G"}, {.title = "H"}};
static void declare_eight(mp_ui *ui, void *user) {
  (void)user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG) {
    mp_ui_task_switcher(ui, "s", &switcher_open, &switcher_selected, eight, 8,
                        &(mp_ui_task_switcher_props){.size = sizeof(mp_ui_task_switcher_props), .accept = "Switch"});
  }
}

static int last_page_full(void) {
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 960, .height = 720});
  CHECK(ui);
  for (int i = 0; i < 5; ++i)
    mp_ui_step(ui, declare_eight, NULL, now += 33333);
  mp_ui_input(ui, MP_UI_ACT_LEFT, true, now += 1000);
  mp_ui_step(ui, declare_eight, NULL, now);
  mp_ui_input(ui, MP_UI_ACT_LEFT, false, now += 1000);
  for (int i = 0; i < 40; ++i)
    mp_ui_step(ui, declare_eight, NULL, now += 33333);
  CHECK(switcher_selected == 7);
  mp_ui_id cells = mp_ui_id_child(
      mp_ui_id_child(mp_ui_id_child(mp_ui_id_child(mp_ui_id_of(ui, "root", 0), "s", 0), "panel", 0), "row", 0),
      "cells", 0);
  mp_ui_rect last, panel;
  CHECK(mp_ui_element_box(ui, mp_ui_id_child(cells, "cell", 7), &last) == 0);
  CHECK(mp_ui_element_box(ui, mp_ui_id_child(mp_ui_id_child(mp_ui_id_of(ui, "root", 0), "s", 0), "panel", 0), &panel) == 0);
  /* the last of a full row of six sits at the panel's right; as one of the last page's two it sat in the middle */
  CHECK(last.x + last.w > panel.x + panel.w - 3 * 80 / 2);
  mp_ui_destroy(ui);
  return 0;
}

int main(void) {
  if (action_dialog() || task_switcher() || backdrop() || last_page_full())
    return 1;
  puts("overlay dialogs: choices, pending, focus, task switching, force, backdrop blur and release passed");
  return 0;
}
