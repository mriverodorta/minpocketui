/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* The StatusBar through the public API: reserved items keep their widest width at the right, extra items go to their
 * left newest first while they fit, items slide in and out by their width over the out-cubic time, and the bar sleeps
 * when nothing moves. */
#include <minpocket/ui/ui.h>

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);                                         \
      return 1;                                                                                                        \
    }                                                                                                                  \
  } while (0)

static uint32_t pixels[30 * 30];
static const mp_ui_image icon = {.pixels = pixels, .width = 30, .height = 30};

typedef struct model {
  mp_ui_status_item items[5];
  unsigned count;
  int max_width;
  mp_ui_id root;
} model;

static void declare(mp_ui *ui, void *user) {
  model *m = user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
    m->root = mp_ui_last_id(ui);
    mp_ui_status_bar(ui, "tray", m->items, m->count, &(mp_ui_status_bar_props){.max_width = m->max_width});
  }
}

static uint64_t now = 1000000;
static int64_t step(mp_ui *ui, model *m, uint64_t advance_us) {
  now += advance_us;
  return mp_ui_step(ui, declare, m, now);
}
static void settle(mp_ui *ui, model *m) {
  for (int i = 0; i < 60; ++i)
    if (step(ui, m, 33333) == MP_UI_IDLE)
      return;
}
static uint32_t elements(mp_ui *ui) {
  mp_ui_stats stats = {.size = sizeof stats};
  mp_ui_stats_get(ui, &stats);
  return stats.elements;
}
static int slot(mp_ui *ui, model *m, const char *key, mp_ui_rect *out) {
  return mp_ui_element_box(ui, mp_ui_id_child(mp_ui_id_child(m->root, "tray", 0), key, 0), out);
}

int main(void) {
  CHECK(mp_ui_has(MP_UI_FEATURE_STATUS_BAR));
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.width = 960, .height = 600});
  CHECK(ui);
  model m = {.count = 3, .max_width = 900};
  m.items[0] = (mp_ui_status_item){.key = "battery", .text = "7%", .reserve = "100%", .icon = &icon, .reserved = 1,
                                   .visible = 1};
  m.items[1] = (mp_ui_status_item){.key = "wifi", .icon = &icon, .reserved = 1, .visible = 1};
  m.items[2] = (mp_ui_status_item){.key = "clock", .text = "12:34", .reserved = 1, .visible = 1};

  /* First frame: items slide in, so the bar wakes for the next frame. */
  CHECK(step(ui, &m, 0) == 33333);
  settle(ui, &m);
  mp_ui_rect bat, wifi, clock;
  CHECK(slot(ui, &m, "battery", &bat) == 0 && slot(ui, &m, "wifi", &wifi) == 0 && slot(ui, &m, "clock", &clock) == 0);
  /* Right-anchored with 10 px margins; each slot is its content and the 18 px gap on its left, in the caller's order. */
  CHECK(clock.x + clock.w == 950 && clock.y == 10 && clock.h == 30 + 8);
  CHECK(wifi.x + wifi.w == clock.x && wifi.w == 30 + 18 && wifi.h == 30 + 8);
  CHECK(bat.x + bat.w == wifi.x);
  int bat_w = bat.w;

  /* A shorter value keeps the reserved width: nothing moves. */
  m.items[0].text = "100%";
  mp_ui_invalidate(ui);
  step(ui, &m, 33333);
  CHECK(slot(ui, &m, "battery", &bat) == 0 && bat.w == bat_w);

  /* An extra item slides in left of the reserved ones by its own width, out-cubic: fast first, settled at the end. */
  m.items[3] = (mp_ui_status_item){.key = "task", .text = "Copying", .visible = 1};
  m.count = 4;
  mp_ui_invalidate(ui);
  CHECK(step(ui, &m, 33333) == 33333);
  mp_ui_rect task;
  step(ui, &m, 200000);
  CHECK(slot(ui, &m, "task", &task) == 0);
  int early = task.w;
  settle(ui, &m);
  CHECK(slot(ui, &m, "task", &task) == 0 && task.w > early && early > task.w / 2);
  CHECK(task.x + task.w == bat.x);
  CHECK(slot(ui, &m, "battery", &bat) == 0 && bat.w == bat_w); /* reserved items did not move */

  /* A newer extra item goes left of the older ones and is the first to get space; when the row is full the older one waits hidden. */
  m.items[4] = (mp_ui_status_item){.key = "audio", .text = "HDMI", .visible = 1};
  m.count = 5;
  mp_ui_invalidate(ui);
  settle(ui, &m);
  mp_ui_rect audio;
  CHECK(slot(ui, &m, "audio", &audio) == 0 && slot(ui, &m, "task", &task) == 0);
  CHECK(task.x + task.w == bat.x && audio.x + audio.w == task.x); /* newest leftmost, as v1 */
  uint32_t both = elements(ui);
  m.max_width = (clock.x + clock.w) - bat.x + audio.w + 1; /* room for the reserved items and one extra */
  mp_ui_invalidate(ui);
  settle(ui, &m);
  CHECK(slot(ui, &m, "audio", &audio) == 0 && audio.x + audio.w == bat.x);
  /* The older item is no longer declared (its slot, content row, text box and label). Clay keeps a gone element's
   * last box, so count elements instead of asking for its box. */
  CHECK(elements(ui) == both - 4);

  /* Hiding a reserved item slides it out; the others close the gap. */
  m.max_width = 900;
  m.items[1].visible = 0;
  mp_ui_invalidate(ui);
  settle(ui, &m);
  CHECK(slot(ui, &m, "battery", &bat) == 0 && bat.x + bat.w == clock.x);

  /* Nothing moving: the bar sleeps. */
  CHECK(step(ui, &m, 33333) == MP_UI_IDLE);

  /* Glyph items (2.0.0-pre.27): an icon id drawn at the 30 px default, as wide as an image icon of that size. */
  CHECK(mp_ui_has(MP_UI_FEATURE_STATUS_GLYPHS));
  m.items[1].visible = 1;
  m.items[3] = (mp_ui_status_item){.key = "audio", .glyph = MP_UI_ICON_HEADPHONE, .visible = 1};
  m.items[4] = (mp_ui_status_item){.key = "job", .text = "42%", .glyph = MP_UI_ICON_TASK, .visible = 1};
  m.count = 5;
  mp_ui_invalidate(ui);
  settle(ui, &m);
  CHECK(slot(ui, &m, "audio", &audio) == 0 && audio.w == 30 + 18 && audio.h == 30 + 8);
  mp_ui_rect job;
  CHECK(slot(ui, &m, "job", &job) == 0 && job.w > 30 + 18 + 18);
  /* An unknown id draws nothing and takes no room; a caller built before pre.27 (smaller size) has no glyph. */
  m.items[3].glyph = 0xfff0;
  m.items[4].size = (uint32_t)offsetof(mp_ui_status_item, glyph);
  mp_ui_invalidate(ui);
  settle(ui, &m);
  CHECK(slot(ui, &m, "audio", &audio) == 0 && audio.w == 18);
  mp_ui_rect job2;
  CHECK(slot(ui, &m, "job", &job2) == 0 && job2.w == job.w - 30 - 18);
  /* Meters (2.0.0-pre.30): a battery is glyph + 8 wide, Wi-Fi glyph + 2; a meter wins over a glyph; a caller built
   * before pre.30 has none. */
  CHECK(mp_ui_has(MP_UI_FEATURE_STATUS_METERS));
  static mp_ui_status_item meters[2];
  meters[0] = (mp_ui_status_item){.key = "audio", .meter = MP_UI_STATUS_METER_BATTERY, .glyph = MP_UI_ICON_TASK,
                                  .visible = 1, .reserved = 1};
  meters[1] = (mp_ui_status_item){.key = "job", .meter = MP_UI_STATUS_METER_WIFI, .visible = 1, .reserved = 1};
  memcpy(&m.items[3], meters, sizeof meters);
  mp_ui_invalidate(ui);
  settle(ui, &m);
  CHECK(slot(ui, &m, "audio", &audio) == 0 && audio.w == 30 + 8 + 18);
  CHECK(slot(ui, &m, "job", &job2) == 0 && job2.w == 30 + 2 + 18);
  m.items[4].size = (uint32_t)offsetof(mp_ui_status_item, meter);
  mp_ui_invalidate(ui);
  settle(ui, &m);
  CHECK(slot(ui, &m, "job", &job2) == 0 && job2.w == 18);
  mp_ui_destroy(ui);
  puts("status-bar: ok");
  return 0;
}
