/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Springs from the theme's motion tokens, colour transitions, presence fades
 * and animated values. Everything reads ui->now_us, the time of the step. */
#include "internal.h"

#include <math.h>
#include <string.h>

void mp_ui_set_reduced_motion(mp_ui *ui, bool reduced) {
  if (ui && ui->reduced_motion != reduced) {
    ui->reduced_motion = reduced;
    ui->invalidated = true;
  }
}

/* A spring that settles at its token duration: zeta = 1 - bounce, and the
 * stiffness is chosen so the motion is within 0.1% of the target at the end
 * of the duration, where it is snapped. */
float mp_ui__spring_progress(const mp_ui *ui, uint8_t spring, uint64_t start_us, bool *done) {
  int duration_ms = 0, bounce = 0;
  mp_ui_theme_spring(ui->theme, spring ? spring : MP_UI_SPRING_SNAPPY, &duration_ms, &bounce);
  double t = ui->now_us > start_us ? (double)(ui->now_us - start_us) / 1000.0 : 0.0;
  if (ui->reduced_motion || duration_ms <= 0 || t >= duration_ms) {
    *done = true;
    return 1.0f;
  }
  *done = false;
  double zeta = 1.0 - bounce / 1000.0;
  if (zeta < 0.05)
    zeta = 0.05;
  double omega = 9.23 / (zeta * duration_ms); /* per ms */
  double x;
  if (zeta >= 0.999) {
    double wt = omega * t;
    x = 1.0 - (1.0 + wt) * exp(-wt);
  } else {
    double wd = omega * sqrt(1.0 - zeta * zeta);
    x = 1.0 - exp(-zeta * omega * t) * (cos(wd * t) + zeta / sqrt(1.0 - zeta * zeta) * sin(wd * t));
  }
  return (float)x;
}

static uint32_t lerp_color(uint32_t from, uint32_t to, float p) {
  if (p >= 1.0f)
    return to;
  uint32_t out = 0;
  for (int shift = 0; shift < 32; shift += 8) {
    float a = (float)((from >> shift) & 0xff), b = (float)((to >> shift) & 0xff);
    float v = a + (b - a) * p;
    int c = (int)lroundf(v < 0 ? 0 : v > 255 ? 255 : v);
    out |= (uint32_t)c << shift;
  }
  return out;
}

uint32_t mp_ui__color_alpha(uint32_t argb, uint8_t alpha) {
  uint32_t a = ((argb >> 24) * alpha + 127) / 255;
  return (argb & 0x00ffffffu) | (a << 24);
}

typedef struct transition {
  uint32_t from, to;
  uint64_t start_us;
  uint8_t spring;
} transition;

uint32_t mp_ui__transition_color(mp_ui *ui, mp_ui_id id, uint32_t sub, uint8_t spring, uint32_t target) {
  uint32_t key = mp_ui__hash_bytes(id, &sub, sizeof(sub));
  key = mp_ui__hash_bytes(key, "transition", 10);
  bool created;
  transition *t = mp_ui__state_get(ui, key ? key : 1, sizeof(*t), &created);
  if (!t)
    return target;
  if (created) {
    t->from = t->to = target;
    t->start_us = 0;
    t->spring = spring;
    return target;
  }
  bool done;
  if (t->to != target) {
    float p = mp_ui__spring_progress(ui, t->spring, t->start_us, &done);
    t->from = done ? t->to : lerp_color(t->from, t->to, p);
    t->to = target;
    t->start_us = ui->now_us;
    t->spring = spring;
  }
  float p = mp_ui__spring_progress(ui, t->spring, t->start_us, &done);
  if (done)
    return t->to;
  ui->animating_paint = true;
  return lerp_color(t->from, t->to, p);
}

static uint32_t presence_key(mp_ui_id id, const char *what) { return mp_ui__hash_bytes(id, what, strlen(what)); }

uint8_t mp_ui__presence_alpha(mp_ui *ui, mp_ui_id id, uint8_t presence) {
  if (presence != MP_UI_PRESENCE_FADE)
    return 255;
  mp_ui__state_drop(ui, presence_key(id, "exit"));
  bool created;
  uint64_t *start = mp_ui__state_get(ui, presence_key(id, "enter"), sizeof(uint64_t), &created);
  if (!start)
    return 255;
  if (created)
    *start = ui->frame == 0 ? 0 : ui->now_us; /* the first frame appears at once */
  if (*start == 0)
    return 255;
  bool done;
  float p = mp_ui__spring_progress(ui, MP_UI_SPRING_SNAPPY, *start, &done);
  if (done) {
    *start = 0;
    return 255;
  }
  ui->animating_paint = true;
  float a = p < 0 ? 0 : p > 1 ? 1 : p;
  return (uint8_t)lroundf(a * 255.0f);
}

static bool group_in(const mp_ui__list *list, int count, uint32_t group) {
  for (int i = 0; i < count; ++i)
    if (list->cmds[i].group == group)
      return true;
  return false;
}

void mp_ui__presence_exits(mp_ui *ui, const mp_ui__list *previous, mp_ui__list *current) {
  int declared = current->count;
  uint32_t last_group = 0;
  bool last_keep = false;
  float last_p = 0;
  for (int i = 0; i < previous->count; ++i) {
    const mp_ui__cmd *old = &previous->cmds[i];
    if (!old->group)
      continue;
    if (old->group != last_group) {
      last_group = old->group;
      last_keep = false;
      if (group_in(current, declared, old->group) || mp_ui__find_node(ui, old->group) >= 0)
        continue;
      bool created, done;
      uint64_t *start = mp_ui__state_get(ui, presence_key(old->group, "exit"), sizeof(uint64_t), &created);
      if (!start)
        continue;
      if (created) {
        *start = ui->now_us;
        mp_ui__state_drop(ui, presence_key(old->group, "enter")); /* coming back fades in again */
      }
      float p = mp_ui__spring_progress(ui, MP_UI_SPRING_SNAPPY, *start, &done);
      if (done)
        continue;
      last_keep = true;
      last_p = p < 0 ? 0 : p > 1 ? 1 : p;
      ui->animating_paint = true;
    }
    if (!last_keep)
      continue;
    mp_ui__cmd *cmd = mp_ui__list_push(ui, current);
    if (!cmd)
      return;
    *cmd = *old;
    if (old->text) {
      cmd->text = mp_ui__list_text(ui, current, old->text, old->text_len);
      if (!cmd->text)
        cmd->text_len = 0;
    }
    if (old->layer && old->layer == old->group) /* the cached element fades out as a whole */
      cmd->fade = (uint8_t)(255 - lroundf((1.0f - last_p) * (float)(255 - old->fade)));
    else
      cmd->color = mp_ui__color_alpha(old->base_color, (uint8_t)lroundf((1.0f - last_p) * 255.0f)), cmd->fade = 0;
    mp_ui__cmd_finish(cmd);
  }
}

typedef struct animated {
  float from, to;
  uint64_t start_us;
  uint8_t spring;
} animated;

float mp_ui_animate(mp_ui *ui, const char *key, unsigned index, float target, mp_ui_spring spring) {
  if (!ui || !ui->declaring)
    return target;
  mp_ui_id id = mp_ui_id_of(ui, key, index);
  bool created, done;
  animated *a = mp_ui__state_get(ui, mp_ui__hash_bytes(id, "animate", 7), sizeof(*a), &created);
  if (!a)
    return target;
  if (created) {
    a->from = a->to = target;
    a->start_us = 0;
    a->spring = (uint8_t)spring;
    return target;
  }
  if (a->to != target) {
    float p = mp_ui__spring_progress(ui, a->spring, a->start_us, &done);
    a->from = done ? a->to : a->from + (a->to - a->from) * p;
    a->to = target;
    a->start_us = ui->now_us;
    a->spring = (uint8_t)spring;
  }
  float p = mp_ui__spring_progress(ui, a->spring, a->start_us, &done);
  if (done)
    return a->to;
  ui->animating_declare = true;
  return a->from + (a->to - a->from) * p;
}

/* ---- 2.20.0 motion engine core (proposal 0018) ---- */

void mp_ui_set_animations(mp_ui *ui, mp_ui_animations mode) {
  uint8_t m = mode == MP_UI_ANIMATIONS_OFF ? MP_UI_ANIMATIONS_OFF : MP_UI_ANIMATIONS_ON;
  if (ui && ui->animations != m) {
    ui->animations = m;
    ui->invalidated = true;
  }
}

mp_ui_animations mp_ui_get_animations(const mp_ui *ui) {
  return ui && ui->animations == MP_UI_ANIMATIONS_OFF ? MP_UI_ANIMATIONS_OFF : MP_UI_ANIMATIONS_ON;
}

void mp_ui_set_ambient_idle(mp_ui *ui, uint32_t idle_ms) {
  if (ui)
    ui->ambient_idle_ms = idle_ms;
}

uint64_t mp_ui_time_ms(const mp_ui *ui) {
  if (!ui || !ui->first_us || ui->now_us < ui->first_us)
    return 0;
  return (ui->now_us - ui->first_us) / 1000u;
}

void mp_ui_set_selection_motion(mp_ui *ui, mp_ui_selection_motion motion) {
  uint8_t m = motion == MP_UI_SELECTION_COMETS ? MP_UI_SELECTION_COMETS : MP_UI_SELECTION_PLAIN;
  if (ui && ui->selection_motion != m) {
    ui->selection_motion = m;
    ui->invalidated = true;
  }
}

mp_ui_selection_motion mp_ui_get_selection_motion(const mp_ui *ui) {
  return ui && ui->selection_motion == MP_UI_SELECTION_COMETS ? MP_UI_SELECTION_COMETS : MP_UI_SELECTION_PLAIN;
}

int64_t mp_ui__ambient_frame_us(const mp_ui *ui) {
  uint64_t since = ui->last_input_us ? ui->last_input_us : ui->first_us;
  bool idle = ui->ambient_idle_ms && ui->now_us >= since && ui->now_us - since >= (uint64_t)ui->ambient_idle_ms * 1000u;
  return idle ? 100000 : 33333;
}

float mp_ui_curve_at(mp_ui_curve curve, float t) {
  if (!(t > 0.0f))
    return 0.0f;
  if (t >= 1.0f)
    return 1.0f;
  float u = 1.0f - t;
  switch (curve) {
  case MP_UI_CURVE_EASE_OUT: /* cubic out */
    return 1.0f - u * u * u;
  case MP_UI_CURVE_EASE_IN: /* cubic in */
    return t * t * t;
  case MP_UI_CURVE_EASE_IN_OUT: /* cubic in-out */
    return t < 0.5f ? 4.0f * t * t * t : 1.0f - 4.0f * u * u * u;
  case MP_UI_CURVE_EMPHASIZED: /* quintic out: most of the way early, a long settle */
    return 1.0f - u * u * u * u * u;
  case MP_UI_CURVE_LINEAR:
  default:
    return t;
  }
}

typedef struct tweened {
  float from, to;
  uint64_t start_us; /* when the target changed */
  uint32_t delay_ms, duration_ms;
  uint8_t curve;
} tweened;

static float tween_value(const mp_ui *ui, const tweened *w, bool *done) {
  if (ui->reduced_motion || !w->start_us) {
    *done = true;
    return w->to;
  }
  uint64_t begin = w->start_us + (uint64_t)w->delay_ms * 1000u;
  if (ui->now_us < begin) {
    *done = false;
    return w->from;
  }
  uint64_t t = ui->now_us - begin;
  if (!w->duration_ms || t >= (uint64_t)w->duration_ms * 1000u) {
    *done = true;
    return w->to;
  }
  *done = false;
  float p = mp_ui_curve_at((mp_ui_curve)w->curve, (float)((double)t / (w->duration_ms * 1000.0)));
  return w->from + (w->to - w->from) * p;
}

float mp_ui_tween(mp_ui *ui, const char *key, unsigned index, float target, uint32_t delay_ms, uint32_t duration_ms,
                  mp_ui_curve curve) {
  if (!ui || !ui->declaring)
    return target;
  mp_ui_id id = mp_ui_id_of(ui, key, index);
  bool created, done;
  tweened *w = mp_ui__state_get(ui, mp_ui__hash_bytes(id, "tween", 5), sizeof(*w), &created);
  if (!w)
    return target;
  if (created) {
    *w = (tweened){.from = target, .to = target};
    return target;
  }
  if (w->to != target) {
    float at = tween_value(ui, w, &done);
    w->from = at;
    w->to = target;
    w->start_us = ui->now_us ? ui->now_us : 1;
    w->delay_ms = delay_ms;
    w->duration_ms = duration_ms;
    w->curve = (uint8_t)curve;
  }
  float v = tween_value(ui, w, &done);
  if (!done)
    ui->animating_declare = true;
  return v;
}

float mp_ui_loop(mp_ui *ui, const char *key, unsigned index, uint32_t period_ms) {
  if (!ui || !ui->declaring)
    return 0.0f;
  mp_ui_id id = mp_ui_id_of(ui, key, index);
  bool created;
  uint64_t *start = mp_ui__state_get(ui, mp_ui__hash_bytes(id, "loop", 4), sizeof(uint64_t), &created);
  if (!start)
    return 0.0f;
  if (created || !*start)
    *start = ui->now_us ? ui->now_us : 1;
  if (!period_ms || ui->reduced_motion || ui->animations == MP_UI_ANIMATIONS_OFF) {
    *start = 0; /* standing still: start over when it runs again */
    return 0.0f;
  }
  if (!ui->ambient && ui->ambient_next_us <= ui->now_us)
    ui->ambient_next_us = ui->now_us + (uint64_t)mp_ui__ambient_frame_us(ui);
  ui->ambient = true;
  uint64_t t = ui->now_us > *start ? ui->now_us - *start : 0;
  uint64_t period_us = (uint64_t)period_ms * 1000u;
  return (float)((double)(t % period_us) / (double)period_us);
}
