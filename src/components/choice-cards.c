/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Choice cards (2.10.0, MP_UI_FEATURE_CHOICE_CARDS): a centred row of 2 to 4 square cards for a choice a screen asks
 * once (proposal 0017). The row is one focusable element that keeps *focused, as the List does; Left/Right move
 * between the enabled cards and stop at the ends; Up/Down are the engine's spatial move. */
#include "components-internal.h"

#include <string.h>

#define MAX_CARDS 4
#define MAX_EDGE 400

static bool enabled(const mp_ui_choice_card *cards, unsigned i) { return !cards[i].disabled; }

/* The nearest enabled card from i by step, i itself excluded; -1 = none (no wrap). */
static int seek(const mp_ui_choice_card *cards, unsigned count, int i, int step) {
  for (i += step; i >= 0 && i < (int)count; i += step)
    if (enabled(cards, (unsigned)i))
      return i;
  return -1;
}

static void card_text(mp_ui *ui, const char *key, const char *text, uint8_t type, uint8_t fg) {
  if (text && *text)
    mp_ui_text(ui, key, text,
               ST(.type = type, .fg = fg, .lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS,
                  .text_align = MP_UI_TEXT_CENTER));
}

bool mp_ui_choice_cards(mp_ui *ui, const char *key, const mp_ui_choice_card *cards, unsigned count, unsigned *focused,
                        const mp_ui_choice_cards_props *props_in) {
  if (!ui || !key || !focused)
    return false;
  mp_ui_choice_cards_props p = {0};
  if (props_in)
    memcpy(&p, props_in, props_in->size && props_in->size < sizeof(p) ? props_in->size : sizeof(p));
  if (!cards)
    count = 0;
  if (count > MAX_CARDS)
    count = MAX_CARDS;
  if (count && *focused >= count)
    *focused = count - 1;
  bool any = false;
  if (count && !enabled(cards, *focused)) {
    int i = seek(cards, count, (int)*focused, 1);
    if (i < 0)
      i = seek(cards, count, (int)*focused, -1);
    if (i >= 0)
      *focused = (unsigned)i;
  }
  for (unsigned i = 0; i < count; ++i)
    any |= enabled(cards, i);

  /* The side: the given one, or the largest square that fits the row's last layout (at most MAX_EDGE). */
  mp_ui_id id = mp_ui_id_of(ui, key, 0);
  int gap = mp_ui_theme_space(ui->theme, MP_UI_SP_10);
  int edge = p.edge;
  if (!edge) {
    mp_ui_rect box;
    int scale = ui->scale > 0 ? ui->scale : 1;
    edge = MAX_EDGE;
    if (count && mp_ui_element_box(ui, id, &box) == 0 && box.w > 0 && box.h > 0) {
      int w = (box.w / scale - gap * (int)(count - 1)) / (int)count, h = box.h / scale;
      edge = w < edge ? w : edge;
      edge = h < edge ? h : edge;
    } else if (count) {
      mp_ui__wake_at(ui, ui->now_us + 1); /* not laid out yet: declare again at the measured size */
    }
    if (edge < 1)
      edge = 1;
  }

  bool accepted = false;
  mp_ui_open(ui, key, 0,
             ST(.dir = MP_UI_DIR_ROW, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .gap = MP_UI_SP_10,
                .align = MP_UI_ALIGN_CENTER, .justify = MP_UI_ALIGN_CENTER, .focus = any ? MP_UI_FOCUSABLE : 0,
                .clip = 1)); /* its box is the room it is given, not the cards' size (the edge is measured from it) */
  bool lit = any && mp_ui_has_focus(ui, id, true);
  if (any) {
    mp_ui_handles(ui, MP_UI_ACT_LEFT, NULL);
    mp_ui_handles(ui, MP_UI_ACT_RIGHT, NULL);
    mp_ui_handles(ui, MP_UI_ACT_ACCEPT, p.accept ? p.accept : "Choose");
    int left = seek(cards, count, (int)*focused, -1), right = seek(cards, count, (int)*focused, 1);
    if (mp_ui_took(ui, MP_UI_ACT_LEFT) && left >= 0)
      *focused = (unsigned)left;
    if (mp_ui_took(ui, MP_UI_ACT_RIGHT) && right >= 0)
      *focused = (unsigned)right;
    if (mp_ui_took(ui, MP_UI_ACT_ACCEPT))
      accepted = true;
  }
  for (unsigned i = 0; i < count; ++i) {
    const mp_ui_choice_card *c = &cards[i];
    bool on = lit && i == *focused;
    uint8_t fg = on ? MP_UI_C_FOCUS_FG : c->disabled ? MP_UI_C_FG_SUBTLE : MP_UI_C_FG;
    uint8_t sub = on ? MP_UI_C_FOCUS_FG : c->disabled ? MP_UI_C_FG_SUBTLE : MP_UI_C_INFO;
    mp_ui_open(ui, "card", i,
               ST(.dir = MP_UI_DIR_COL, .w = MP_UI_PX(edge), .h = MP_UI_PX(edge), .align = MP_UI_ALIGN_CENTER,
                  .justify = MP_UI_ALIGN_CENTER, .gap = MP_UI_SP_3, .p = MP_UI_SP_4,
                  .bg = on ? MP_UI_C_FOCUS_BG : MP_UI_C_SURFACE, .fg = fg, .transition = MP_UI__FOCUS_SPRING));
    const mp_ui_image *image = on && c->image_focused ? c->image_focused : c->image;
    if (image)
      mp_ui_image_element(ui, "picture", image, MP_UI_FIT_CONTAIN, NULL);
    else if (c->icon)
      mp_ui_icon(ui, "picture", c->icon, ST(.w = MP_UI_PX(48), .h = MP_UI_PX(48), .fg = fg, .icon_fit = 1));
    card_text(ui, "title", c->title, MP_UI_T_MD, fg);
    card_text(ui, "line0", c->lines[0], MP_UI_T_SM, sub);
    card_text(ui, "line1", c->lines[1], MP_UI_T_SM, sub);
    card_text(ui, "tag", c->tag, MP_UI_T_SM, fg);
    mp_ui_close(ui);
  }
  mp_ui_close(ui);
  return accepted;
}
