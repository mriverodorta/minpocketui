/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Motion engine core (2.20.0, MP_UI_FEATURE_MOTION_ENGINE, proposal 0018): curves, tweens with delays (sequence and
 * stagger) at fixed instants, ambient loops at 30 fps dropping to 10 fps after the idle time and back on input,
 * the Animations setting (Off: loops stand still, functional motion runs), reduced motion, and no frames once
 * everything has settled. */
#include <minpocket/ui/ui.h>

#include <math.h>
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
#define NEAR(a, b) (fabsf((float)(a) - (float)(b)) < 0.002f)

typedef struct model {
  float target;
  float value[4];
  bool loop;
  float phase;
} model;

static void declare(mp_ui *ui, void *user) {
  model *m = user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
    for (unsigned i = 0; i < 4; ++i) /* a staggered arrival: item i starts 50 ms after item i - 1 */
      m->value[i] = mp_ui_tween(ui, "item", i, m->target, 50u * i, 200, MP_UI_CURVE_EASE_OUT);
    m->phase = m->loop ? mp_ui_loop(ui, "glow", 0, 6000) : -1.0f;
  }
}

static int64_t step(mp_ui *ui, model *m, uint64_t t_ms) { return mp_ui_step(ui, declare, m, 1000000u + t_ms * 1000u); }

/* Motion pictures (MP_UI_FEATURE_MOTION_PICTURES) */
static uint32_t still_px[16 * 8];
static bool show_picture = true;
static void declare_picture(mp_ui *ui, void *user) {
  (void)user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
    if (show_picture) {
      mp_ui_image still = {.pixels = still_px, .width = 16, .height = 8, .stride = 16, .opaque = true};
      mp_ui_picture_props props = {.size = sizeof props, .image = &still, .handle = 7, .motion = MP_UI_MOTION_LOOP};
      mp_ui_picture(ui, "sel", &props, &(mp_ui_style){.size = sizeof(mp_ui_style), .w = MP_UI_PX(16), .h = MP_UI_PX(8)});
    }
  }
}
static int64_t pstep(mp_ui *ui, uint64_t t_ms) { return mp_ui_step(ui, declare_picture, NULL, 1000000u + t_ms * 1000u); }
static uint32_t declares(mp_ui *ui) { mp_ui_stats st = {.size = sizeof st}; mp_ui_stats_get(ui, &st); return st.declares; }

static int motion_pictures(void) {
  CHECK(mp_ui_has(MP_UI_FEATURE_MOTION_PICTURES));
  mp_ui_config cfg = {.size = sizeof cfg, .width = 160, .height = 120};
  mp_ui *ui = mp_ui_create(&cfg);
  CHECK(ui);
  mp_ui_set_external(ui, MP_UI_EXTERNAL_PICTURES | MP_UI_EXTERNAL_LEVELS);
  CHECK(pstep(ui, 0) == 33333);
  CHECK(mp_ui_motion_pictures(ui));
  mp_ui_placed_picture pic[4] = {{0}};
  CHECK(mp_ui_level_pictures(ui, 0, pic, 4) == 1 && pic[0].handle == 7);
  uint32_t ms = 99;
  CHECK(mp_ui_picture_motion(ui, pic[0].id, &ms) == 1 && ms == 0);
  uint32_t d0 = declares(ui);
  CHECK(pstep(ui, 34) == 33333); /* a frame without declaring */
  CHECK(pstep(ui, 1000) == 33333);
  CHECK(declares(ui) == d0);
  CHECK(mp_ui_picture_motion(ui, pic[0].id, &ms) == 1 && ms == 1000);
  CHECK(pstep(ui, 61000) == 100000); /* no input for a minute: 10 fps */
  mp_ui_input(ui, MP_UI_ACT_UP, true, 1000000u + 61010u * 1000u);
  mp_ui_input(ui, MP_UI_ACT_UP, false, 1000000u + 61020u * 1000u);
  CHECK(pstep(ui, 61100) == 33333);
  /* Animations Off: still frame, no frames */
  mp_ui_set_animations(ui, MP_UI_ANIMATIONS_OFF);
  CHECK(pstep(ui, 62000) == MP_UI_IDLE);
  CHECK(!mp_ui_motion_pictures(ui));
  CHECK(mp_ui_picture_motion(ui, pic[0].id, &ms) == 0 && ms == 0);
  mp_ui_set_animations(ui, MP_UI_ANIMATIONS_ON); /* starts over */
  CHECK(pstep(ui, 63000) == 33333);
  CHECK(mp_ui_picture_motion(ui, pic[0].id, &ms) == 1 && ms == 0);
  CHECK(pstep(ui, 63500) == 33333 && mp_ui_picture_motion(ui, pic[0].id, &ms) == 1 && ms == 500);
  /* gone: no frames, unknown id */
  show_picture = false;
  mp_ui_invalidate(ui);
  CHECK(pstep(ui, 64000) == MP_UI_IDLE);
  CHECK(mp_ui_picture_motion(ui, pic[0].id, &ms) == -1 && ms == 0);
  CHECK(mp_ui_picture_motion(NULL, 1, &ms) == -1);
  CHECK(!mp_ui_motion_pictures(NULL));
  mp_ui_destroy(ui);
  return 0;
}

/* The comets highlight (MP_UI_FEATURE_SELECTION_MOTION, 2.21.0) */
enum { SW = 160, SH = 120 };
static uint32_t full_px[SW * SH], kept_px[SW * SH];
static void declare_row(mp_ui *ui, void *user) {
  (void)user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG) {
    MP_UI_ROW(ui, "row", .w = MP_UI_PX(140), .h = MP_UI_PX(30), .bg = MP_UI_C_FOCUS_BG, .fg = MP_UI_C_FOCUS_FG) {
      mp_ui_text(ui, "label", "Good dog", &(mp_ui_style){.size = sizeof(mp_ui_style)});
    }
  }
}
static int64_t rstep(mp_ui *ui, uint64_t t_ms) { return mp_ui_step(ui, declare_row, NULL, 1000000u + t_ms * 1000u); }
static void render_full(mp_ui *ui) {
  mp_ui_target t = {.size = sizeof t, .pixels = full_px, .width = SW, .height = SH};
  mp_ui_render(ui, &t, NULL, 0);
}
/* Pixels of the row (0,0)-(140,30) that are neither the text's colour nor `not`: -1 when the text's colour is missing */
static int row_count(uint32_t fill, uint32_t ink, bool equal) {
  int n = 0, ink_seen = 0;
  for (int y = 0; y < 30; ++y)
    for (int x = 0; x < 140; ++x) {
      uint32_t c = full_px[y * SW + x] | 0xff000000u;
      if (c == (ink | 0xff000000u)) {
        ink_seen++;
        continue;
      }
      n += equal ? c == (fill | 0xff000000u) : c != (fill | 0xff000000u);
    }
  return ink_seen ? n : -1;
}

/* A picture on a highlight with host levels: the highlight stays a UI drawing, never a lifted flat fill */
static uint32_t art_px[8 * 8];
static void declare_tile(mp_ui *ui, void *user) {
  (void)user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG) {
    MP_UI_COL(ui, "tile", .w = MP_UI_PX(60), .h = MP_UI_PX(60), .p = MP_UI_SP_2, .bg = MP_UI_C_FOCUS_BG) {
      mp_ui_image art = {.pixels = art_px, .width = 8, .height = 8, .stride = 8, .opaque = true};
      mp_ui_picture_props props = {.size = sizeof props, .image = &art, .handle = 9};
      mp_ui_picture(ui, "art", &props, &(mp_ui_style){.size = sizeof(mp_ui_style), .w = MP_UI_PX(40), .h = MP_UI_PX(40)});
    }
  }
}
static int lifted_fills(mp_ui *ui) {
  int n = 0;
  for (int level = 0; level < mp_ui_levels(ui); ++level) {
    mp_ui_placed_picture pic[8];
    int count = mp_ui_level_pictures(ui, level, pic, 8);
    for (int i = 0; i < count && i < 8; ++i)
      n += pic[i].image.width == 1 && pic[i].image.height == 1;
  }
  return n;
}
static int selection_levels(void) {
  mp_ui_config cfg = {.size = sizeof cfg, .width = SW, .height = SH};
  mp_ui *ui = mp_ui_create(&cfg);
  CHECK(ui);
  mp_ui_set_external(ui, MP_UI_EXTERNAL_PICTURES | MP_UI_EXTERNAL_IMAGES | MP_UI_EXTERNAL_LEVELS);
  CHECK(mp_ui_step(ui, declare_tile, NULL, 1000000u) == MP_UI_IDLE);
  render_full(ui);
  int plain = lifted_fills(ui);
  mp_ui_set_selection_motion(ui, MP_UI_SELECTION_COMETS);
  CHECK(mp_ui_step(ui, declare_tile, NULL, 1500000u) == 33333);
  render_full(ui);
  CHECK(lifted_fills(ui) == 0);
  CHECK(plain == 2); /* plain: the screen's and the tile's fills under the picture are lifted to the host */
  mp_ui_destroy(ui);
  return 0;
}

static int selection_motion(void) {
  CHECK(mp_ui_has(MP_UI_FEATURE_SELECTION_MOTION));
  mp_ui_config cfg = {.size = sizeof cfg, .width = SW, .height = SH};
  mp_ui *ui = mp_ui_create(&cfg);
  CHECK(ui);
  const mp_ui_theme *th = mp_ui_theme_default();
  uint32_t fill = mp_ui_theme_color(th, MP_UI_C_FOCUS_BG), ink = mp_ui_theme_color(th, MP_UI_C_FOCUS_FG);
  /* plain (default): the flat focus fill, no frames */
  CHECK(mp_ui_get_selection_motion(ui) == MP_UI_SELECTION_PLAIN);
  CHECK(rstep(ui, 0) == MP_UI_IDLE);
  render_full(ui);
  CHECK(row_count(fill, ink, false) == 0);
  /* comets: frames at the ambient rate; at 500 ms (mid-breath) no pixel of the row keeps the flat colour, the
   * insides of o, d and the letters' gaps included, and the text keeps its colour over it */
  mp_ui_set_selection_motion(ui, MP_UI_SELECTION_COMETS);
  CHECK(mp_ui_get_selection_motion(ui) == MP_UI_SELECTION_COMETS);
  CHECK(rstep(ui, 0) == 33333);
  CHECK(rstep(ui, 500) == 33333);
  render_full(ui);
  CHECK(row_count(fill, ink, true) == 0);
  static uint32_t at500[SW * SH];
  memcpy(at500, full_px, sizeof at500);
  /* it moves: another instant differs, and a kept buffer repainted from its damage equals a full paint */
  mp_ui_target kept = {.size = sizeof kept, .pixels = kept_px, .width = SW, .height = SH, .age = 0};
  mp_ui_render(ui, &kept, NULL, 0);
  CHECK(rstep(ui, 1300) == 33333);
  kept.age = 1;
  mp_ui_rect dmg[8];
  int n = mp_ui_render(ui, &kept, dmg, 8);
  CHECK(n >= 1);
  render_full(ui);
  CHECK(memcmp(full_px, at500, sizeof at500) != 0);
  CHECK(memcmp(full_px, kept_px, sizeof kept_px) == 0);
  /* the same instant gives the same pixels (a golden can render any time) */
  CHECK(rstep(ui, 4500) == 33333); /* 4500 ms = 500 ms in the 4 s loop */
  render_full(ui);
  CHECK(memcmp(full_px, at500, sizeof at500) == 0);
  /* idle for a minute: 10 fps */
  CHECK(rstep(ui, 61000) == 100000);
  /* Animations Off: the plain fill, no frames */
  mp_ui_set_animations(ui, MP_UI_ANIMATIONS_OFF);
  CHECK(rstep(ui, 62000) == MP_UI_IDLE);
  render_full(ui);
  CHECK(row_count(fill, ink, false) == 0);
  mp_ui_set_animations(ui, MP_UI_ANIMATIONS_ON);
  mp_ui_set_selection_motion(ui, MP_UI_SELECTION_PLAIN);
  CHECK(rstep(ui, 63000) == MP_UI_IDLE);
  CHECK(mp_ui_get_selection_motion(NULL) == MP_UI_SELECTION_PLAIN);
  mp_ui_set_selection_motion(NULL, MP_UI_SELECTION_COMETS);
  mp_ui_destroy(ui);
  return 0;
}

int main(void) {
  CHECK(mp_ui_has(MP_UI_FEATURE_MOTION_ENGINE));
  CHECK(mp_ui_has(MP_UI_FEATURE_MOTION));

  /* curves: ends, monotonic, shapes */
  const mp_ui_curve curves[] = {MP_UI_CURVE_LINEAR, MP_UI_CURVE_EASE_OUT, MP_UI_CURVE_EASE_IN, MP_UI_CURVE_EASE_IN_OUT,
                                MP_UI_CURVE_EMPHASIZED};
  for (unsigned c = 0; c < sizeof curves / sizeof curves[0]; ++c) {
    CHECK(mp_ui_curve_at(curves[c], -1.0f) == 0.0f && mp_ui_curve_at(curves[c], 0.0f) == 0.0f);
    CHECK(mp_ui_curve_at(curves[c], 1.0f) == 1.0f && mp_ui_curve_at(curves[c], 2.0f) == 1.0f);
    CHECK(mp_ui_curve_at(curves[c], NAN) == 0.0f);
    float last = 0.0f;
    for (int i = 1; i <= 100; ++i) {
      float v = mp_ui_curve_at(curves[c], i / 100.0f);
      CHECK(v >= last && v <= 1.0f);
      last = v;
    }
  }
  CHECK(NEAR(mp_ui_curve_at(MP_UI_CURVE_LINEAR, 0.25f), 0.25f));
  CHECK(NEAR(mp_ui_curve_at(MP_UI_CURVE_EASE_OUT, 0.5f), 0.875f));
  CHECK(NEAR(mp_ui_curve_at(MP_UI_CURVE_EASE_IN, 0.5f), 0.125f));
  CHECK(NEAR(mp_ui_curve_at(MP_UI_CURVE_EASE_IN_OUT, 0.5f), 0.5f));
  CHECK(mp_ui_curve_at(MP_UI_CURVE_EMPHASIZED, 0.3f) > mp_ui_curve_at(MP_UI_CURVE_EASE_OUT, 0.3f));

  mp_ui_config cfg = {.size = sizeof cfg, .width = 160, .height = 120};
  mp_ui *ui = mp_ui_create(&cfg);
  CHECK(ui);
  CHECK(mp_ui_get_animations(ui) == MP_UI_ANIMATIONS_ON);
  CHECK(mp_ui_time_ms(ui) == 0);
  model m = {.target = 0.0f};

  /* first declaration: values start at their target, nothing moves */
  CHECK(step(ui, &m, 0) == MP_UI_IDLE);
  CHECK(mp_ui_time_ms(ui) == 0);
  for (int i = 0; i < 4; ++i)
    CHECK(m.value[i] == 0.0f);

  /* the target changes at t = 100 ms: item i starts at 100 + 50 i, lasts 200 ms */
  m.target = 1.0f;
  mp_ui_invalidate(ui);
  CHECK(step(ui, &m, 100) == 33333);
  CHECK(mp_ui_time_ms(ui) == 100);
  for (int i = 0; i < 4; ++i)
    CHECK(m.value[i] == 0.0f);
  step(ui, &m, 200); /* item 0 half way, item 1 a quarter, item 2 at its start, item 3 waiting */
  CHECK(NEAR(m.value[0], mp_ui_curve_at(MP_UI_CURVE_EASE_OUT, 0.5f)));
  CHECK(NEAR(m.value[1], mp_ui_curve_at(MP_UI_CURVE_EASE_OUT, 0.25f)));
  CHECK(m.value[2] == 0.0f && m.value[3] == 0.0f);
  step(ui, &m, 300);
  CHECK(m.value[0] == 1.0f);
  CHECK(NEAR(m.value[2], mp_ui_curve_at(MP_UI_CURVE_EASE_OUT, 0.5f)));
  CHECK(NEAR(m.value[3], mp_ui_curve_at(MP_UI_CURVE_EASE_OUT, 0.25f)));
  /* a late frame: the motion is where time says, not one frame further */
  step(ui, &m, 420);
  CHECK(NEAR(m.value[3], mp_ui_curve_at(MP_UI_CURVE_EASE_OUT, (420 - 250) / 200.0f)));
  CHECK(step(ui, &m, 460) == MP_UI_IDLE); /* all arrived: no frames */
  for (int i = 0; i < 4; ++i)
    CHECK(m.value[i] == 1.0f);

  /* a new target while moving starts from where it is */
  m.target = 0.0f;
  mp_ui_invalidate(ui);
  step(ui, &m, 1000);
  step(ui, &m, 1100);
  float mid = m.value[0];
  CHECK(mid > 0.0f && mid < 1.0f);
  m.target = 1.0f;
  mp_ui_invalidate(ui);
  step(ui, &m, 1100);
  CHECK(NEAR(m.value[0], mid));
  step(ui, &m, 1400);

  /* reduced motion: tweens are instant */
  mp_ui_set_reduced_motion(ui, true);
  m.target = 5.0f;
  mp_ui_invalidate(ui);
  CHECK(step(ui, &m, 1500) == MP_UI_IDLE);
  CHECK(m.value[0] == 5.0f && m.value[3] == 5.0f);
  mp_ui_set_reduced_motion(ui, false);
  step(ui, &m, 1510);

  /* ambient loop: phase from the step it was first declared; 30 fps */
  m.loop = true;
  mp_ui_invalidate(ui);
  CHECK(step(ui, &m, 2000) == 33333);
  CHECK(m.phase == 0.0f);
  CHECK(step(ui, &m, 2010) == 23333); /* not due yet: no declaration, the due time comes closer */
  CHECK(m.phase == 0.0f);
  step(ui, &m, 3500);
  CHECK(NEAR(m.phase, 0.25f));
  step(ui, &m, 2000 + 6000 + 1500); /* wraps at its period */
  CHECK(NEAR(m.phase, 0.25f));

  /* after 1 minute without input: 10 fps; an input brings 30 fps back */
  CHECK(step(ui, &m, 59000) == 33333); /* 58 s since the first step, no input yet */
  CHECK(step(ui, &m, 61000) == 100000);
  mp_ui_input(ui, MP_UI_ACT_DOWN, true, 1000000u + 61050u * 1000u);
  mp_ui_input(ui, MP_UI_ACT_DOWN, false, 1000000u + 61060u * 1000u);
  CHECK(step(ui, &m, 61200) == 33333);
  CHECK(step(ui, &m, 61200 + 60000) == 100000);
  mp_ui_set_ambient_idle(ui, 0); /* never drop */
  CHECK(step(ui, &m, 61200 + 60200) == 33333);
  mp_ui_set_ambient_idle(ui, 60000);

  /* Animations Off: the loop stands still at its still frame and asks for no frames; tweens still run */
  mp_ui_set_animations(ui, MP_UI_ANIMATIONS_OFF);
  CHECK(mp_ui_get_animations(ui) == MP_UI_ANIMATIONS_OFF);
  CHECK(step(ui, &m, 130000) == MP_UI_IDLE);
  CHECK(m.phase == 0.0f);
  m.target = 7.0f;
  mp_ui_invalidate(ui);
  CHECK(step(ui, &m, 130100) == 33333);
  step(ui, &m, 130200);
  CHECK(m.value[0] > 5.0f && m.value[0] < 7.0f);
  step(ui, &m, 131000);
  CHECK(m.value[3] == 7.0f);
  CHECK(step(ui, &m, 131100) == MP_UI_IDLE);
  /* On again: the loop starts over from its still frame */
  mp_ui_set_animations(ui, MP_UI_ANIMATIONS_ON);
  CHECK(step(ui, &m, 140000) == 100000); /* still no input for over a minute: 10 fps */
  CHECK(m.phase == 0.0f);
  step(ui, &m, 141500);
  CHECK(NEAR(m.phase, 0.25f));

  /* a loop no longer declared stops costing anything */
  m.loop = false;
  mp_ui_invalidate(ui);
  CHECK(step(ui, &m, 141600) == MP_UI_IDLE);
  CHECK(step(ui, &m, 145000) == MP_UI_IDLE);

  /* NULL safety */
  mp_ui_set_animations(NULL, MP_UI_ANIMATIONS_OFF);
  mp_ui_set_ambient_idle(NULL, 1);
  CHECK(mp_ui_get_animations(NULL) == MP_UI_ANIMATIONS_ON);
  CHECK(mp_ui_time_ms(NULL) == 0);
  CHECK(mp_ui_tween(NULL, "x", 0, 3.0f, 0, 100, MP_UI_CURVE_LINEAR) == 3.0f);
  CHECK(mp_ui_loop(NULL, "x", 0, 100) == 0.0f);
  CHECK(mp_ui_tween(ui, "x", 0, 3.0f, 0, 100, MP_UI_CURVE_LINEAR) == 3.0f); /* outside a declaration */
  CHECK(mp_ui_loop(ui, "x", 0, 100) == 0.0f);

  mp_ui_destroy(ui);
  if (motion_pictures())
    return 1;
  if (selection_motion())
    return 1;
  if (selection_levels())
    return 1;
  puts("motion engine: ok");
  return 0;
}
