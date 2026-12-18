/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Home (2.0.0-pre.15): Shelf, the default shelf card, NavRail and BackdropArt. */
#include "components-internal.h"

#include <math.h>
#include <string.h>

#define COPY_PROPS(type, dst, src)                                                                                     \
  do {                                                                                                                 \
    memset(&(dst), 0, sizeof(dst));                                                                                    \
    if (src) {                                                                                                         \
      size_t n_ = (src)->size ? ((src)->size < sizeof(dst) ? (src)->size : sizeof(dst)) : sizeof(dst);                 \
      memcpy(&(dst), (src), n_);                                                                                       \
    }                                                                                                                  \
    (dst).size = sizeof(type);                                                                                         \
  } while (0)

/* An opacity 0-1 as style.opacity: 0 there means opaque, so a nearly transparent value is 1. */
static uint8_t style_opacity(float a) {
  long v = lroundf(a * 255.0f);
  return v >= 255 ? 0 : v < 1 ? 1 : (uint8_t)v;
}

/* ---- Shelf ---- */

enum { SHELF_CARD_W = 224, SHELF_CARD_H = 160, SHELF_FOCUS = 108, SHELF_PRELOAD = 2 };

typedef struct shelf_state {
  int offset; /* scroll target in logical pixels (NEAREST keeps it between declarations) */
  int slot;   /* CENTER with wrap: the focused card's place on the endless row (its index modulo count) */
} shelf_state;

static int floor_div(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
static unsigned wrap_index(int k, unsigned count) {
  int m = k % (int)count;
  return (unsigned)(m < 0 ? m + (int)count : m);
}

/* The scroll target: where the row rests for the focused card. */
static int shelf_target(const mp_ui_shelf_props *p, shelf_state *st, unsigned count, unsigned focused, int view_w,
                        int card_w, int stride) {
  int whole = (view_w + stride - card_w) / stride; /* cards wholly in view */
  if (whole < 1)
    whole = 1;
  int content = (int)count * stride - (stride - card_w), most = content - view_w > 0 ? content - view_w : 0;
  int left = (int)focused * stride, at;
  switch (p->scroll) {
  case MP_UI_SHELF_START:
    at = left < most ? left : most;
    break;
  case MP_UI_SHELF_CENTER: /* may be below 0 or past the end: the row is not held at its ends */
    st->offset = (p->wrap ? st->slot * stride : left) - (view_w - card_w) / 2;
    return st->offset;
  case MP_UI_SHELF_NEAREST:
    at = st->offset;
    if (left < at)
      at = left;
    if (left + card_w > at + view_w)
      at = left + card_w - view_w;
    if (at > most)
      at = most;
    break;
  default: /* END: v1 keeps the focused card on the last whole slot, so the row moves on every step past it */
    at = (int)focused >= whole ? ((int)focused - whole + 1) * stride : 0;
    break;
  }
  st->offset = at > 0 ? at : 0;
  return st->offset;
}

static void shelf_cards(mp_ui *ui, const mp_ui_shelf_props *p, unsigned count, unsigned focused, int focused_slot,
                        bool lit, int at, int view_w, int card_w, int card_h, int row_h, int stride,
                        mp_ui_shelf_card_fn cardfn, void *user) {
  int pos = 0; /* where the row's next child starts */
  bool loop = p->scroll == MP_UI_SHELF_CENTER && p->wrap;
  int k0 = floor_div(at, stride);
  if (!loop && k0 < 0)
    k0 = 0;
  for (int k = k0; loop || k < (int)count; ++k) {
    int x = k * stride - at;
    if (x >= view_w)
      break;
    if (x + card_w <= 0)
      continue;
    unsigned i = loop ? wrap_index(k, count) : (unsigned)k;
    float target = lit && i == focused && (!loop || k == focused_slot) ? 1.0f : 0.0f;
    float grow = p->focus_percent > 100 ? mp_ui_animate(ui, "grow", i, target, (mp_ui_spring)p->spring) : 0.0f;
    if (grow < 0)
      grow = 0;
    int growth = (int)lroundf((float)(p->focus_percent - 100) * grow);
    bool here = i == focused && (!loop || k == focused_slot);
    mp_ui_shelf_card card = {sizeof(card), i, here, lit && here, grow,
                             card_w * (100 + growth) / 100, card_h * (100 + growth) / 100};
    if (x > pos) {
      mp_ui_open(ui, "gap", (unsigned)k, ST(.w = MP_UI_PX(x - pos), .h = MP_UI_PX(1)));
      mp_ui_close(ui);
    }
    /* A card cut by the left edge: its slot is the part in view, holding the whole card at its right end. */
    int visible = x < 0 ? card_w + x : card_w;
    mp_ui_open(ui, "slot", (unsigned)k,
               ST(.dir = MP_UI_DIR_ROW, .w = MP_UI_PX(visible), .h = MP_UI_PX(row_h), .clip = x < 0 ? 1 : 0,
                  .justify = MP_UI_ALIGN_END, .align = MP_UI_ALIGN_CENTER));
    mp_ui_open(ui, "place", 0,
               ST(.w = MP_UI_PX(card_w), .h = MP_UI_PX(row_h), .justify = MP_UI_ALIGN_CENTER,
                  .align = MP_UI_ALIGN_CENTER));
    if (cardfn)
      cardfn(ui, &card, user);
    mp_ui_close(ui); /* place */
    mp_ui_close(ui); /* slot */
    pos = x + card_w;
  }
}

bool mp_ui_shelf(mp_ui *ui, const char *key, unsigned count, unsigned *focused, mp_ui_shelf_card_fn card, void *user,
                 const mp_ui_shelf_props *props_in) {
  if (!ui || !focused)
    return false;
  mp_ui_shelf_props p;
  COPY_PROPS(mp_ui_shelf_props, p, props_in);
  int card_w = p.card_width > 0 ? p.card_width : SHELF_CARD_W, card_h = p.card_height > 0 ? p.card_height : SHELF_CARD_H;
  if (!p.focus_percent)
    p.focus_percent = SHELF_FOCUS;
  if (p.focus_percent < 100)
    p.focus_percent = 100;
  if (p.focus_percent > 150)
    p.focus_percent = 150;
  if (!p.spring)
    p.spring = MP_UI_SPRING_SNAPPY;
  unsigned preload = p.preload ? p.preload : SHELF_PRELOAD;
  int gap_px = mp_ui_theme_space(ui->theme, p.gap ? p.gap : MP_UI_SP_6);
  int stride = card_w + gap_px, row_h = card_h * p.focus_percent / 100 + 2;
  int scale = ui->scale > 0 ? ui->scale : 1;
  mp_ui_id id = mp_ui_id_of(ui, key, 0);
  shelf_state *st = mp_ui__state_get(ui, mp_ui__hash_bytes(id, "shelf", 5), sizeof(shelf_state), NULL);
  shelf_state spare = {0};
  if (!st)
    st = &spare;
  mp_ui_rect box;
  int view_w = mp_ui_element_box(ui, id, &box) == 0 ? box.w / scale : 0;
  if (view_w <= 0)
    mp_ui__wake_at(ui, ui->now_us + 1);

  if (!count)
    *focused = 0;
  else if (*focused >= count)
    *focused = count - 1;
  bool accepted = false;
  mp_ui_open(ui, key, 0,
             ST(.dir = MP_UI_DIR_ROW, .w = MP_UI_GROW(1), .h = MP_UI_PX(row_h), .clip = 1,
                .align = MP_UI_ALIGN_CENTER, .focus = MP_UI_FOCUSABLE));
  bool loop = p.scroll == MP_UI_SHELF_CENTER && p.wrap;
  if (count && loop && wrap_index(st->slot, count) != *focused) {
    /* moved from outside: the nearest place of the focused card on the endless row */
    int d = (int)*focused - (int)wrap_index(st->slot, count);
    if (2 * d > (int)count)
      d -= (int)count;
    else if (-2 * d > (int)count)
      d += (int)count;
    st->slot += d;
  }
  if (count) {
    bool wraps = p.wrap && count > 1;
    if (*focused > 0 || wraps)
      mp_ui_handles(ui, MP_UI_ACT_LEFT, NULL);
    if (*focused + 1 < count || wraps)
      mp_ui_handles(ui, MP_UI_ACT_RIGHT, NULL);
    if (p.accept)
      mp_ui_handles(ui, MP_UI_ACT_ACCEPT, p.accept);
    if (mp_ui_took(ui, MP_UI_ACT_LEFT) && (*focused > 0 || wraps)) {
      *focused = *focused > 0 ? *focused - 1 : count - 1;
      --st->slot;
    }
    if (mp_ui_took(ui, MP_UI_ACT_RIGHT) && (*focused + 1 < count || wraps)) {
      *focused = *focused + 1 < count ? *focused + 1 : 0;
      ++st->slot;
    }
    if (!loop)
      st->slot = (int)*focused;
    if (p.accept && mp_ui_took(ui, MP_UI_ACT_ACCEPT))
      accepted = true;
    if (p.actions)
      p.actions(ui, *focused, p.actions_user);
  }
  bool lit = mp_ui_has_focus(ui, id, true);
  unsigned first = 0, shown = 0;
  if (view_w > 0 && count) {
    int target = shelf_target(&p, st, count, *focused, view_w, card_w, stride);
    int at = target;
    if (!ui->reduced_motion)
      at = (int)lroundf(mp_ui_animate(ui, "scroll", 0, (float)target, (mp_ui_spring)p.spring));
    if (at < 0 && p.scroll != MP_UI_SHELF_CENTER)
      at = 0;
    if (loop) {
      int k = floor_div(at, stride);
      if (k * stride + card_w <= at)
        ++k;
      first = wrap_index(k, count);
      for (; k * stride - at < view_w && shown < count; ++k)
        ++shown;
    } else {
      int k = at < 0 ? 0 : at / stride;
      if (k * stride + card_w <= at)
        ++k; /* only its gap is in view */
      first = (unsigned)k;
      for (unsigned i = first; i < count && (int)i * stride - at < view_w; ++i)
        ++shown;
    }
    shelf_cards(ui, &p, count, *focused, st->slot, lit, at, view_w, card_w, card_h, row_h, stride, card, user);
  }
  if (p.view) {
    unsigned lo = first > preload ? first - preload : 0, hi = first + shown + preload;
    if (hi > count)
      hi = count;
    *p.view = (mp_ui_shelf_view){sizeof(mp_ui_shelf_view), first, shown, lo, hi > lo ? hi - lo : 0, card_w * scale,
                                 card_h * scale};
  }
  mp_ui_close(ui); /* shelf */
  return accepted;
}

void mp_ui_shelf_card_view(mp_ui *ui, const mp_ui_shelf_card *card, const mp_ui_shelf_card_props *props_in) {
  if (!ui || !card)
    return;
  mp_ui_shelf_card_props p;
  COPY_PROPS(mp_ui_shelf_card_props, p, props_in);
  bool ring = card->lit && card->grow > 0.5f;
  mp_ui_open_stack(ui, "card", 0,
                   ST(.w = MP_UI_PX(card->width), .h = MP_UI_PX(card->height), .cache = MP_UI_CACHE_AUTO,
                      .border = ring ? MP_UI_B_3 : 0, .border_color = ring ? MP_UI_C_FOCUS : 0));
  if (p.icon) { /* 2.17.0: an icon and a label in place of the picture */
    uint8_t tone = p.icon_tone ? p.icon_tone : MP_UI_C_INFO;
    MP_UI_COL(ui, "iconArea", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_SURFACE, .px = MP_UI_SP_2,
              .align = MP_UI_ALIGN_CENTER, .justify = MP_UI_ALIGN_CENTER, .gap = MP_UI_SP_2) {
      mp_ui_icon(ui, "icon", p.icon, ST(.w = MP_UI_PX(96), .h = MP_UI_PX(96), .fg = tone, .icon_fit = 1));
      if (p.label && *p.label)
        mp_ui_text(ui, "label", p.label,
                   ST(.type = MP_UI_T_SM, .fg = tone, .lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS,
                      .text_align = MP_UI_TEXT_CENTER));
    }
  } else {
    mp_ui_picture(ui, "picture",
                  &(mp_ui_picture_props){.size = sizeof(mp_ui_picture_props), .image = p.image, .handle = p.handle,
                                         .fit = MP_UI_FIT_STRETCH},
                  ST(.w = MP_UI_GROW(1), .h = MP_UI_GROW(1)));
  }
  float shown = 1.0f - card->grow;
  if (p.caption && *p.caption && shown > 0.002f) {
    MP_UI_COL(ui, "captionArea", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .justify = MP_UI_ALIGN_END) {
      MP_UI_BOX(ui, "caption", .w = MP_UI_GROW(1), .px = MP_UI_SP_2, .py = MP_UI_SP_1, .bg = MP_UI_C_GLASS,
                .opacity = style_opacity(shown)) {
        mp_ui_text(ui, "name", p.caption, ST(.type = MP_UI_T_XS, .lines = 2, .overflow = MP_UI_OVERFLOW_ELLIPSIS, .w = MP_UI_GROW(1), .fg = MP_UI_C_FG));
      }
    }
  }
  mp_ui_close(ui); /* card */
}

/* ---- NavRail ---- */

enum { NAV_WIDTH = 60, NAV_OPEN_WIDTH = 288, NAV_ITEM_H = 32, NAV_BAND = 36 };

int mp_ui_nav_rail(mp_ui *ui, const char *key, unsigned *selected, const mp_ui_nav_item *items, unsigned count,
                   const mp_ui_nav_rail_props *props_in) {
  if (!ui || !selected || !items || !count)
    return -1;
  mp_ui_nav_rail_props p;
  COPY_PROPS(mp_ui_nav_rail_props, p, props_in);
  int closed_w = p.width > 0 ? p.width : NAV_WIDTH, open_w = p.open_width > 0 ? p.open_width : NAV_OPEN_WIDTH;
  mp_ui_spring spring = p.spring ? (mp_ui_spring)p.spring : MP_UI_SPRING_SNAPPY;
  if (*selected >= count)
    *selected = count - 1;
  mp_ui_id id = mp_ui_id_of(ui, key, 0);
  bool open = mp_ui_has_focus(ui, id, true);
  int result = -1;
  mp_ui_open(ui, key, 0, ST(.dir = MP_UI_DIR_COL, .h = MP_UI_GROW(1), .focus = MP_UI_FOCUSABLE));
  mp_ui_handles(ui, MP_UI_ACT_UP, NULL); /* also at the ends: focus does not leave the drawer up or down */
  mp_ui_handles(ui, MP_UI_ACT_DOWN, NULL);
  mp_ui_handles(ui, MP_UI_ACT_ACCEPT, "Open");
  mp_ui_handles(ui, MP_UI_ACT_RIGHT, NULL);
  mp_ui_handles(ui, MP_UI_ACT_BACK, "Close");
  if (mp_ui_took(ui, MP_UI_ACT_UP) && *selected > 0)
    --*selected;
  if (mp_ui_took(ui, MP_UI_ACT_DOWN) && *selected + 1 < count)
    ++*selected;
  if (mp_ui_took(ui, MP_UI_ACT_ACCEPT))
    result = (int)*selected;
  if ((mp_ui_took(ui, MP_UI_ACT_RIGHT) || mp_ui_took(ui, MP_UI_ACT_BACK)) && p.content)
    mp_ui_focus(ui, p.content);

  float band = mp_ui_animate(ui, "shortcuts", 0, p.show_shortcuts && !open ? 1.0f : 0.0f, spring);
  float target = open ? (float)open_w : (float)closed_w + (float)NAV_BAND * (p.show_shortcuts ? 1.0f : 0.0f);
  int width = (int)lroundf(mp_ui_animate(ui, "width", 0, target, spring));
  bool drawer = width > closed_w + NAV_BAND; /* opening or open: labels and the panel */
  float labels = open_w > closed_w ? (float)(width - closed_w) / (float)(open_w - closed_w) : 1.0f;
  uint8_t bg = drawer ? MP_UI_C_BG : band > 0.002f ? MP_UI_C_GLASS : 0;
  uint8_t bg_opacity = drawer ? style_opacity(labels) : style_opacity(band);
  const mp_ui_image *logo = drawer && p.logo_open ? p.logo_open : p.logo;
  mp_ui_open_stack(ui, "drawer", 0, ST(.w = MP_UI_PX(width), .h = MP_UI_GROW(1), .clip = 1));
  if (bg) /* the panel behind, faded on its own so the icons stay opaque */
    MP_UI_BOX(ui, "panel", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = bg, .opacity = bg_opacity) {}
  MP_UI_COL(ui, "items", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .pt = MP_UI_SP_6, .gap = MP_UI_SP_4) {
    MP_UI_ROW(ui, "logo", .w = MP_UI_PX(drawer ? width : closed_w), .justify = MP_UI_ALIGN_CENTER) {
      if (logo)
        mp_ui_image_element(ui, "image", logo, MP_UI_FIT_CONTAIN, NULL);
    }
    mp_ui_spacer(ui, "push");
    for (unsigned i = 0; i < count; ++i) {
      bool lit = open && i == *selected;
      mp_ui_open(ui, "item", i,
                 ST(.dir = MP_UI_DIR_ROW, .w = MP_UI_GROW(1), .h = MP_UI_PX(NAV_ITEM_H), .align = MP_UI_ALIGN_CENTER,
                    .bg = lit ? MP_UI_C_FOCUS_BG : 0, .fg = lit ? MP_UI_C_FOCUS_FG : MP_UI_C_ACCENT,
                    .transition = MP_UI__FOCUS_SPRING));
      MP_UI_ROW(ui, "iconBox", .w = MP_UI_PX(closed_w), .justify = MP_UI_ALIGN_CENTER) {
        mp_ui__icon_beside(ui, "icon", items[i].icon, MP_UI_T_SM, 0); /* 2.13.0: the labels' capitals */
      }
      if (items[i].glyph && band > 0.002f)
        mp_ui_icon(ui, "glyph", items[i].glyph, ST(.fg = MP_UI_C_FG, .opacity = style_opacity(band)));
      if (drawer && items[i].label)
        mp_ui_text(ui, "label", items[i].label,
                   ST(.type = MP_UI_T_SM, .lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS, .opacity = style_opacity(labels)));
      mp_ui_close(ui);
    }
    MP_UI_BOX(ui, "end", .h = MP_UI_PX(8)) {}
  }
  mp_ui_close(ui); /* drawer */
  mp_ui_close(ui); /* rail */
  return result;
}

/* ---- BackdropArt ---- */

/* A picture as the state store keeps it (a state slot holds 48 bytes, too few for two mp_ui_image). */
typedef struct art_picture {
  const uint32_t *pixels;
  int width, height, stride;
  uint32_t generation, handle;
  uint8_t opaque;
} art_picture;

typedef struct art_state {
  uint32_t changes; /* counts picture changes; the cross-fade springs to it */
  bool fading;      /* the previous picture is still shown under the current one */
} art_state;

static art_picture art_of(const mp_ui_image *image, uint32_t handle) {
  art_picture a;
  memset(&a, 0, sizeof(a)); /* padding too: pictures are compared with memcmp */
  if (image && image->pixels) {
    a.pixels = image->pixels;
    a.width = image->width;
    a.height = image->height;
    a.stride = image->stride ? image->stride : image->width;
    a.generation = image->generation;
    a.opaque = image->opaque;
  }
  a.handle = handle;
  return a;
}

static void art_draw(mp_ui *ui, const char *key, const mp_ui_backdrop_art_props *p, const art_picture *a,
                     uint8_t opacity) {
  mp_ui_image image = {sizeof(image), a->pixels, a->width, a->height, a->stride, a->generation, a->opaque};
  mp_ui_picture(ui, key,
                &(mp_ui_picture_props){.size = sizeof(mp_ui_picture_props), .image = a->pixels ? &image : NULL,
                                       .handle = a->handle, .fit = p->fit,
                                       .fade = {p->fade[0], p->fade[1], p->fade[2], p->fade[3]}, .mask = p->mask,
                                       .mask_left = p->mask_left, .mask_inset = p->mask_inset},
                ST(.w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .opacity = opacity));
}

void mp_ui_backdrop_art(mp_ui *ui, const char *key, const mp_ui_backdrop_art_props *props_in) {
  if (!ui)
    return;
  mp_ui_backdrop_art_props p;
  COPY_PROPS(mp_ui_backdrop_art_props, p, props_in);
  mp_ui_id id = mp_ui_id_of(ui, key, 0);
  art_picture now = art_of(p.image, p.handle);
  bool created = false;
  art_state *st = mp_ui__state_get(ui, mp_ui__hash_bytes(id, "art", 3), sizeof(art_state), &created);
  art_picture *current = mp_ui__state_get(ui, mp_ui__hash_bytes(id, "art-current", 11), sizeof(art_picture), NULL);
  art_picture *previous = mp_ui__state_get(ui, mp_ui__hash_bytes(id, "art-previous", 12), sizeof(art_picture), NULL);
  mp_ui_open_stack(ui, key, 0, ST(.w = MP_UI_GROW(1), .h = MP_UI_GROW(1)));
  if (!st || !current || !previous) { /* no state: the picture alone */
    art_draw(ui, "picture", &p, &now, 0);
    mp_ui_close(ui);
    return;
  }
  if (created) {
    *current = now;
  } else if (memcmp(current, &now, sizeof(now)) != 0) {
    *previous = *current;
    *current = now;
    st->changes++;
    st->fading = p.spring != 0;
  }
  float mix = 1.0f;
  if (p.spring) { /* declared on every pass, so the first change already has a value to spring from */
    float at = mp_ui_animate(ui, "mix", 0, (float)st->changes, (mp_ui_spring)p.spring);
    if (st->fading)
      mix = at - (float)(st->changes - 1);
  }
  if (mix >= 1.0f)
    st->fading = false;
  if (st->fading) {
    art_draw(ui, "previous", &p, previous, 0);
    art_draw(ui, "picture", &p, current, style_opacity(mix < 0 ? 0 : mix));
  } else {
    art_draw(ui, "picture", &p, current, 0);
  }
  mp_ui_close(ui);
}
