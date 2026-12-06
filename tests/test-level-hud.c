/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* The Hud through the public API: it slides down from the top edge, hides itself after its time, restarts that time
 * on a new value, moves its fill, and leaves focus and actions to the page. */
#include <minpocket/ui/ui.h>

#include <stdio.h>

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);                                         \
      return 1;                                                                                                        \
    }                                                                                                                  \
  } while (0)

typedef struct model {
  bool visible;
  int volume, accepted;
  mp_ui_id button, root;
} model;

static void declare(mp_ui *ui, void *user) {
  model *m = user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG) {
    m->root = mp_ui_last_id(ui);
    MP_UI_ROW(ui, "button", .w = MP_UI_PX(200), .h = MP_UI_PX(40), .focus = MP_UI_FOCUSABLE) {
      m->button = mp_ui_last_id(ui);
      mp_ui_handles(ui, MP_UI_ACT_ACCEPT, "Press");
      if (mp_ui_took(ui, MP_UI_ACT_ACCEPT))
        m->accepted++;
    }
    mp_ui_hud(ui, "volume", &m->visible,
              &(mp_ui_hud_props){.kind = MP_UI_HUD_VOLUME, .value = m->volume, .minimum = 0, .maximum = 100});
  }
}

static uint64_t now = 1000000;
static int64_t step(mp_ui *ui, model *m, uint64_t advance_us) {
  now += advance_us;
  return mp_ui_step(ui, declare, m, now);
}
static int64_t settle(mp_ui *ui, model *m) {
  int64_t due = 0;
  for (int i = 0; i < 40 && due <= 33333; ++i)
    due = step(ui, m, 33333);
  return due;
}
static int box(mp_ui *ui, model *m, const char *what, mp_ui_rect *out) {
  mp_ui_id hud = mp_ui_id_child(m->root, "volume", 0), clip = mp_ui_id_child(hud, "clip", 0);
  mp_ui_id id = clip;
  if (what[0] != 'c')
    id = mp_ui_id_child(clip, "panel", 0);
  if (what[0] == 't' || what[0] == 'f')
    id = mp_ui_id_child(id, "track", 0);
  if (what[0] == 'f')
    id = mp_ui_id_child(id, "fill", 0);
  return mp_ui_element_box(ui, id, out);
}

int main(void) {
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.width = 960, .height = 600});
  CHECK(ui);
  model m = {.volume = 50};
  CHECK(step(ui, &m, 0) == MP_UI_IDLE);
  mp_ui_rect r;
  CHECK(box(ui, &m, "clip", &r) != 0); /* nothing while hidden */

  /* A key press shows it: it slides down over the snappy spring. */
  m.visible = true;
  mp_ui_invalidate(ui);
  uint64_t shown = now + 1000;
  CHECK(step(ui, &m, 1000) == 33333);
  step(ui, &m, 100000);
  CHECK(box(ui, &m, "clip", &r) == 0 && r.h > 0 && r.h < 54);
  CHECK(box(ui, &m, "panel", &r) == 0 && r.h == 54 && r.y < 0); /* pinned to the bottom: moving down */
  int64_t due = settle(ui, &m);
  CHECK(box(ui, &m, "panel", &r) == 0 && r.x == 96 && r.y == 0 && r.w == 380 && r.h == 54);
  CHECK((uint64_t)due + now == shown + 2000000); /* asleep until it hides */
  mp_ui_rect track, fill;
  CHECK(box(ui, &m, "track", &track) == 0 && box(ui, &m, "fill", &fill) == 0);
  CHECK(fill.x == track.x && fill.w >= track.w / 2 - 1 && fill.w <= track.w / 2 + 1);
  CHECK(mp_ui_has_focus(ui, m.button, false));
  mp_ui_input(ui, MP_UI_ACT_ACCEPT, true, now);
  mp_ui_input(ui, MP_UI_ACT_ACCEPT, false, now);
  step(ui, &m, 0);
  CHECK(m.accepted == 1);

  /* A new value restarts the time and moves the fill. */
  step(ui, &m, 1000000);
  m.volume = 100;
  mp_ui_invalidate(ui);
  uint64_t changed = now + 1000;
  step(ui, &m, 1000);
  due = settle(ui, &m);
  CHECK((uint64_t)due + now == changed + 2000000);
  CHECK(box(ui, &m, "fill", &fill) == 0 && fill.w == track.w);
  mp_ui_id panel = mp_ui_id_child(mp_ui_id_child(mp_ui_id_child(m.root, "volume", 0), "clip", 0), "panel", 0);
  mp_ui_rect value, text;
  CHECK(mp_ui_element_box(ui, mp_ui_id_child(panel, "value", 0), &value) == 0);
  CHECK(mp_ui_element_box(ui, mp_ui_id_child(mp_ui_id_child(panel, "value", 0), "text", 0), &text) == 0);
  CHECK(text.x >= value.x && text.x + text.w <= value.x + value.w); /* "100%" fits its place */

  /* At its time it clears visible and slides away; then the engine is idle. */
  step(ui, &m, (uint64_t)due);
  CHECK(!m.visible);
  CHECK(settle(ui, &m) == MP_UI_IDLE); /* slid away: nothing left that moves or waits */
  mp_ui_destroy(ui);
  puts("level hud: slide, timer, value restart, fill and focus passed");
  return 0;
}
