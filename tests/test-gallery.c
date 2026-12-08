/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Grid and ImageViewer through the public API: the grid declares only the page's tiles, moves through the order and by
 * rows (Down into a short last row), stops at its ends, pages by whole rows and reports the page and the picture size;
 * Accept opens the viewer, which steps with Left/Right, hides its strips with Info, takes the screen's own actions,
 * closes with Back and gives focus back to the grid; opaque (XRGB) pictures are drawn opaque. Ends with the
 * 1,000-tile benchmark: a step costs the same with 40 tiles and with 1,000. */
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

enum { W = 960, H = 720 };

static uint32_t red[8 * 6];
static const mp_ui_image picture = {sizeof(mp_ui_image), red, 8, 6, 8, 1, 1};

typedef struct model {
  unsigned count, focused, index, tiles, lowest, highest, deletes, opens, infos, plays;
  bool viewing, hidden, flow, info_open;
  mp_ui_grid_view view;
  mp_ui_id grid, field;
} model;

static void cell(mp_ui *ui, unsigned index, void *user) {
  model *m = user;
  m->tiles++;
  if (index < m->lowest)
    m->lowest = index;
  if (index > m->highest)
    m->highest = index;
  char caption[32];
  snprintf(caption, sizeof caption, "6 Dec 18:%02u", index % 60);
  mp_ui_grid_tile(ui, &(mp_ui_grid_tile_props){.size = sizeof(mp_ui_grid_tile_props),
                                                .image = index % 3 ? &picture : NULL, .caption = caption,
                                                .failed = index == 2});
}

static void remove_action(mp_ui *ui, unsigned focused, void *user) {
  model *m = user;
  (void)focused;
  mp_ui_handles(ui, MP_UI_ACT_SECONDARY, "Delete");
  if (mp_ui_took(ui, MP_UI_ACT_SECONDARY))
    m->deletes++;
}

static void shown(mp_ui *ui, unsigned index, mp_ui_viewer_image *out, void *user) {
  (void)ui;
  (void)user;
  out->image = index % 2 ? NULL : &picture;
  out->preview = &picture;
  out->caption = "Metroid Fusion";
  out->detail = "6 Dec 2026 18:57";
}

/* 2.0.0-pre.8: the drawer's own action comes first, then its rows. */
static void info(mp_ui *ui, unsigned index, void *user) {
  model *m = user;
  m->infos++;
  mp_ui_handles(ui, MP_UI_ACT_ACCEPT, "Play");
  if (mp_ui_took(ui, MP_UI_ACT_ACCEPT))
    m->plays++;
  char taken[32];
  snprintf(taken, sizeof taken, "6 Dec 2026, 18:%02u", index % 60);
  mp_ui_info_section(ui, "section", 0, "GAME");
  mp_ui_info_field(ui, "field", 0, "Title", "Metroid Fusion");
  m->field = mp_ui_last_id(ui);
  mp_ui_info_section(ui, "section", 1, "PICTURE");
  mp_ui_info_field(ui, "field", 1, "Taken", taken);
}

static void flow_declare(mp_ui *ui, model *m) {
  mp_ui_screen_begin(ui, "screen", &(mp_ui_screen_props){.size = sizeof(mp_ui_screen_props), .title = "Gallery",
                                                          .compact = true});
  m->grid = mp_ui_id_of(ui, "grid", 0);
  if (mp_ui_grid(ui, "grid", m->count, &m->focused, cell, m,
                 &(mp_ui_grid_props){.size = sizeof(mp_ui_grid_props), .columns = 3, .layout = MP_UI_GRID_FLOW,
                                     .accept = "View", .actions = remove_action, .actions_user = m,
                                     .view = &m->view})) {
    m->viewing = true;
    m->hidden = true; /* the picture alone first */
    m->index = m->focused;
    m->opens++;
  }
  if (m->viewing) {
    mp_ui_image_viewer(ui, "viewer", &m->viewing, m->count, &m->index, shown, m,
                       &(mp_ui_image_viewer_props){.size = sizeof(mp_ui_image_viewer_props), .hidden = &m->hidden,
                                                   .actions = remove_action, .actions_user = m, .info = info,
                                                   .info_user = m, .info_open = &m->info_open});
    if (!m->viewing)
      m->focused = m->index;
  }
  mp_ui_screen_end(ui, "ignored");
}

static void declare(mp_ui *ui, void *user) {
  model *m = user;
  if (m->flow) {
    m->tiles = 0;
    m->lowest = ~0u;
    m->highest = 0;
    flow_declare(ui, m);
    return;
  }
  m->tiles = 0;
  m->lowest = ~0u;
  m->highest = 0;
  char detail[32];
  snprintf(detail, sizeof detail, "%u of %u", m->focused + 1, m->count);
  mp_ui_screen_begin(ui, "screen", &(mp_ui_screen_props){.size = sizeof(mp_ui_screen_props), .title = "Home",
                                                          .detail = detail});
  m->grid = mp_ui_id_of(ui, "grid", 0);
  if (mp_ui_grid(ui, "grid", m->count, &m->focused, cell, m,
                 &(mp_ui_grid_props){.size = sizeof(mp_ui_grid_props), .accept = "View", .actions = remove_action,
                                     .actions_user = m, .view = &m->view,
                                     .empty = &(mp_ui_empty_state_props){.title = "No screenshots yet"}})) {
    m->viewing = true;
    m->index = m->focused;
    m->opens++;
  }
  if (m->viewing) {
    mp_ui_image_viewer(ui, "viewer", &m->viewing, m->count, &m->index, shown, m,
                       &(mp_ui_image_viewer_props){.size = sizeof(mp_ui_image_viewer_props), .hidden = &m->hidden,
                                                   .actions = remove_action, .actions_user = m});
    if (!m->viewing)
      m->focused = m->index; /* the grid follows what was viewed */
  }
  mp_ui_screen_end(ui, "");
}

static uint64_t now = 1000000;

static int64_t settle(mp_ui *ui, model *m) {
  int64_t due = mp_ui_step(ui, declare, m, now);
  for (int i = 0; i < 40 && due != MP_UI_IDLE; ++i)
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

static uint32_t px[W * H];

static void render(mp_ui *ui) {
  mp_ui_target target = {.size = sizeof(mp_ui_target), .pixels = px, .width = W, .height = H, .age = 0};
  mp_ui_render(ui, &target, NULL, 0);
}

static double step_us(mp_ui *ui, model *m, int presses) {
  struct timespec a, b;
  clock_gettime(CLOCK_MONOTONIC, &a);
  for (int i = 0; i < presses; ++i) {
    now += 200000;
    mp_ui_action action = (i / 40) % 2 ? MP_UI_ACT_UP : MP_UI_ACT_DOWN;
    mp_ui_input(ui, action, true, now);
    mp_ui_input(ui, action, false, now);
    mp_ui_step(ui, declare, m, now);
  }
  clock_gettime(CLOCK_MONOTONIC, &b);
  return ((b.tv_sec - a.tv_sec) * 1e9 + (b.tv_nsec - a.tv_nsec)) / 1e3 / presses;
}

int main(void) {
  for (unsigned i = 0; i < 8 * 6; ++i)
    red[i] = 0x00ff0000u; /* XRGB: alpha 0 */
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = W, .height = H});
  CHECK(ui);
  model m = {.count = 14};
  settle(ui, &m);
  CHECK(mp_ui_focused(ui) == m.grid);
  /* A page of 4 x 3: only those tiles are declared, and the picture size is known. */
  CHECK(m.tiles == 12 && m.lowest == 0 && m.highest == 11);
  CHECK(m.view.first == 0 && m.view.shown == 12 && m.view.columns == 4);
  CHECK(m.view.image_width > 100 && m.view.image_height * 4 - m.view.image_width * 3 <= 4 &&
        m.view.image_width * 3 - m.view.image_height * 4 <= 4);

  /* Right through the order and across a row; Up/Down by rows; Left stops at the start. */
  press(ui, &m, MP_UI_ACT_LEFT);
  CHECK(m.focused == 0 && mp_ui_focused(ui) == m.grid);
  press(ui, &m, MP_UI_ACT_RIGHT);
  press(ui, &m, MP_UI_ACT_RIGHT);
  press(ui, &m, MP_UI_ACT_RIGHT);
  press(ui, &m, MP_UI_ACT_RIGHT);
  CHECK(m.focused == 4);
  press(ui, &m, MP_UI_ACT_UP);
  CHECK(m.focused == 0);
  press(ui, &m, MP_UI_ACT_DOWN);
  press(ui, &m, MP_UI_ACT_DOWN);
  CHECK(m.focused == 8 && m.view.first == 0);
  /* Down onto the fourth row scrolls one row; the short last row (12, 13) takes Down from 11 to 13. */
  press(ui, &m, MP_UI_ACT_DOWN);
  CHECK(m.focused == 12 && m.view.first == 4 && m.view.shown == 10 && m.lowest == 4 && m.highest == 13);
  press(ui, &m, MP_UI_ACT_UP);
  press(ui, &m, MP_UI_ACT_RIGHT);
  press(ui, &m, MP_UI_ACT_RIGHT);
  press(ui, &m, MP_UI_ACT_RIGHT);
  CHECK(m.focused == 11);
  press(ui, &m, MP_UI_ACT_DOWN);
  CHECK(m.focused == 13);
  /* 2.0.0-pre.21: Down on the last row wraps to the top of the column, Up on the first row to its bottom. */
  press(ui, &m, MP_UI_ACT_DOWN);
  CHECK(m.focused == 1);
  press(ui, &m, MP_UI_ACT_UP);
  CHECK(m.focused == 13);
  press(ui, &m, MP_UI_ACT_RIGHT);
  CHECK(m.focused == 13);

  /* The screen's own action on the focused tile. */
  press(ui, &m, MP_UI_ACT_SECONDARY);
  CHECK(m.deletes == 1);

  /* Accept opens the viewer on the focused tile; Left/Right step and stop at the ends. */
  press(ui, &m, MP_UI_ACT_ACCEPT);
  CHECK(m.viewing && m.opens == 1 && m.index == 13);
  CHECK(mp_ui_focused(ui) != m.grid);
  press(ui, &m, MP_UI_ACT_RIGHT);
  CHECK(m.index == 13);
  press(ui, &m, MP_UI_ACT_LEFT);
  press(ui, &m, MP_UI_ACT_LEFT);
  CHECK(m.index == 11);
  /* XRGB pictures are drawn opaque: the centre of the screen is red, not the background. */
  press(ui, &m, MP_UI_ACT_LEFT);
  CHECK(m.index == 10);
  render(ui);
  CHECK((px[(H / 2) * W + W / 2] & 0xffffff) == 0xff0000);
  /* Info hides the strips (the top-left corner shows the picture), and shows them again. */
  uint32_t corner = px[8 * W + 8];
  press(ui, &m, MP_UI_ACT_INFO);
  CHECK(m.hidden);
  render(ui);
  CHECK(px[8 * W + 8] != corner);
  press(ui, &m, MP_UI_ACT_INFO);
  CHECK(!m.hidden);
  /* The screen's actions reach the viewer, and the grid's do not. */
  press(ui, &m, MP_UI_ACT_SECONDARY);
  CHECK(m.deletes == 2);
  /* Back closes it; focus is back on the grid, on what was viewed. */
  press(ui, &m, MP_UI_ACT_BACK);
  CHECK(!m.viewing && m.focused == 10 && mp_ui_focused(ui) == m.grid);
  /* Removing tiles keeps focus in range; with none the empty state shows. */
  m.count = 3;
  mp_ui_invalidate(ui);
  settle(ui, &m);
  CHECK(m.focused == 2 && m.tiles == 3 && m.view.first == 0);
  m.count = 0;
  mp_ui_invalidate(ui);
  settle(ui, &m);
  CHECK(m.focused == 0 && m.tiles == 0);
  CHECK(mp_ui_last_error(ui) == 0);
  mp_ui_destroy(ui);

  /* 2.0.0-pre.8 flow grid: three columns of 4:3 pictures filling the width (10 px gaps), the third row in part. */
  ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = W, .height = H});
  CHECK(ui);
  model f = {.count = 14, .flow = true};
  settle(ui, &f);
  CHECK(mp_ui_focused(ui) == f.grid);
  CHECK(f.view.columns == 3 && f.view.image_width == (W - 20 - 20) / 3 &&
        f.view.image_height == f.view.image_width * 3 / 4);
  CHECK(f.view.first == 0 && f.view.shown == 9 && f.tiles == 9 && f.highest == 8);
  /* Down to the third row scrolls it whole into view, the first row stays in part. */
  press(ui, &f, MP_UI_ACT_DOWN);
  press(ui, &f, MP_UI_ACT_DOWN);
  CHECK(f.focused == 6 && f.view.first == 0 && f.view.shown == 9);
  /* The fourth row: the first row has left, the second is cut at the top. */
  press(ui, &f, MP_UI_ACT_DOWN);
  CHECK(f.focused == 9 && f.view.first == 3 && f.lowest == 3 && f.highest == 11);
  press(ui, &f, MP_UI_ACT_DOWN);
  CHECK(f.focused == 12 && f.view.first + f.view.shown == 14 && f.highest == 13);
  press(ui, &f, MP_UI_ACT_UP);
  press(ui, &f, MP_UI_ACT_UP);
  press(ui, &f, MP_UI_ACT_UP);
  press(ui, &f, MP_UI_ACT_UP);
  CHECK(f.focused == 0 && f.view.first == 0);
  /* 2.0.0-pre.12: the flow grid eases its scroll with the snappy spring (200 ms) instead of jumping a row: the press's
   * first frame still shows the old rows, the new row arrives within 300 ms, frames are due at once meanwhile; with
   * reduced motion it jumps as before. */
  for (int reduced = 0; reduced < 2; ++reduced) {
    mp_ui_set_reduced_motion(ui, reduced);
    press(ui, &f, MP_UI_ACT_DOWN);
    press(ui, &f, MP_UI_ACT_DOWN);
    CHECK(f.focused == 6 && f.view.first == 0);
    now += 200000;
    mp_ui_input(ui, MP_UI_ACT_DOWN, true, now);
    mp_ui_input(ui, MP_UI_ACT_DOWN, false, now);
    int64_t due = mp_ui_step(ui, declare, &f, now);
    CHECK(f.focused == 9 && f.view.first == (reduced ? 3u : 0u));
    int arrived = reduced ? 0 : -1;
    for (int frame = 1; frame <= 30 && arrived < 0; ++frame) {
      CHECK(due != MP_UI_IDLE && due <= 34000);
      due = mp_ui_step(ui, declare, &f, now += 16000);
      if (f.view.first == 3)
        arrived = frame;
    }
    CHECK(arrived >= 0 && arrived <= 19);
    settle(ui, &f);
    CHECK(f.view.first == 3 && f.lowest == 3);
    press(ui, &f, MP_UI_ACT_UP);
    press(ui, &f, MP_UI_ACT_UP);
    press(ui, &f, MP_UI_ACT_UP);
    CHECK(f.focused == 0 && f.view.first == 0);
  }
  mp_ui_set_reduced_motion(ui, false);
  /* Accept opens the picture alone; A shows the strips; Y opens the drawer, where A is the drawer's. */
  press(ui, &f, MP_UI_ACT_ACCEPT);
  CHECK(f.viewing && f.hidden && f.index == 0);
  render(ui);
  CHECK((px[8 * W + 8] & 0xffffff) == 0xff0000);
  press(ui, &f, MP_UI_ACT_ACCEPT);
  CHECK(!f.hidden);
  render(ui);
  CHECK((px[8 * W + 8] & 0xffffff) != 0xff0000);
  press(ui, &f, MP_UI_ACT_INFO);
  CHECK(f.info_open && f.infos > 0 && !f.hidden);
  render(ui);
  uint32_t glass = px[(H / 2) * W + W - 20] & 0xffffff; /* the picture shows through the drawer */
  CHECK(glass != 0xff0000 && (glass >> 16) > 0x40);
  press(ui, &f, MP_UI_ACT_ACCEPT);
  CHECK(f.plays == 1 && !f.hidden);
  press(ui, &f, MP_UI_ACT_SECONDARY); /* the viewer's actions wait behind the drawer */
  CHECK(f.deletes == 0);
  press(ui, &f, MP_UI_ACT_RIGHT);
  CHECK(f.index == 0);
  /* Back closes the drawer, not the viewer; Y opens and closes it; then Right browses again. */
  press(ui, &f, MP_UI_ACT_BACK);
  CHECK(!f.info_open && f.viewing);
  press(ui, &f, MP_UI_ACT_INFO);
  CHECK(f.info_open);
  press(ui, &f, MP_UI_ACT_INFO);
  CHECK(!f.info_open && f.viewing);
  /* 2.0.0-pre.9: the drawer slides in from the right over 500 ms: its first frame shows only an edge (it showed the
   * whole drawer, then slid), its left edge only moves left, it is still moving at 250 ms and done by 500 ms. */
  {
    now += 200000;
    mp_ui_input(ui, MP_UI_ACT_INFO, true, now);
    mp_ui_input(ui, MP_UI_ACT_INFO, false, now);
    int last = W, full = -1, half = -1;
    for (int frame = 0; frame <= 40; ++frame) {
      mp_ui_step(ui, declare, &f, now);
      render(ui);
      int left = W;
      for (int x = 0; x < W; ++x)
        if ((px[(H / 2) * W + x] & 0xffffff) != (px[(H / 2) * W] & 0xffffff)) {
          left = x;
          break;
        }
      if (frame == 0)
        CHECK(left > W - 40);
      CHECK(left <= last);
      if (frame == 16)
        half = left; /* 256 ms */
      last = left;
      now += 16000;
    }
    full = last;
    CHECK(f.info_open && half > full && full < W - 100);
    /* 2.0.0-pre.9: sliding out, its rows keep their width (the screen's legends stretched it, rewrapping the text). */
    mp_ui_rect open_box = {0}, box = {0};
    CHECK(mp_ui_element_box(ui, f.field, &open_box) == 0 && open_box.w > 0);
    now += 200000;
    mp_ui_input(ui, MP_UI_ACT_BACK, true, now);
    mp_ui_input(ui, MP_UI_ACT_BACK, false, now);
    for (int frame = 0; frame < 20; ++frame) {
      mp_ui_step(ui, declare, &f, now);
      CHECK(mp_ui_element_box(ui, f.field, &box) == 0 && box.w == open_box.w);
      now += 16000;
    }
    settle(ui, &f);
    CHECK(!f.info_open);
  }
  press(ui, &f, MP_UI_ACT_RIGHT);
  CHECK(f.index == 1);
  render(ui);
  CHECK((px[(H / 2) * W + W - 20] & 0xffffff) != glass); /* the drawer has slid out */
  press(ui, &f, MP_UI_ACT_BACK);
  CHECK(!f.viewing && f.focused == 1 && mp_ui_focused(ui) == f.grid);
  CHECK(mp_ui_last_error(ui) == 0);
  mp_ui_destroy(ui);

  /* Benchmark: Down/Up steps (declare, layout, diff) with 40 and 1,000 tiles. */
  double cost[2];
  unsigned counts[2] = {40, 1000};
  for (int k = 0; k < 2; ++k) {
    mp_ui *bench = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = W, .height = H});
    model b = {.count = counts[k]};
    settle(bench, &b);
    step_us(bench, &b, 40);
    cost[k] = step_us(bench, &b, 400);
    CHECK(b.tiles <= 12);
    mp_ui_destroy(bench);
  }
  printf("grid step: %.1f us with 40 tiles, %.1f us with 1000\n", cost[0], cost[1]);
  CHECK(cost[1] < cost[0] * 3 + 50);
  puts("gallery: grid paging, movement, view, viewer browse/hide/actions/back, opaque pictures, flow grid and its eased scroll, compact "
       "screen, viewer toggle and info drawer passed.");
  return 0;
}
