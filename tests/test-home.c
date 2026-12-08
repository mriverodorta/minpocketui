/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Home pieces through the public API (2.0.0-pre.15): style.opacity, Picture fades and the curved mask, external
 * pictures (holes in the UI, listed for the host with their opacity), the Shelf (virtualised, v1 scrolling, growth,
 * preload window, Left left to the screen at the first card), the NavRail drawer and shortcuts, and BackdropArt's
 * cross-fade. */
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

enum { W = 960, H = 720, GAMES = 11 };

#define ST(...) (&(mp_ui_style){.size = sizeof(mp_ui_style), __VA_ARGS__})

typedef struct model {
  int scene; /* 0 = paint checks, 1 = home */
  /* paint checks */
  uint8_t opacity, fade_left, mask;
  bool cached;
  /* home */
  unsigned focus, nav, cards_declared, lowest, highest;
  int grown_width, accepted, nav_accepted;
  bool shortcuts;
  unsigned art; /* 0 or 1 */
  uint8_t art_spring;
  mp_ui_shelf_view view;
  mp_ui_id shelf, rail;
  /* carousel (scene 2) */
  bool wrap;
  mp_ui_id lit_id;
} model;

static uint32_t white[16 * 16], red[16 * 16], blue[16 * 16];
static const mp_ui_image white_im = {sizeof(mp_ui_image), white, 16, 16, 16, 1, 0};
static const mp_ui_image red_im = {sizeof(mp_ui_image), red, 16, 16, 16, 1, 0};
static const mp_ui_image blue_im = {sizeof(mp_ui_image), blue, 16, 16, 16, 1, 0};

static void card(mp_ui *ui, const mp_ui_shelf_card *c, void *user) {
  model *m = user;
  m->cards_declared++;
  if (c->index < m->lowest)
    m->lowest = c->index;
  if (c->index > m->highest)
    m->highest = c->index;
  if (c->lit)
    m->grown_width = c->width;
  char caption[32];
  snprintf(caption, sizeof(caption), "Game %u", c->index);
  mp_ui_shelf_card_view(ui, c,
                        &(mp_ui_shelf_card_props){.size = sizeof(mp_ui_shelf_card_props), .image = &red_im,
                                                  .handle = 100 + c->index, .caption = caption});
}

static void paint_scene(mp_ui *ui, model *m) {
  MP_UI_ROW(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG) {
    /* 0..199: a white box at the given opacity over the background */
    MP_UI_BOX(ui, "box", .w = MP_UI_PX(200), .h = MP_UI_GROW(1), .bg = MP_UI_C_FG, .opacity = m->opacity) {}
    /* 200..599: a white picture with a fade or the mask, inside an element with a black background */
    MP_UI_BOX(ui, "frame", .w = MP_UI_PX(400), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG,
              .cache = m->cached ? MP_UI_CACHE_AUTO : 0, .opacity = m->cached ? 128 : 0) {
      mp_ui_picture(ui, "picture",
                    &(mp_ui_picture_props){.size = sizeof(mp_ui_picture_props), .image = &white_im, .handle = 7,
                                           .fade = {m->fade_left, 0, 0, 0}, .mask = m->mask, .mask_left = 25,
                                           .mask_inset = 4},
                    ST(.w = MP_UI_GROW(1), .h = MP_UI_GROW(1)));
    }
  }
}

static void home_scene(mp_ui *ui, model *m) {
  static const mp_ui_nav_item items[] = {{"Search", MP_UI_ICON_INFO, MP_UI_GLYPH_X},
                                         {"Library", MP_UI_ICON_GRID, MP_UI_GLYPH_A},
                                         {"Settings", MP_UI_ICON_SLIDERS, MP_UI_GLYPH_START}};
  m->cards_declared = 0;
  m->lowest = ~0u;
  m->highest = 0;
  m->grown_width = 0;
  MP_UI_STACK(ui, "home", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG) {
    mp_ui_backdrop_art(ui, "art",
                       &(mp_ui_backdrop_art_props){.size = sizeof(mp_ui_backdrop_art_props),
                                                   .image = m->art ? &blue_im : &white_im, .handle = 1 + m->art,
                                                   .spring = m->art_spring, .mask = MP_UI_MASK_CURVE,
                                                   .mask_left = 25, .mask_inset = 4});
    MP_UI_COL(ui, "content", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .pl = MP_UI_SP_16, .justify = MP_UI_ALIGN_END,
              .pb = MP_UI_SP_16) {
      MP_UI_ROW(ui, "clip", .w = MP_UI_PX(860)) {
        m->shelf = mp_ui_id_of(ui, "games", 0);
        if (mp_ui_shelf(ui, "games", GAMES, &m->focus, card, m,
                        &(mp_ui_shelf_props){.size = sizeof(mp_ui_shelf_props), .accept = "Play", .view = &m->view}))
          m->accepted++;
      }
    }
    m->rail = mp_ui_id_of(ui, "rail", 0);
    int got = mp_ui_nav_rail(ui, "rail", &m->nav, items, 3,
                             &(mp_ui_nav_rail_props){.size = sizeof(mp_ui_nav_rail_props), .content = m->shelf,
                                                     .show_shortcuts = m->shortcuts});
    if (got >= 0)
      m->nav_accepted = got;
  }
}

/* 2.0.0-pre.18: a carousel, the focused card centred; with wrap the row loops. */
static void slide(mp_ui *ui, const mp_ui_shelf_card *c, void *user) {
  model *m = user;
  m->cards_declared++;
  if (c->index < m->lowest)
    m->lowest = c->index;
  if (c->index > m->highest)
    m->highest = c->index;
  MP_UI_STACK(ui, "slide", .w = MP_UI_PX(c->width), .h = MP_UI_PX(c->height)) {
    if (c->lit)
      m->lit_id = mp_ui_last_id(ui);
    MP_UI_BOX(ui, "face", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_ACCENT) {}
    /* a stack's second child floats: it must stay inside the row's clip like the face */
    MP_UI_BOX(ui, "badge", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_DANGER) {}
  }
}

static void carousel_scene(mp_ui *ui, model *m) {
  m->cards_declared = 0;
  m->lowest = ~0u;
  m->highest = 0;
  m->lit_id = 0;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .pl = MP_UI_SP_16) {
    MP_UI_ROW(ui, "clip", .w = MP_UI_PX(860)) { /* x 64..923 */
      m->shelf = mp_ui_id_of(ui, "slides", 0);
      mp_ui_shelf(ui, "slides", 5, &m->focus, slide, m,
                  &(mp_ui_shelf_props){.size = sizeof(mp_ui_shelf_props), .card_width = 200, .card_height = 120,
                                       .focus_percent = 100, .scroll = MP_UI_SHELF_CENTER, .wrap = m->wrap,
                                       .view = &m->view});
    }
  }
}

static void declare(mp_ui *ui, void *user) {
  model *m = user;
  if (m->scene == 0)
    paint_scene(ui, m);
  else if (m->scene == 1)
    home_scene(ui, m);
  else
    carousel_scene(ui, m);
}

/* The focused card's centre, minus the carousel's. */
static int off_centre(mp_ui *ui, model *m) {
  mp_ui_rect card, row;
  if (!m->lit_id || mp_ui_element_box(ui, m->lit_id, &card) || mp_ui_element_box(ui, m->shelf, &row))
    return 9999;
  return (card.x + card.w / 2) - (row.x + row.w / 2);
}

static uint64_t now = 1000000;
static uint32_t pixels[W * H];

static int64_t rest(mp_ui *ui, model *m) {
  int64_t due = mp_ui_step(ui, declare, m, now);
  for (int i = 0; i < 200 && due != MP_UI_IDLE; ++i)
    due = mp_ui_step(ui, declare, m, now += (uint64_t)(due > 0 ? due : 1));
  return due;
}

static void press(mp_ui *ui, model *m, mp_ui_action action) {
  now += 200000;
  mp_ui_input(ui, action, true, now);
  mp_ui_input(ui, action, false, now);
  rest(ui, m);
}

static uint32_t px(mp_ui *ui, model *m, int x, int y) {
  rest(ui, m);
  mp_ui_render(ui, &(mp_ui_target){.size = sizeof(mp_ui_target), .pixels = pixels, .width = W, .height = H}, NULL, 0);
  return pixels[y * W + x];
}

static int green(uint32_t p) { return (int)(p >> 8 & 0xff); }

int main(void) {
  for (int i = 0; i < 256; ++i) {
    white[i] = 0xffffffffu;
    red[i] = 0xffff0000u;
    blue[i] = 0xff0000ffu;
  }
  CHECK(mp_ui_has(MP_UI_FEATURE_HOME));
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = W, .height = H});
  CHECK(ui);
  model m = {0};

  /* ---- style.opacity ---- */
  uint32_t fg_full = px(ui, &m, 100, 100); /* opacity 0 is unset: opaque */
  m.opacity = 1;                           /* nearly transparent: the background */
  mp_ui_invalidate(ui);
  uint32_t bg = px(ui, &m, 100, 100);
  CHECK(fg_full != bg);
  m.opacity = 128;
  mp_ui_invalidate(ui);
  uint32_t half = px(ui, &m, 100, 100);
  int mid = (green(bg) + green(fg_full)) / 2;
  CHECK(abs(green(half) - mid) <= 2);

  /* ---- Picture: a linear left fade over half the box, and the curved mask ---- */
  m.opacity = 0;
  m.fade_left = 50;
  mp_ui_invalidate(ui);
  CHECK(green(px(ui, &m, 200, 360)) <= green(bg) + 2);              /* the left edge: transparent */
  CHECK(abs(green(px(ui, &m, 300, 360)) - (green(bg) + 255) / 2) <= 6); /* a quarter in: half */
  CHECK(green(px(ui, &m, 450, 360)) == 255);                         /* past the fade: the picture */
  m.fade_left = 0;
  m.mask = MP_UI_MASK_CURVE;
  mp_ui_invalidate(ui);
  CHECK(green(px(ui, &m, 599, 360)) >= 250); /* right middle: clear */
  CHECK(green(px(ui, &m, 230, 360)) <= green(bg) + 1); /* outside the ellipse (left quarter) */
  CHECK(green(px(ui, &m, 599, 2)) <= green(bg) + 40); /* the top right corner fades */

  /* ---- External pictures: a hole in the UI, listed with handle, box and opacity ---- */
  m.mask = 0;
  mp_ui_set_external_pictures(ui, true);
  mp_ui_invalidate(ui);
  CHECK(px(ui, &m, 400, 360) == 0);
  CHECK(px(ui, &m, 100, 100) == fg_full); /* the rest is drawn */
  mp_ui_placed_picture placed[4];
  CHECK(mp_ui_pictures(ui, placed, 4) == 1);
  CHECK(placed[0].handle == 7 && placed[0].alpha == 255 && placed[0].box.x == 200 && placed[0].box.w == 400);
  CHECK(placed[0].mask == 0 && placed[0].image.pixels == white);
  CHECK(mp_ui_pictures(ui, NULL, 0) == 1);
  CHECK(mp_ui_pictures(ui, NULL, 1) == -1);
  /* Inside a cached element at half opacity: still a hole in the output, and the opacity goes to the host. */
  m.cached = true;
  mp_ui_invalidate(ui);
  for (int i = 0; i < 4; ++i) /* the layer settles into its buffer */
    CHECK(px(ui, &m, 400, 360) == 0);
  CHECK(mp_ui_pictures(ui, placed, 4) == 1 && placed[0].alpha == 128);
  m.cached = false;
  mp_ui_set_external_pictures(ui, false);
  mp_ui_invalidate(ui);
  CHECK(px(ui, &m, 400, 360) == 0xffffffffu);

  /* ---- Shelf ---- */
  m.scene = 1;
  mp_ui_set_external_pictures(ui, true);
  mp_ui_invalidate(ui);
  rest(ui, &m);
  mp_ui_focus(ui, m.shelf);
  rest(ui, &m);
  CHECK(mp_ui_has_focus(ui, m.shelf, true));
  CHECK(m.focus == 0 && m.view.first == 0 && m.view.shown == 4); /* 860 px: three whole cards and part of a fourth */
  CHECK(m.lowest == 0 && m.highest == 3 && m.cards_declared == 4);
  CHECK(m.view.preload_first == 0 && m.view.preload_count == 6 && m.view.card_width == 224);
  CHECK(m.grown_width == 224 * 108 / 100); /* the focused card has grown */
  press(ui, &m, MP_UI_ACT_LEFT);           /* not taken at the first card: focus moves on, to the rail */
  CHECK(m.focus == 0 && mp_ui_has_focus(ui, m.rail, true));
  press(ui, &m, MP_UI_ACT_RIGHT); /* the rail gives focus back */
  CHECK(mp_ui_has_focus(ui, m.shelf, true));
  press(ui, &m, MP_UI_ACT_RIGHT);
  press(ui, &m, MP_UI_ACT_RIGHT);
  CHECK(m.focus == 2 && m.view.first == 0); /* the third card is the last whole one: no scroll yet */
  press(ui, &m, MP_UI_ACT_RIGHT);
  CHECK(m.focus == 3 && m.view.first == 1); /* v1: the row moves a card, focus stays on the third slot */
  CHECK(m.lowest == 1 && m.highest == 4);
  CHECK(m.view.preload_first == 0 && m.view.preload_count == 7);
  /* Mid-scroll the row is between cards: the card leaving on the left is cut, and still declared. */
  now += 200000;
  mp_ui_input(ui, MP_UI_ACT_RIGHT, true, now);
  mp_ui_input(ui, MP_UI_ACT_RIGHT, false, now);
  mp_ui_step(ui, declare, &m, now);
  mp_ui_step(ui, declare, &m, now += 60000);
  CHECK(m.focus == 4 && m.lowest == 1 && m.highest == 5);
  int pictures = mp_ui_pictures(ui, placed, 4);
  CHECK(pictures > 2);
  rest(ui, &m);
  CHECK(m.view.first == 2);
  for (int i = 0; i < 10; ++i)
    press(ui, &m, MP_UI_ACT_RIGHT);
  CHECK(m.focus == GAMES - 1 && m.view.first == GAMES - 3 && m.view.shown == 3);
  press(ui, &m, MP_UI_ACT_ACCEPT);
  CHECK(m.accepted == 1);

  /* ---- NavRail ---- */
  mp_ui_rect box;
  CHECK(mp_ui_element_box(ui, mp_ui_id_child(m.rail, "drawer", 0), &box) == 0 && box.w == 60);
  m.shortcuts = true; /* the legend: a band with the glyphs, focus stays */
  mp_ui_invalidate(ui);
  rest(ui, &m);
  CHECK(mp_ui_element_box(ui, mp_ui_id_child(m.rail, "drawer", 0), &box) == 0 && box.w == 96);
  CHECK(mp_ui_has_focus(ui, m.shelf, true));
  m.shortcuts = false;
  mp_ui_invalidate(ui);
  mp_ui_focus(ui, m.rail);
  rest(ui, &m);
  CHECK(mp_ui_element_box(ui, mp_ui_id_child(m.rail, "drawer", 0), &box) == 0 && box.w == 288);
  CHECK(m.grown_width == 0); /* the shelf lost focus: no card grows */
  press(ui, &m, MP_UI_ACT_DOWN);
  press(ui, &m, MP_UI_ACT_DOWN);
  press(ui, &m, MP_UI_ACT_DOWN); /* stops at the end */
  CHECK(m.nav == 2);
  m.nav_accepted = -1;
  press(ui, &m, MP_UI_ACT_ACCEPT);
  CHECK(m.nav_accepted == 2);
  press(ui, &m, MP_UI_ACT_BACK);
  CHECK(mp_ui_has_focus(ui, m.shelf, true));
  CHECK(mp_ui_element_box(ui, mp_ui_id_child(m.rail, "drawer", 0), &box) == 0 && box.w == 60);

  /* ---- BackdropArt: at once without a spring, a cross-fade with one ---- */
  int n = mp_ui_pictures(ui, placed, 4);
  CHECK(n >= 1 && placed[0].handle == 1 && placed[0].mask == MP_UI_MASK_CURVE && placed[0].mask_left == 25);
  m.art = 1;
  mp_ui_invalidate(ui);
  rest(ui, &m);
  CHECK(mp_ui_pictures(ui, placed, 1) >= 1 && placed[0].handle == 2 && placed[0].alpha == 255);
  m.art_spring = MP_UI_SPRING_SNAPPY;
  mp_ui_invalidate(ui);
  rest(ui, &m);
  m.art = 0;
  mp_ui_invalidate(ui);
  mp_ui_step(ui, declare, &m, now += 1000);
  mp_ui_step(ui, declare, &m, now += 60000);
  CHECK(mp_ui_pictures(ui, placed, 2) >= 2);
  CHECK(placed[0].handle == 2 && placed[0].alpha == 255 && placed[1].handle == 1);
  CHECK(placed[1].alpha > 0 && placed[1].alpha < 255);
  rest(ui, &m);
  CHECK(mp_ui_pictures(ui, placed, 1) >= 1 && placed[0].handle == 1 && placed[0].alpha == 255);

  /* ---- Carousel: Shelf MP_UI_SHELF_CENTER (2.0.0-pre.18) ---- */
  CHECK(mp_ui_has(MP_UI_FEATURE_MARKUP_OPTIONS));
  m.scene = 2;
  m.focus = 0;
  m.wrap = false;
  mp_ui_invalidate(ui);
  rest(ui, &m);
  mp_ui_focus(ui, m.shelf);
  rest(ui, &m);
  CHECK(mp_ui_has_focus(ui, m.shelf, true));
  int centre = off_centre(ui, &m);
  CHECK(centre >= -1 && centre <= 1);            /* the first card centred, nothing to its left */
  CHECK(m.lowest == 0 && m.highest == 2);        /* 860 px around a centred 200 px card: two more on the right */
  press(ui, &m, MP_UI_ACT_LEFT);                 /* no wrap: not taken at the first card */
  CHECK(m.focus == 0);
  press(ui, &m, MP_UI_ACT_RIGHT);
  press(ui, &m, MP_UI_ACT_RIGHT);
  centre = off_centre(ui, &m);
  CHECK(m.focus == 2 && centre >= -1 && centre <= 1);
  CHECK(m.lowest == 0 && m.highest == 4);
  /* card 0 is cut by the row's left edge (x 64): its floating badge is clipped with it */
  uint32_t danger = mp_ui_theme_color(mp_ui_theme_default(), MP_UI_C_DANGER);
  CHECK(px(ui, &m, 100, 60) == danger && px(ui, &m, 40, 60) != danger);
  m.wrap = true;
  mp_ui_invalidate(ui);
  press(ui, &m, MP_UI_ACT_RIGHT);
  press(ui, &m, MP_UI_ACT_RIGHT);
  press(ui, &m, MP_UI_ACT_RIGHT); /* past the last card: the first, the short way on */
  centre = off_centre(ui, &m);
  CHECK(m.focus == 0 && centre >= -1 && centre <= 1);
  CHECK(m.lowest == 0 && m.highest == 4); /* cards 3 and 4 on its left again */
  press(ui, &m, MP_UI_ACT_LEFT);
  centre = off_centre(ui, &m);
  CHECK(m.focus == 4 && centre >= -1 && centre <= 1);
  m.focus = 1; /* moved by the screen: the near way, and centred */
  mp_ui_invalidate(ui);
  rest(ui, &m);
  centre = off_centre(ui, &m);
  CHECK(centre >= -1 && centre <= 1);

  mp_ui_destroy(ui);
  printf("home: ok\n");
  return 0;
}
