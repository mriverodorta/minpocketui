/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Step dots (2.9.0, MP_UI_FEATURE_STEP_DOTS): where a screen is in a short sequence (steps), or that something is
 * working (busy), as a row of small squares; the current one is a wider bar in the accent colour (proposal 0015).
 * Never focusable, takes no input; the host places it (the footer row left of the legend bar, or centred). */
#include "components-internal.h"

#include <string.h>

enum {
  BUSY_DOTS = 3,
  BUSY_STEP_US = 400000, /* the lit dot moves 1-2-3-1 every 400 ms */
  FRAME_US = 16666,
};

typedef struct dots_state {
  uint8_t init, from, to;
  uint8_t count;
  uint64_t start; /* 0: settled */
} dots_state;

static float ease_out(float t) { return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t); }

static int lerp(int a, int b, float t) { return a + (int)((float)(b - a) * t + (b > a ? 0.5f : -0.5f)); }

/* x of slot `index` when the slots before it are `dot` wide except `wide_at` (`wide` wide). */
static int slot_x(int index, int wide_at, int dot, int wide, int gap) {
  return index * (dot + gap) + (wide_at < index ? wide - dot : 0);
}

void mp_ui_step_dots(mp_ui *ui, const char *key, const mp_ui_step_dots_props *props_in) {
  if (!ui || !key)
    return;
  mp_ui_step_dots_props p = {0};
  if (props_in)
    memcpy(&p, props_in, props_in->size && props_in->size < sizeof(p) ? props_in->size : sizeof(p));
  bool busy = p.mode == MP_UI_STEP_DOTS_BUSY;
  unsigned count = busy ? BUSY_DOTS : p.count;
  if (!count)
    return;
  int dot = mp_ui_theme_space(ui->theme, MP_UI_SP_3);                /* 12 */
  int gap = mp_ui_theme_space(ui->theme, MP_UI_SP_4);                /* 16 */
  int wide = dot + mp_ui_theme_space(ui->theme, MP_UI_SP_1_5);       /* 18 */
  int total = (int)(count - 1) * (dot + gap) + wide;
  uint64_t now = ui->now_us;

  /* Which slot is lit, and for the steps mode how far the slide from the last one has come. */
  int from, to;
  float t = 1.0f;
  if (busy) {
    from = to = ui->reduced_motion ? 1 : (int)((now / BUSY_STEP_US) % BUSY_DOTS);
    if (!ui->reduced_motion)
      mp_ui__wake_at(ui, (now / BUSY_STEP_US + 1) * BUSY_STEP_US);
  } else {
    unsigned current = p.current < count ? p.current : count - 1;
    mp_ui_id id = mp_ui_id_of(ui, key, 0);
    dots_state *st = mp_ui__state_get(ui, mp_ui__hash_bytes(id, "step-dots", 9), sizeof(dots_state), NULL);
    if (!st) {
      from = to = (int)current;
    } else {
      if (!st->init || st->count != count) {
        st->init = 1;
        st->count = (uint8_t)count;
        st->from = st->to = (uint8_t)current;
        st->start = 0;
      } else if (st->to != current) {
        st->from = st->to;
        st->to = (uint8_t)current;
        st->start = ui->reduced_motion ? 0 : now;
      }
      int duration = mp_ui_theme_duration_ms(ui->theme, MP_UI_DUR_BASE) * 1000;
      if (st->start && duration > 0 && !ui->reduced_motion && now < st->start + (uint64_t)duration) {
        t = ease_out((float)(now - st->start) / (float)duration);
        mp_ui__wake_at(ui, now + FRAME_US);
      } else {
        st->start = 0;
        st->from = st->to;
      }
      from = st->from;
      to = st->to;
    }
  }

  /* The slots: every one `dot` wide but the lit one, whose width eases from `dot` to `wide` (and the one it leaves
   * from `wide` to `dot`); the accent bar slides from the old lit slot to the new over them. */
  int h = dot;
  mp_ui_open(ui, key, 0, ST(.w = MP_UI_PX(total), .h = MP_UI_PX(h)));
  {
    int x = 0;
    for (unsigned i = 0; i < count; ++i) {
      int w = dot;
      if ((int)i == to)
        w = from == to ? wide : lerp(dot, wide, t);
      else if ((int)i == from)
        w = lerp(wide, dot, t);
      mp_ui_open(ui, "dot", i,
                 ST(.position = MP_UI_POS_PARENT, .x = (int16_t)x, .y = 0, .w = MP_UI_PX(w), .h = MP_UI_PX(h),
                    .bg = MP_UI_C_TRACK));
      mp_ui_close(ui);
      x += w + gap;
    }
    int bar = lerp(slot_x(from, from, dot, wide, gap), slot_x(to, to, dot, wide, gap), t);
    mp_ui_open(ui, "bar", 0,
               ST(.position = MP_UI_POS_PARENT, .x = (int16_t)bar, .y = 0, .w = MP_UI_PX(wide), .h = MP_UI_PX(h),
                  .bg = MP_UI_C_ACCENT, .z = 1));
    mp_ui_close(ui);
  }
  mp_ui_close(ui);
}
