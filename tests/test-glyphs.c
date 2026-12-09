/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Glyph sources (2.1.0, glyphs.h) through the public API, with a fake proportional face whose line box is twice its
 * capital height: setters validate; text is measured, laid out and drawn in the face (advances, kerning inside words,
 * line box, line_rows as twelfths of it, ellipsis, Monogram fallback on the same baseline); a new face redraws;
 * NULL gives back exactly the Monogram pixels; an icon source replaces an icon, and 0 keeps the built-in one. */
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

enum { W = 480, H = 240 };
#define RED 0xffff0000u

static uint8_t ink[256 * 256];
static uint32_t calls[8192];
static unsigned call_count;

/* line box = 2 x cap, baseline = cap + cap / 2; glyphs cap x (4/7 cap), advance 5/7 cap; '~' is missing */
static int fake_metrics(void *user, int cap, mp_ui_face_metrics *out) {
  (void)user;
  out->line_px = 2 * cap;
  out->baseline_px = cap + cap / 2;
  return 0;
}
static int fake_glyph(void *user, uint32_t cp, int cap, mp_ui_glyph *out) {
  (void)user;
  if (call_count < 8192)
    calls[call_count++] = cp;
  if (cp == '~')
    return 0;
  *out = (mp_ui_glyph){.coverage = ink, .stride = 256, .width = cp == ' ' ? 0 : cap * 4 / 7, .height = cap,
                       .left = 0, .top = -cap, .advance = cap * 5 / 7};
  return 1;
}
static int fake_kern(void *user, uint32_t a, uint32_t b, int cap) {
  (void)user;
  return a == 'A' && b == 'V' ? -cap / 7 : 0;
}
static int fake_icon(void *user, mp_ui_icon_id id, int edge, mp_ui_glyph *out) {
  int *mode = user;
  if (!*mode || id != MP_UI_ICON_WIFI)
    return 0;
  *out = (mp_ui_glyph){.coverage = ink, .stride = 256, .width = edge - 2, .height = edge - 2};
  return 1;
}

typedef struct scene {
  const char *text;
  uint8_t lines, line_rows, overflow;
  int width; /* parent width, 0 = fit */
  bool icon;
  bool tray;
} scene;

static void declare(mp_ui *ui, void *user) {
  const scene *s = user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .align = MP_UI_ALIGN_START) {
    MP_UI_COL(ui, "box", .w = s->width ? MP_UI_PX(s->width) : MP_UI_FIT, .h = MP_UI_FIT) {
      mp_ui_text(ui, "t", s->text,
                 &(mp_ui_style){.size = sizeof(mp_ui_style), .type = MP_UI_T_MD, .lines = s->lines,
                                .line_rows = s->line_rows, .overflow = s->overflow, .fg_argb = RED,
                                .w = s->width ? MP_UI_GROW(1) : MP_UI_FIT});
    }
    if (s->icon)
      mp_ui_icon(ui, "i", MP_UI_ICON_WIFI, &(mp_ui_style){.size = sizeof(mp_ui_style), .fg_argb = RED});
  }
  if (s->tray) {
    static const mp_ui_status_item items[2] = {
        {.size = sizeof(mp_ui_status_item), .key = "clock", .text = "12:34 AV", .visible = 1},
        {.size = sizeof(mp_ui_status_item), .key = "wifi", .glyph = MP_UI_ICON_WIFI, .reserved = 1, .visible = 1}};
    mp_ui_status_bar(ui, "tray", items, 2, NULL);
  }
}

typedef struct run {
  mp_ui *ui;
  uint32_t *px;
  mp_ui_target target;
  uint64_t now;
} run;

static int frame(run *r, scene *s, mp_ui_rect *text, mp_ui_rect *icon) {
  mp_ui_rect rects[MP_UI_MAX_DAMAGE_RECTS];
  /* time moves on by 10 s a step, so size transitions settle; the second step reports the settled boxes */
  r->now += 10000000;
  mp_ui_step(r->ui, declare, s, r->now);
  int damage = mp_ui_render(r->ui, &r->target, rects, MP_UI_MAX_DAMAGE_RECTS);
  r->now += 10000000;
  mp_ui_step(r->ui, declare, s, r->now);
  int more = mp_ui_render(r->ui, &r->target, rects, MP_UI_MAX_DAMAGE_RECTS);
  damage = damage > more ? damage : more;
  mp_ui_id root = mp_ui_id_child(0, "root", 0);
  if (text)
    mp_ui_element_box(r->ui, mp_ui_id_child(mp_ui_id_child(root, "box", 0), "t", 0), text);
  if (icon)
    mp_ui_element_box(r->ui, mp_ui_id_child(root, "i", 0), icon);
  return damage;
}

static int open_run(run *r) {
  r->ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = W, .height = H, .scale = 1});
  r->px = calloc((size_t)W * H, sizeof(uint32_t));
  r->target = (mp_ui_target){sizeof(mp_ui_target), r->px, W, H, 0, 1, 0, 0};
  r->now = 0;
  return r->ui && r->px;
}

static void close_run(run *r) {
  mp_ui_destroy(r->ui);
  free(r->px);
}

/* The width of a one-line text in a fresh engine with the given face (NULL = Monogram). */
static int width_of(const mp_ui_text_face *face, const char *text) {
  run r;
  scene s = {.text = text, .lines = 1};
  mp_ui_rect box = {0};
  if (!open_run(&r))
    return -1;
  if (face)
    mp_ui_set_text_face(r.ui, face);
  frame(&r, &s, &box, NULL);
  close_run(&r);
  return box.w;
}

/* 0008 M3: a three-line confirm dialog keeps its body above the buttons with a taller line box. */
static void dialog_declare(mp_ui *ui, void *user) {
  bool *open = user;
  mp_ui_confirm_dialog(ui, "confirm", open, "Restore appearance?",
                       "Restore Appearance defaults, including 3-second video previews. Clock settings stay unchanged.",
                       "Restore");
}
static int dialog_boxes(const mp_ui_text_face *face, mp_ui_rect *panel, mp_ui_rect *text, mp_ui_rect *buttons) {
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 640, .height = 480, .scale = 1});
  uint32_t *px = calloc(640 * 480, sizeof(uint32_t));
  mp_ui_target target = {sizeof(mp_ui_target), px, 640, 480, 0, 1, 0, 0};
  mp_ui_rect rects[MP_UI_MAX_DAMAGE_RECTS];
  CHECK(ui && px);
  if (face)
    CHECK(mp_ui_set_text_face(ui, face) == 0);
  bool open = true;
  for (uint64_t now = 10000000; now <= 40000000; now += 10000000) {
    mp_ui_step(ui, dialog_declare, &open, now);
    mp_ui_render(ui, &target, rects, MP_UI_MAX_DAMAGE_RECTS);
  }
  mp_ui_id p = mp_ui_id_child(mp_ui_id_child(0, "confirm", 0), "panel", 0);
  CHECK(mp_ui_element_box(ui, p, panel) == 0);
  CHECK(mp_ui_element_box(ui, mp_ui_id_child(mp_ui_id_child(p, "body", 0), "text", 0), text) == 0);
  CHECK(mp_ui_element_box(ui, mp_ui_id_child(p, "buttons", 0), buttons) == 0);
  mp_ui_destroy(ui);
  free(px);
  return 0;
}

int main(void) {
  memset(ink, 255, sizeof(ink));
  CHECK(mp_ui_has(MP_UI_FEATURE_TEXT_FACE) && mp_ui_has(MP_UI_FEATURE_ICON_SOURCE));
  mp_ui_text_face face = {.size = sizeof(face), .metrics = fake_metrics, .glyph = fake_glyph, .kern = fake_kern};
  int icon_mode = 1;
  mp_ui_icon_source icons = {.size = sizeof(icons), .user = &icon_mode, .icon = fake_icon};

  run mono, r;
  CHECK(open_run(&mono) && open_run(&r));
  CHECK(mp_ui_set_text_face(NULL, &face) == -1);
  CHECK(mp_ui_set_text_face(r.ui, &(mp_ui_text_face){.glyph = fake_glyph}) == -1); /* metrics missing */
  CHECK(mp_ui_set_icon_source(r.ui, &(mp_ui_icon_source){0}) == -1);
  CHECK(mp_ui_set_text_face(r.ui, NULL) == 0 && mp_ui_set_icon_source(r.ui, NULL) == 0);

  /* Monogram reference: 6 px per code point at scale s, 12-row cell */
  int s = width_of(NULL, "AAAA") / 24;
  CHECK(s >= 1);
  int cap = 7 * s, adv = cap * 5 / 7, line = 2 * cap, baseline = cap + cap / 2;

  /* the face: advances, kerning inside words only, Monogram fallback for a missing glyph */
  CHECK(mp_ui_set_text_face(r.ui, &face) == 0);
  CHECK(width_of(&face, "AAAA") == 4 * adv);
  CHECK(width_of(&face, "AV") == 2 * adv - cap / 7);
  CHECK(width_of(&face, "A V") == 3 * adv);
  CHECK(width_of(&face, "A~") == adv + 6 * s);

  /* line box and drawing: red coverage from the baseline up by cap */
  scene one = {.text = "AV", .lines = 1};
  mp_ui_rect box;
  CHECK(frame(&r, &one, &box, NULL) > 0);
  CHECK(box.h == line);
  CHECK((r.px[(box.y + baseline - cap) * W + box.x + 1] | 0xff000000u) == RED);
  CHECK((r.px[(box.y + baseline - cap - 1) * W + box.x + 1] | 0xff000000u) != RED);
  CHECK((r.px[(box.y + baseline - 1) * W + box.x + 1] | 0xff000000u) == RED);
  CHECK((r.px[(box.y + baseline) * W + box.x + 1] | 0xff000000u) != RED);

  /* line_rows are twelfths of the face's line box: two lines of 6/12 */
  scene two = {.text = "AAAA AAAA", .lines = 2, .line_rows = 6, .width = 4 * adv + adv / 2};
  run f;
  CHECK(open_run(&f) && mp_ui_set_text_face(f.ui, &face) == 0);
  CHECK(frame(&f, &two, &box, NULL) > 0);
  CHECK(box.h == 2 * (6 * line / 12));
  close_run(&f);

  /* ellipsis: a one-line text wider than its parent ends in dots that fit */
  scene cut = {.text = "AAAAAAAAAA", .lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS, .width = 6 * adv};
  CHECK(open_run(&f) && mp_ui_set_text_face(f.ui, &face) == 0);
  call_count = 0;
  CHECK(frame(&f, &cut, &box, NULL) > 0);
  bool dots = false; /* three dots asked in a row (the cut text and its dots are measured and drawn) */
  for (unsigned i = 2; i < call_count; ++i)
    dots |= calls[i] == '.' && calls[i - 1] == '.' && calls[i - 2] == '.';
  CHECK(dots);
  int right = -1; /* the rightmost red pixel of the text's line stays inside the parent */
  for (int y = box.y; y < box.y + line; ++y)
    for (int x = 0; x < W; ++x)
      if ((f.px[y * W + x] | 0xff000000u) == RED && x > right)
        right = x;
  CHECK(right >= box.x && right < box.x + 6 * adv);
  close_run(&f);

  /* a new face (same callbacks) redraws; NULL gives back exactly the Monogram pixels */
  scene both = {.text = "Hello AV world", .lines = 1, .icon = true};
  frame(&r, &both, NULL, NULL);
  CHECK(frame(&r, &both, NULL, NULL) == 0); /* nothing changed */
  CHECK(mp_ui_set_text_face(r.ui, &face) == 0);
  CHECK(frame(&r, &both, NULL, NULL) > 0);
  CHECK(mp_ui_set_text_face(r.ui, NULL) == 0);
  frame(&r, &both, NULL, NULL);
  frame(&mono, &both, NULL, NULL);
  CHECK(memcmp(r.px, mono.px, (size_t)W * H * sizeof(uint32_t)) == 0);

  /* icon source: replaces the icon, centred in its box; 0 keeps the built-in icon */
  mp_ui_rect ib;
  CHECK(mp_ui_set_icon_source(r.ui, &icons) == 0);
  CHECK(frame(&r, &both, NULL, &ib) > 0);
  CHECK(ib.w > 2 && ib.h > 2);
  CHECK((r.px[(ib.y + 1) * W + ib.x + 1] | 0xff000000u) == RED);
  CHECK((r.px[(ib.y + ib.h / 2) * W + ib.x + ib.w / 2] | 0xff000000u) == RED);
  CHECK((r.px[ib.y * W + ib.x] | 0xff000000u) != RED);
  icon_mode = 0;
  CHECK(mp_ui_set_icon_source(r.ui, &icons) == 0);
  frame(&r, &both, NULL, NULL);
  CHECK(memcmp(r.px, mono.px, (size_t)W * H * sizeof(uint32_t)) == 0);

  /* the tray keeps built-in Monogram and icons whatever the face and icon source */
  scene tray = {.text = "", .lines = 1, .tray = true};
  run a, b;
  CHECK(open_run(&a) && open_run(&b));
  icon_mode = 1;
  CHECK(mp_ui_set_text_face(a.ui, &face) == 0 && mp_ui_set_icon_source(a.ui, &icons) == 0);
  frame(&a, &tray, NULL, NULL);
  frame(&b, &tray, NULL, NULL);
  CHECK(memcmp(a.px, b.px, (size_t)W * H * sizeof(uint32_t)) == 0);
  close_run(&a);
  close_run(&b);

  close_run(&r);
  close_run(&mono);

  mp_ui_rect panel, text, buttons;
  CHECK(dialog_boxes(NULL, &panel, &text, &buttons) == 0);
  CHECK(panel.h == 280 && text.y + text.h <= buttons.y);
  CHECK(dialog_boxes(&face, &panel, &text, &buttons) == 0);
  CHECK(panel.h > 280 && text.h >= 3 * 2 * 7 && text.y + text.h <= buttons.y);
  return 0;
}
