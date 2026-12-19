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
  puts("motion engine: ok");
  return 0;
}
