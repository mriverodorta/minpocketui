/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Oriented targets: every orientation receives exactly the upright image
 * rotated, for a full render and for incremental renders of double-buffered
 * targets; damage maps through mp_ui_target_rect(); bad sizes are refused and
 * an older, shorter target struct means upright. */
#include <minpocket/ui/ui.h>
#include <stddef.h>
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

enum { W = 320, H = 200, N = W * H };

typedef struct model {
  int selected;
  int value;
} model;

static void declare(mp_ui *ui, void *user) {
  const model *m = user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .p = MP_UI_SP_3, .gap = MP_UI_SP_1,
            .bg = MP_UI_C_BG, .fg = MP_UI_C_FG) {
    mp_ui_text(ui, "title", "Orientation", &(mp_ui_style){.size = sizeof(mp_ui_style), .type = MP_UI_T_LG});
    for (int i = 0; i < 4; ++i) {
      bool on = i == m->selected;
      MP_UI__BLOCK(ui, mp_ui_open(ui, "row", (unsigned)i,
                                  &(mp_ui_style){.size = sizeof(mp_ui_style), .w = MP_UI_GROW(1), .p = MP_UI_SP_1,
                                                 .bg = on ? MP_UI_C_ACCENT : MP_UI_C_SURFACE,
                                                 .fg = on ? MP_UI_C_BG : MP_UI_C_FG})) {
        char text[32];
        snprintf(text, sizeof text, "Row %d value %d", i, i == 2 ? m->value : 0);
        mp_ui_text(ui, "label", text, &(mp_ui_style){.size = sizeof(mp_ui_style), .type = MP_UI_T_XS});
      }
    }
  }
}

/* The upright pixel (x, y) in a buffer of the given orientation. */
static size_t at(int o, int x, int y, int stride) {
  switch (o) {
  case MP_UI_ORIENT_90: return (size_t)x * (size_t)stride + (size_t)(H - 1 - y);
  case MP_UI_ORIENT_180: return (size_t)(H - 1 - y) * (size_t)stride + (size_t)(W - 1 - x);
  case MP_UI_ORIENT_270: return (size_t)(W - 1 - x) * (size_t)stride + (size_t)y;
  default: return (size_t)y * (size_t)stride + (size_t)x;
  }
}

static int same(const uint32_t *upright, const uint32_t *buffer, int o, int stride) {
  for (int y = 0; y < H; ++y)
    for (int x = 0; x < W; ++x)
      if (upright[(size_t)y * W + (size_t)x] != buffer[at(o, x, y, stride)])
        return 0;
  return 1;
}

static mp_ui_target target_of(uint32_t *px, int o, int stride, unsigned age) {
  bool turn = o == MP_UI_ORIENT_90 || o == MP_UI_ORIENT_270;
  return (mp_ui_target){sizeof(mp_ui_target), px, turn ? H : W, turn ? W : H, stride, age, (uint32_t)o, 0};
}

int main(void) {
  CHECK(mp_ui_has(MP_UI_FEATURE_ORIENTED_TARGETS));
  model m = {0, 10};
  /* Upright reference and, per orientation, two buffers (double buffering) with a
   * stride wider than the row so the padding is checked untouched. */
  enum { PAD = 8 };
  static uint32_t upright[N];
  static uint32_t buffers[4][2][(H + PAD) * (W + PAD)];
  const uint32_t canary = 0x12345678u;
  for (int o = 0; o < 4; ++o)
    for (int b = 0; b < 2; ++b)
      for (size_t i = 0; i < sizeof buffers[o][b] / sizeof(uint32_t); ++i)
        buffers[o][b][i] = canary;

  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = W, .height = H});
  CHECK(ui);
  uint64_t now = 0;
  mp_ui_rect rects[MP_UI_MAX_DAMAGE_RECTS];

  /* Frame 1: everything is new; each buffer gets a full render (age 0). */
  mp_ui_step(ui, declare, &m, now);
  mp_ui_target up = {sizeof(mp_ui_target), upright, W, H, W, 0, MP_UI_ORIENT_0, 0};
  CHECK(mp_ui_render(ui, &up, rects, MP_UI_MAX_DAMAGE_RECTS) == 1);
  for (int o = 0; o < 4; ++o) {
    bool turn = o == MP_UI_ORIENT_90 || o == MP_UI_ORIENT_270;
    int stride = (turn ? H : W) + PAD;
    for (int b = 0; b < 2; ++b) {
      mp_ui_target t = target_of(buffers[o][b], o, stride, 0);
      CHECK(mp_ui_render(ui, &t, rects, MP_UI_MAX_DAMAGE_RECTS) == 1);
      CHECK(same(upright, buffers[o][b], o, stride));
      mp_ui_rect whole = mp_ui_target_rect(&t, rects[0]);
      CHECK(whole.x == 0 && whole.y == 0 && whole.w == t.width && whole.h == t.height);
      for (int row = 0; row < t.height; ++row) /* the stride padding is never written */
        for (int x = t.width; x < stride; ++x)
          CHECK(buffers[o][b][(size_t)row * (size_t)stride + (size_t)x] == canary);
    }
  }

  /* Frames 2..9: small changes; buffers alternate (age 2 after the first round), and
   * the area outside the mapped damage must keep the previous content of that buffer. */
  for (int frame = 2; frame < 10; ++frame) {
    m.selected = frame % 4;
    m.value = frame * 7;
    now += 500000;
    mp_ui_invalidate(ui);
    mp_ui_step(ui, declare, &m, now);
    up.age = 1;
    CHECK(mp_ui_render(ui, &up, rects, MP_UI_MAX_DAMAGE_RECTS) > 0);
    int b = frame % 2;
    for (int o = 0; o < 4; ++o) {
      bool turn = o == MP_UI_ORIENT_90 || o == MP_UI_ORIENT_270;
      int stride = (turn ? H : W) + PAD;
      mp_ui_target t = target_of(buffers[o][b], o, stride, 2);
      static uint32_t before[(H + PAD) * (W + PAD)];
      memcpy(before, buffers[o][b], sizeof before);
      int n = mp_ui_render(ui, &t, rects, MP_UI_MAX_DAMAGE_RECTS);
      CHECK(n > 0);
      CHECK(same(upright, buffers[o][b], o, stride));
      /* Only pixels inside the mapped damage changed. */
      for (int y = 0; y < t.height; ++y)
        for (int x = 0; x < t.width; ++x) {
          size_t i = (size_t)y * (size_t)stride + (size_t)x;
          if (buffers[o][b][i] == before[i])
            continue;
          bool inside = false;
          for (int r = 0; r < n && !inside; ++r) {
            mp_ui_rect d = mp_ui_target_rect(&t, rects[r]);
            inside = x >= d.x && x < d.x + d.w && y >= d.y && y < d.y + d.h;
          }
          CHECK(inside);
        }
    }
  }

  /* Rectangle mapping. */
  mp_ui_rect r = {10, 20, 30, 40};
  mp_ui_target t90 = target_of(buffers[1][0], MP_UI_ORIENT_90, H, 1);
  mp_ui_target t180 = target_of(buffers[2][0], MP_UI_ORIENT_180, W, 1);
  mp_ui_target t270 = target_of(buffers[3][0], MP_UI_ORIENT_270, H, 1);
  mp_ui_rect a = mp_ui_target_rect(&t90, r), b = mp_ui_target_rect(&t180, r), c = mp_ui_target_rect(&t270, r);
  CHECK(a.x == H - 60 && a.y == 10 && a.w == 40 && a.h == 30);
  CHECK(b.x == W - 40 && b.y == H - 60 && b.w == 30 && b.h == 40);
  CHECK(c.x == 20 && c.y == W - 40 && c.w == 40 && c.h == 30);
  CHECK(mp_ui_target_rect(NULL, r).w == 0);

  /* Bad targets: unswapped size for a turned orientation, unknown orientation. */
  mp_ui_target bad = {sizeof(mp_ui_target), buffers[1][0], W, H, W, 0, MP_UI_ORIENT_90, 0};
  CHECK(mp_ui_render(ui, &bad, rects, MP_UI_MAX_DAMAGE_RECTS) == -1);
  bad = (mp_ui_target){sizeof(mp_ui_target), buffers[0][0], W, H, W, 0, 7, 0};
  CHECK(mp_ui_render(ui, &bad, rects, MP_UI_MAX_DAMAGE_RECTS) == -1);
  CHECK(mp_ui_target_rect(&bad, r).w == 0);

  /* An older caller's struct ends before orientation: whatever follows it is ignored. */
  unsigned char raw[sizeof(mp_ui_target)];
  memset(raw, 0xff, sizeof raw);
  mp_ui_target older = {offsetof(mp_ui_target, orientation), buffers[0][1], W, H, W, 0, 0, 0};
  memcpy(raw, &older, offsetof(mp_ui_target, orientation));
  CHECK(mp_ui_render(ui, (const mp_ui_target *)(void *)raw, rects, MP_UI_MAX_DAMAGE_RECTS) == 1);
  CHECK(same(upright, buffers[0][1], MP_UI_ORIENT_0, W));

  /* Buffer age counts steps, and steps that change nothing do not use up the damage history: a buffer that missed
   * many idle steps and one change repaints only that change; one that missed more changing steps than the history
   * holds repaints everything. */
  {
    mp_ui_stats st = {.size = sizeof(mp_ui_stats)};
    mp_ui_target late = target_of(buffers[3][0], MP_UI_ORIENT_270, H, 0);
    m.selected = 0;
    now += 500000;
    mp_ui_invalidate(ui);
    mp_ui_step(ui, declare, &m, now);
    CHECK(mp_ui_render(ui, &late, rects, MP_UI_MAX_DAMAGE_RECTS) == 1); /* age 0: whole */
    mp_ui_stats_get(ui, &st);
    uint32_t rendered_at = st.frames;
    for (int i = 0; i < 20; ++i) /* idle steps */
      mp_ui_step(ui, declare, &m, now += 1000);
    m.value = 99;
    mp_ui_invalidate(ui);
    mp_ui_step(ui, declare, &m, now += 1000);
    mp_ui_stats_get(ui, &st);
    late.age = st.frames - rendered_at;
    CHECK(late.age > 20);
    int n = mp_ui_render(ui, &late, rects, MP_UI_MAX_DAMAGE_RECTS);
    CHECK(n > 0);
    uint64_t px = 0;
    for (int i = 0; i < n; ++i)
      px += (uint64_t)rects[i].w * (uint64_t)rects[i].h;
    CHECK(px < (uint64_t)N / 2);
    up.age = 1; /* keep the upright reference current for the comparison */
    rendered_at = st.frames;
    for (int i = 0; i < 12; ++i) { /* more changing steps than the history keeps */
      m.value = 100 + i;
      m.selected = i % 4;
      mp_ui_invalidate(ui);
      mp_ui_step(ui, declare, &m, now += 1000);
      CHECK(mp_ui_render(ui, &up, rects, MP_UI_MAX_DAMAGE_RECTS) >= 0);
    }
    mp_ui_stats_get(ui, &st);
    late.age = st.frames - rendered_at;
    n = mp_ui_render(ui, &late, rects, MP_UI_MAX_DAMAGE_RECTS);
    CHECK(n == 1 && rects[0].w == W && rects[0].h == H);
    CHECK(same(upright, buffers[3][0], MP_UI_ORIENT_270, H));
  }

  mp_ui_destroy(ui);
  printf("orient: ok\n");
  return 0;
}
