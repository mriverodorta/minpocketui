/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Input, focus, routing, hold-to-repeat, modal layers, scrolling, motion and
 * icons through the public API. */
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

static uint64_t now = 1000000;

static int64_t step(mp_ui *ui, mp_ui_declare_fn fn, void *user) { return mp_ui_step(ui, fn, user, now); }

static void press(mp_ui *ui, mp_ui_action action) {
  mp_ui_input(ui, action, true, now);
  mp_ui_input(ui, action, false, now);
}

/* ---- Focus and routing ---- */

typedef struct list_model {
  mp_ui_id rows[3], open_id, layer_items[2];
  int right, accept_root, info_root;
  bool layer;
} list_model;

#define ROW_STYLE                                                                                                      \
  (&(mp_ui_style){.dir = MP_UI_DIR_ROW, .w = MP_UI_GROW(1), .h = MP_UI_PX(40), .focus = MP_UI_FOCUSABLE})

static void declare_list(mp_ui *ui, void *user) {
  list_model *m = user;
  MP_UI_COL(ui, "root", .gap = MP_UI_SP_1) {
    mp_ui_handles(ui, MP_UI_ACT_ACCEPT, "Select");
    mp_ui_handles(ui, MP_UI_ACT_INFO, NULL);
    if (mp_ui_took(ui, MP_UI_ACT_ACCEPT))
      m->accept_root++;
    if (mp_ui_took(ui, MP_UI_ACT_INFO))
      m->info_root++;
    for (unsigned i = 0; i < 3; ++i) {
      mp_ui_open(ui, "row", i, ROW_STYLE);
      m->rows[i] = mp_ui_last_id(ui);
      if (i == 1) {
        mp_ui_handles(ui, MP_UI_ACT_RIGHT, NULL);
        if (mp_ui_took(ui, MP_UI_ACT_RIGHT))
          m->right++;
      }
      mp_ui_close(ui);
    }
    mp_ui_open(ui, "opener", 0, ROW_STYLE);
    m->open_id = mp_ui_last_id(ui);
    mp_ui_handles(ui, MP_UI_ACT_SECONDARY, NULL);
    if (mp_ui_took(ui, MP_UI_ACT_SECONDARY))
      m->layer = true;
    mp_ui_close(ui);
    if (m->layer) {
      MP_UI_COL(ui, "layer", .layer = MP_UI_LAYER_MODAL, .bg = MP_UI_C_SCRIM) {
        mp_ui_handles(ui, MP_UI_ACT_BACK, NULL);
        if (mp_ui_took(ui, MP_UI_ACT_BACK))
          m->layer = false;
        for (unsigned i = 0; i < 2; ++i) {
          mp_ui_open(ui, "item", i, ROW_STYLE);
          m->layer_items[i] = mp_ui_last_id(ui);
          mp_ui_close(ui);
        }
      }
    }
  }
}

static int test_focus(void) {
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.width = 200, .height = 240});
  CHECK(ui);
  list_model m = {0};
  step(ui, declare_list, &m);
  CHECK(mp_ui_focused(ui) == m.rows[0]); /* the first focusable element */
  now += 1000;
  press(ui, MP_UI_ACT_DOWN);
  step(ui, declare_list, &m);
  CHECK(mp_ui_focused(ui) == m.rows[1]);
  press(ui, MP_UI_ACT_RIGHT); /* handled by the focused row */
  step(ui, declare_list, &m);
  CHECK(m.right == 1 && mp_ui_focused(ui) == m.rows[1]);
  press(ui, MP_UI_ACT_ACCEPT); /* bubbles to the root */
  step(ui, declare_list, &m);
  CHECK(m.accept_root == 1);
  press(ui, MP_UI_ACT_UP);
  press(ui, MP_UI_ACT_UP); /* stays at the top */
  step(ui, declare_list, &m);
  CHECK(mp_ui_focused(ui) == m.rows[0]);
  CHECK(mp_ui_input(ui, MP_UI_ACT_COUNT_, true, now) == -1);

  /* Hold-to-repeat: one move at the press, then every interval after the delay. */
  now += 1000000;
  mp_ui_input(ui, MP_UI_ACT_DOWN, true, now);
  int64_t wait = step(ui, declare_list, &m);
  CHECK(mp_ui_focused(ui) == m.rows[1]);
  CHECK(wait > 0 && wait <= 400000);
  now += 400000;
  wait = step(ui, declare_list, &m);
  CHECK(mp_ui_focused(ui) == m.rows[2]);
  CHECK(wait > 0 && wait <= 80000);
  mp_ui_input(ui, MP_UI_ACT_DOWN, false, now);
  now += 80000;
  step(ui, declare_list, &m);
  CHECK(mp_ui_focused(ui) == m.rows[2]); /* released: no more repeats */

  /* A modal layer takes focus, traps it and gives it back to its opener. */
  press(ui, MP_UI_ACT_DOWN);
  step(ui, declare_list, &m);
  CHECK(mp_ui_focused(ui) == m.open_id);
  press(ui, MP_UI_ACT_SECONDARY);
  step(ui, declare_list, &m);
  CHECK(m.layer && mp_ui_focused(ui) == m.layer_items[0]);
  press(ui, MP_UI_ACT_DOWN);
  press(ui, MP_UI_ACT_DOWN);
  step(ui, declare_list, &m);
  CHECK(mp_ui_focused(ui) == m.layer_items[1]);
  press(ui, MP_UI_ACT_UP);
  press(ui, MP_UI_ACT_UP);
  press(ui, MP_UI_ACT_UP);
  step(ui, declare_list, &m);
  CHECK(mp_ui_focused(ui) == m.layer_items[0]);
  press(ui, MP_UI_ACT_INFO); /* does not leave the layer */
  step(ui, declare_list, &m);
  CHECK(m.info_root == 0);
  press(ui, MP_UI_ACT_BACK);
  step(ui, declare_list, &m);
  CHECK(!m.layer && mp_ui_focused(ui) == m.open_id);
  press(ui, MP_UI_ACT_INFO);
  step(ui, declare_list, &m);
  CHECK(m.info_root == 1);
  mp_ui_destroy(ui);
  return 0;
}

/* ---- A group remembers its element however long focus is away ---- */

typedef struct group_model {
  mp_ui_id group, second, outside;
} group_model;

static void declare_group(mp_ui *ui, void *user) {
  group_model *m = user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
    MP_UI_COL(ui, "group", .focus = MP_UI_FOCUS_GROUP) {
      m->group = mp_ui_last_id(ui);
      for (unsigned i = 0; i < 2; ++i) {
        mp_ui_open(ui, "row", i, ROW_STYLE);
        if (i == 1)
          m->second = mp_ui_last_id(ui);
        mp_ui_close(ui);
      }
    }
    mp_ui_open(ui, "outside", 0, ROW_STYLE);
    m->outside = mp_ui_last_id(ui);
    mp_ui_close(ui);
  }
}

static int test_group_memory(void) {
  static uint32_t pixels[200 * 240];
  mp_ui_target target = {.size = sizeof target, .pixels = pixels, .width = 200, .height = 240};
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.width = 200, .height = 240});
  CHECK(ui);
  group_model m = {0};
  step(ui, declare_group, &m);
  press(ui, MP_UI_ACT_DOWN);
  step(ui, declare_group, &m);
  CHECK(mp_ui_focused(ui) == m.second);
  mp_ui_focus(ui, m.outside);
  for (int frame = 0; frame < 8; ++frame) { /* state not touched is swept at render */
    now += 100000;
    mp_ui_invalidate(ui);
    step(ui, declare_group, &m);
    mp_ui_render(ui, &target, NULL, 0);
  }
  CHECK(mp_ui_focused(ui) == m.outside);
  mp_ui_focus(ui, m.group);
  step(ui, declare_group, &m);
  CHECK(mp_ui_focused(ui) == m.second);
  mp_ui_destroy(ui);
  return 0;
}

/* ---- Controls policy ---- */

static int test_controls(void) {
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.width = 10, .height = 10});
  CHECK(ui);
  enum { BTN_SOUTH = 0x130, BTN_EAST = 0x131, BTN_START = 0x13b, KEY_UP = 103 };
  CHECK(mp_ui_action_from_evdev(ui, BTN_EAST) == MP_UI_ACT_ACCEPT);
  CHECK(mp_ui_action_from_evdev(ui, BTN_SOUTH) == MP_UI_ACT_BACK);
  CHECK(mp_ui_action_from_evdev(ui, BTN_START) == MP_UI_ACT_MENU);
  CHECK(mp_ui_action_from_evdev(ui, KEY_UP) == MP_UI_ACT_UP);
  CHECK(mp_ui_action_from_evdev(ui, 30 /* KEY_A */) == MP_UI_ACT_NONE);
  CHECK(mp_ui_action_glyph(ui, MP_UI_ACT_ACCEPT) == MP_UI_GLYPH_A);
  mp_ui_set_controls(ui, &(mp_ui_controls){.size = sizeof(mp_ui_controls), .confirm_b = true});
  CHECK(mp_ui_action_from_evdev(ui, BTN_SOUTH) == MP_UI_ACT_ACCEPT);
  CHECK(mp_ui_action_glyph(ui, MP_UI_ACT_ACCEPT) == MP_UI_GLYPH_B);
  CHECK(mp_ui_action_glyph(ui, MP_UI_ACT_BACK) == MP_UI_GLYPH_A);
  mp_ui_destroy(ui);
  return 0;
}

/* ---- Scrolling keeps the focused row visible ---- */

typedef struct scroll_model {
  mp_ui_id view, rows[10];
} scroll_model;

static void declare_scroll(mp_ui *ui, void *user) {
  scroll_model *m = user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1)) {
    MP_UI_COL(ui, "view", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .gap = MP_UI_SP_1, .scroll = MP_UI_SCROLL_Y) {
      m->view = mp_ui_last_id(ui);
      for (unsigned i = 0; i < 10; ++i) {
        mp_ui_open(ui, "row", i, ROW_STYLE);
        m->rows[i] = mp_ui_last_id(ui);
        mp_ui_close(ui);
      }
    }
  }
}

static int test_scroll(void) {
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.width = 100, .height = 100});
  CHECK(ui);
  scroll_model m = {0};
  step(ui, declare_scroll, &m);
  mp_ui_rect view, box;
  CHECK(mp_ui_element_box(ui, m.view, &view) == 0);
  for (unsigned i = 1; i < 10; ++i) {
    now += 200000;
    press(ui, MP_UI_ACT_DOWN);
    step(ui, declare_scroll, &m);
    CHECK(mp_ui_focused(ui) == m.rows[i]);
    CHECK(mp_ui_element_box(ui, m.rows[i], &box) == 0);
    CHECK(box.y >= view.y && box.y + box.h <= view.y + view.h);
  }
  CHECK(mp_ui_element_box(ui, m.rows[0], &box) == 0 && box.y < view.y); /* scrolled out */
  mp_ui_destroy(ui);
  return 0;
}

/* ---- Motion ---- */

typedef struct motion_model {
  float target, value;
} motion_model;

static void declare_motion(mp_ui *ui, void *user) {
  motion_model *m = user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1)) { m->value = mp_ui_animate(ui, "x", 0, m->target, MP_UI_SPRING_SMOOTH); }
}

static int test_motion(void) {
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.width = 10, .height = 10});
  CHECK(ui);
  motion_model m = {0};
  CHECK(step(ui, declare_motion, &m) == MP_UI_IDLE && m.value == 0);
  m.target = 100;
  mp_ui_invalidate(ui);
  now += 1000;
  int64_t wait = step(ui, declare_motion, &m);
  CHECK(wait > 0 && wait <= 33333);
  now += 100000;
  step(ui, declare_motion, &m);
  CHECK(m.value > 0 && m.value < 100);
  now += 1000000;
  step(ui, declare_motion, &m);
  CHECK(m.value == 100);
  CHECK(step(ui, declare_motion, &m) == MP_UI_IDLE);
  mp_ui_set_reduced_motion(ui, true);
  m.target = 0;
  CHECK(step(ui, declare_motion, &m) == MP_UI_IDLE && m.value == 0);
  mp_ui_destroy(ui);
  return 0;
}

/* ---- Icons ---- */

static void declare_icon(mp_ui *ui, void *user) {
  (void)user;
  MP_UI_COL(ui, "root", .bg = MP_UI_C_BG, .fg = MP_UI_C_ACCENT) { mp_ui_icon(ui, "i", MP_UI_ICON_CHECK, NULL); }
}

static void declare_icon_fit(mp_ui *ui, void *user) {
  int fit = *(const int *)user;
  MP_UI_COL(ui, "root", .bg = MP_UI_C_BG, .fg = MP_UI_C_ACCENT) {
    mp_ui_icon(ui, "i", MP_UI_ICON_SEARCH,
               &(mp_ui_style){.size = sizeof(mp_ui_style), .w = MP_UI_PX(32), .h = MP_UI_PX(32), .icon_fit = (uint8_t)fit});
  }
}

/* 2.0.0-pre.20: style.icon_fit scales a 24-pixel icon to its 32-pixel box, with coverage alpha at the edges. */
static int test_icon_fit(void) {
  int extent[2], partial[2];
  for (int fit = 0; fit < 2; ++fit) {
    mp_ui *ui = mp_ui_create(&(mp_ui_config){.width = 40, .height = 40});
    CHECK(ui);
    step(ui, declare_icon_fit, &fit);
    uint32_t pixels[40 * 40];
    CHECK(mp_ui_render(ui, &(mp_ui_target){.pixels = pixels, .width = 40, .height = 40}, NULL, 0) == 1);
    uint32_t bg = mp_ui_theme_color(mp_ui_theme_default(), MP_UI_C_BG);
    uint32_t accent = mp_ui_theme_color(mp_ui_theme_default(), MP_UI_C_ACCENT);
    int x0 = 40, x1 = -1;
    partial[fit] = 0;
    for (int i = 0; i < 40 * 40; ++i) {
      if ((pixels[i] | 0xff000000u) == (bg | 0xff000000u))
        continue;
      x0 = i % 40 < x0 ? i % 40 : x0;
      x1 = i % 40 > x1 ? i % 40 : x1;
      partial[fit] += (pixels[i] | 0xff000000u) != (accent | 0xff000000u);
    }
    extent[fit] = x1 - x0 + 1;
    mp_ui_destroy(ui);
  }
  /* search's ink spans 20 of its 24 columns: 20 at its own size, about 27 filling 32 */
  CHECK(extent[0] <= 24 && extent[1] >= 26 && extent[1] <= 32);
  CHECK(partial[0] == 0 && partial[1] > 0);
  return 0;
}

static void declare_empty_picture(mp_ui *ui, void *user) {
  (void)user;
  MP_UI_STACK(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_ACCENT) {
    mp_ui_picture(ui, "none", &(mp_ui_picture_props){.size = sizeof(mp_ui_picture_props)},
                  &(mp_ui_style){.size = sizeof(mp_ui_style), .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)});
  }
}

/* 2.0.0-pre.20: with external pictures, a picture with no handle and no image leaves what is under it. */
static int test_empty_picture(void) {
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.width = 16, .height = 16});
  CHECK(ui);
  mp_ui_set_external_pictures(ui, true);
  step(ui, declare_empty_picture, NULL);
  uint32_t pixels[16 * 16];
  CHECK(mp_ui_render(ui, &(mp_ui_target){.pixels = pixels, .width = 16, .height = 16}, NULL, 0) == 1);
  uint32_t accent = mp_ui_theme_color(mp_ui_theme_default(), MP_UI_C_ACCENT);
  CHECK((pixels[8 * 16 + 8] | 0xff000000u) == (accent | 0xff000000u));
  mp_ui_destroy(ui);
  return 0;
}

static int test_icons(void) {
  int w = 0, h = 0;
  CHECK(mp_ui_icon_size(MP_UI_ICON_CHECK, &w, &h) == 0 && w == 24 && h == 24);
  CHECK(mp_ui_icon_size(MP_UI_GLYPH_A, &w, &h) == 0 && w == 28 && h == 28);
  for (uint16_t id = MP_UI_ICON_SEARCH; id <= MP_UI_ICON_STOP; ++id) /* 2.0.0-pre.19 Home icons */
    CHECK(mp_ui_icon_size(id, &w, &h) == 0 && w == 24 && h == 24);
  for (uint16_t id = MP_UI_ICON_HEADPHONE; id <= MP_UI_ICON_WARNING; ++id) /* 2.0.0-pre.27 tray icons */
    CHECK(mp_ui_icon_size(id, &w, &h) == 0 && w == 24 && h == 24);
  for (uint16_t id = MP_UI_ICON_CARTRIDGE; id <= MP_UI_ICON_HANDHELD; ++id) /* 2.7.0 search icons */
    CHECK(mp_ui_icon_size(id, &w, &h) == 0 && w == 24 && h == 24);
  CHECK(mp_ui_icon_size(MP_UI_ICON_HANDHELD + 1, &w, &h) == -1);
  CHECK(mp_ui_icon_size(9999, &w, &h) == -1);
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.width = 32, .height = 32});
  CHECK(ui);
  step(ui, declare_icon, NULL);
  uint32_t pixels[32 * 32];
  CHECK(mp_ui_render(ui, &(mp_ui_target){.pixels = pixels, .width = 32, .height = 32}, NULL, 0) == 1);
  uint32_t accent = mp_ui_theme_color(mp_ui_theme_default(), MP_UI_C_ACCENT);
  int inked = 0;
  for (int i = 0; i < 32 * 32; ++i)
    inked += pixels[i] == accent;
  CHECK(inked > 20 && inked < 24 * 24);
  mp_ui_destroy(ui);
  return 0;
}

int main(void) {
  if (test_focus() || test_controls() || test_scroll() || test_motion() || test_icons() || test_icon_fit() || test_empty_picture() || test_group_memory())
    return 1;
  puts("input ok");
  return 0;
}
