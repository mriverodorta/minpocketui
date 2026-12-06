/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Layer cache (style.cache): the same screen declared with and without cached elements gives the same pixels
 * whenever nothing fades, upright and turned; incremental renders of double-buffered targets always match a full
 * render, also while a cached layer fades; moving a cached element composes it without painting it again; and the
 * layer memory stays within its budget. */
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

#define ST(...) (&(mp_ui_style){.size = sizeof(mp_ui_style), __VA_ARGS__})

typedef struct model {
  bool cache;
  int selected, shift;
  bool overlay;
} model;

static void declare(mp_ui *ui, void *user) {
  const model *m = user;
  uint8_t cache = m->cache ? MP_UI_CACHE_AUTO : MP_UI_CACHE_NONE;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .p = MP_UI_SP_2, .gap = MP_UI_SP_1, .bg = MP_UI_C_BG,
            .fg = MP_UI_C_FG, .type = MP_UI_T_SM) {
    MP_UI_COL(ui, "list", .w = MP_UI_GROW(1), .p = MP_UI_SP_1, .bg = MP_UI_C_SURFACE, .cache = cache) {
      for (int i = 0; i < 4; ++i) {
        bool on = i == m->selected;
        mp_ui_open(ui, "row", (unsigned)i, ST(.w = MP_UI_GROW(1), .p = MP_UI_SP_1, .bg = on ? MP_UI_C_ACCENT : 0,
                                             .fg = on ? MP_UI_C_BG : MP_UI_C_FG));
        mp_ui_text(ui, "label", i & 1 ? "Odd row" : "Even row", NULL);
        mp_ui_close(ui);
      }
    }
    MP_UI_ROW(ui, "track", .w = MP_UI_GROW(1)) {
      mp_ui_open(ui, "shift", 0, ST(.w = MP_UI_PX(m->shift), .h = MP_UI_PX(1)));
      mp_ui_close(ui);
      MP_UI_BOX(ui, "mover", .p = MP_UI_SP_1, .bg = MP_UI_C_ACCENT, .fg = MP_UI_C_BG, .cache = cache) {
        mp_ui_text(ui, "text", "Moves", NULL);
      }
    }
    if (m->overlay) {
      MP_UI_COL(ui, "overlay", .layer = MP_UI_LAYER_MODAL, .bg = MP_UI_C_SCRIM, .presence = MP_UI_PRESENCE_FADE,
                .align = MP_UI_ALIGN_CENTER, .justify = MP_UI_ALIGN_CENTER, .cache = cache) {
        MP_UI_COL(ui, "panel", .p = MP_UI_SP_2, .bg = MP_UI_C_SURFACE, .border = MP_UI_B_2,
                  .border_color = MP_UI_C_FG) {
          mp_ui_text(ui, "title", "Overlay", NULL);
        }
      }
    }
  }
}

typedef struct side {
  mp_ui *ui;
  model m;
  uint32_t *full, *buf[2];
  unsigned age[2];
  int next;
} side;

static int render_side(side *s, int w, int h, int orient) {
  bool turn = orient == MP_UI_ORIENT_90 || orient == MP_UI_ORIENT_270;
  int tw = turn ? h : w, th = turn ? w : h;
  mp_ui_target full = {.size = sizeof(full), .pixels = s->full, .width = tw, .height = th, .orientation = orient};
  if (mp_ui_render(s->ui, &full, NULL, 0) < 0)
    return -1;
  int b = s->next;
  mp_ui_target t = {.size = sizeof(t), .pixels = s->buf[b], .width = tw, .height = th, .age = s->age[b],
                    .orientation = orient};
  int n = mp_ui_render(s->ui, &t, NULL, 0);
  if (n < 0)
    return -1;
  if (n > 0) {
    for (int i = 0; i < 2; ++i)
      if (s->age[i])
        s->age[i]++;
    s->age[b] = 1;
    s->next = 1 - b;
  }
  /* The buffer just rendered (or, without damage, the newest) must equal the full render. */
  int newest = n > 0 ? b : 1 - s->next;
  return s->age[newest] ? memcmp(s->buf[newest], s->full, (size_t)w * h * 4) != 0 : 0;
}

static int run(int w, int h, int orient) {
  side a = {0}, b = {0};
  side *sides[2] = {&a, &b};
  for (int i = 0; i < 2; ++i) {
    side *s = sides[i];
    s->ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = w, .height = h});
    s->full = calloc((size_t)w * h, 4);
    s->buf[0] = calloc((size_t)w * h, 4);
    s->buf[1] = calloc((size_t)w * h, 4);
    CHECK(s->ui && s->full && s->buf[0] && s->buf[1]);
  }
  a.m.cache = true;
  uint64_t now = 1000000;
  /* Script: settle, select rows, open the overlay (fade in), move the mover under it, close it (fade out). */
  int settled = 0, fading_differs = 0;
  uint32_t misses_before_move = 0, hits_before_move = 0;
  for (int step = 0; step < 160; ++step) {
    for (int i = 0; i < 2; ++i) {
      model *m = &sides[i]->m;
      if (step == 20)
        m->selected = 1;
      if (step == 30)
        m->selected = 3;
      if (step == 45)
        m->overlay = true;
      if (step == 90)
        m->shift = 24, mp_ui_invalidate(sides[i]->ui);
      if (step == 110)
        m->overlay = false;
      if (step == 20 || step == 30 || step == 45 || step == 110)
        mp_ui_invalidate(sides[i]->ui);
    }
    if (step == 90) {
      mp_ui_stats st = {.size = sizeof(st)};
      mp_ui_stats_get(a.ui, &st);
      misses_before_move = st.layer_misses, hits_before_move = st.layer_hits;
    }
    int64_t wa = mp_ui_step(a.ui, declare, &a.m, now), wb = mp_ui_step(b.ui, declare, &b.m, now);
    CHECK((wa == MP_UI_IDLE) == (wb == MP_UI_IDLE));
    CHECK(render_side(&a, w, h, orient) == 0); /* incremental == full, cached */
    CHECK(render_side(&b, w, h, orient) == 0);
    if (wa == MP_UI_IDLE) {
      CHECK(memcmp(a.full, b.full, (size_t)w * h * 4) == 0); /* cached == direct when nothing fades */
      settled++;
    } else if (memcmp(a.full, b.full, (size_t)w * h * 4)) {
      fading_differs++; /* group opacity vs per-command opacity while the overlay fades */
    }
    if (step == 90) { /* only the mover moved: its layer is composed as it was kept */
      mp_ui_stats st = {.size = sizeof(st)};
      mp_ui_stats_get(a.ui, &st);
      CHECK(st.layer_misses == misses_before_move);
      CHECK(st.layer_hits > hits_before_move);
    }
    now += 16667;
  }
  CHECK(settled > 100);
  CHECK(fading_differs > 0);
  mp_ui_stats sa = {.size = sizeof(sa)}, sb = {.size = sizeof(sb)};
  CHECK(mp_ui_stats_get(a.ui, &sa) == 0 && mp_ui_stats_get(b.ui, &sb) == 0);
  CHECK(sa.layers >= 2 && sa.layer_bytes > 0 && sa.layer_hits > 0 && sa.layer_misses > 0);
  CHECK(sb.layers == 0 && sb.layer_bytes == 0 && sb.layer_hits == 0 && sb.layer_misses == 0);
  for (int i = 0; i < 2; ++i) {
    mp_ui_destroy(sides[i]->ui);
    free(sides[i]->full), free(sides[i]->buf[0]), free(sides[i]->buf[1]);
  }
  return 0;
}

/* Three cached rows of a 2100x2100 screen need more than the 16 MiB budget: one is painted directly. */
static bool big_cache;
static void declare_big(mp_ui *ui, void *user) {
  (void)user;
  uint8_t cache = big_cache ? MP_UI_CACHE_AUTO : MP_UI_CACHE_NONE;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG) {
    for (unsigned i = 0; i < 3; ++i) {
      mp_ui_open(ui, "band", i, ST(.w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = i == 1 ? MP_UI_C_SURFACE : MP_UI_C_BG,
                                   .cache = cache));
      MP_UI_BOX(ui, "inner", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_ACCENT) { /* a full buffer */
        mp_ui_text(ui, "label", "Band", NULL);
      }
      mp_ui_close(ui);
    }
  }
}

static int budget(void) {
  enum { S = 2100 };
  uint32_t *pa = calloc((size_t)S * S, 4), *pb = calloc((size_t)S * S, 4);
  mp_ui *a = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = S, .height = S});
  mp_ui *b = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = S, .height = S});
  CHECK(pa && pb && a && b);
  for (int step = 0; step < 6; ++step) {
    big_cache = true;
    mp_ui_step(a, declare_big, NULL, 1000 + (uint64_t)step * 20000);
    big_cache = false;
    mp_ui_step(b, declare_big, NULL, 1000 + (uint64_t)step * 20000);
    mp_ui_target ta = {.size = sizeof(ta), .pixels = pa, .width = S, .height = S};
    mp_ui_target tb = {.size = sizeof(tb), .pixels = pb, .width = S, .height = S};
    CHECK(mp_ui_render(a, &ta, NULL, 0) >= 0 && mp_ui_render(b, &tb, NULL, 0) >= 0);
    CHECK(memcmp(pa, pb, (size_t)S * S * 4) == 0);
    mp_ui_stats st = {.size = sizeof(st)};
    mp_ui_stats_get(a, &st);
    CHECK(st.layer_bytes <= 16u << 20);
  }
  mp_ui_stats st = {.size = sizeof(st)};
  mp_ui_stats_get(a, &st);
  CHECK(st.layers == 2);
  mp_ui_destroy(a), mp_ui_destroy(b);
  free(pa), free(pb);
  return 0;
}

int main(void) {
  CHECK(mp_ui_has(MP_UI_FEATURE_LAYER_CACHE));
  CHECK(run(640, 400, MP_UI_ORIENT_0) == 0);
  CHECK(run(640, 400, MP_UI_ORIENT_270) == 0);
  CHECK(run(640, 400, MP_UI_ORIENT_90) == 0);
  CHECK(budget() == 0);
  printf("layers ok\n");
  return 0;
}
