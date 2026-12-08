/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* StatusBar: the system tray row at the top right (battery, Wi-Fi, clock and extra items). Reserved items keep their
 * widest width at the right; extra items go to their left, newest first, while they fit. Items slide in and out by
 * their own width with a timed out-cubic ease, clipped, so the row moves by whole pixels and icons never stretch. */
#include "components-internal.h"

#include <stddef.h>
#include <string.h>

enum { BAR_MARGIN = 10, BAR_GAP = 18, BAR_MAX_W = 640, BAR_MS = 800, BAR_ITEMS = 16, FRAME_US = 33333 };

typedef struct item_state {
  uint64_t seen_us;  /* first declaration: newest extra items go first */
  uint64_t start_us; /* start of the current slide */
  float from, to;    /* width share at start_us and at the end */
  bool shown;        /* the current target */
} item_state;

/* Width share 0-1 at now: out-cubic from `from` to `to` over ms. */
static float slide(const item_state *st, uint64_t now_us, uint32_t ms, bool *moving) {
  uint64_t end = st->start_us + (uint64_t)ms * 1000u;
  if (!ms || now_us >= end) {
    *moving = false;
    return st->to;
  }
  float p = (float)(now_us - st->start_us) / (float)((uint64_t)ms * 1000u);
  float q = 1.0f - p;
  *moving = true;
  return st->from + (st->to - st->from) * (1.0f - q * q * q);
}

static int text_w(mp_ui *ui, const char *text) {
  if (!text || !*text)
    return 0;
  /* The ink width (text_px counts the last glyph's ink only): the trailing blank column of the last glyph is not
   * part of the item, so the row ends at the clock's last ink pixel, 10 px from the edge, as the v1 bar did. The
   * laid-out line is one blank column wider; its slot cuts that column off. */
  return mp_ui__text_px(ui, text, MP_UI_T_MD);
}

/* Fields after `visible` exist only when the caller's struct has them (size 0 = a literal built with this header). */
static uint16_t item_glyph(const mp_ui_status_item *it) {
  if (it->icon || (it->size && it->size < offsetof(mp_ui_status_item, glyph) + sizeof it->glyph))
    return 0;
  return mp_ui_icon_size(it->glyph, NULL, NULL) ? 0 : it->glyph;
}

static int item_w(mp_ui *ui, const mp_ui_status_item *it, int gap, bool widest, int glyph) {
  const char *text = widest && it->reserve ? it->reserve : it->text;
  int t = text_w(ui, text), i = it->icon ? it->icon->width : item_glyph(it) ? glyph : 0;
  return t + i + (t && i ? gap : 0);
}

static uint8_t tone_color(uint8_t tone) {
  return tone == MP_UI_STATUS_TONE_ALERT ? MP_UI_C_DANGER : tone == MP_UI_STATUS_TONE_SELECTED ? MP_UI_C_ACCENT
                                                                                                : MP_UI_C_FG;
}

void mp_ui_status_bar(mp_ui *ui, const char *key, const mp_ui_status_item *items, unsigned count,
                      const mp_ui_status_bar_props *props) {
  if (!ui || !ui->declaring)
    return;
  if (count > BAR_ITEMS)
    count = BAR_ITEMS;
  int top = props && props->margin_top ? props->margin_top : BAR_MARGIN;
  int right = props && props->margin_right ? props->margin_right : BAR_MARGIN;
  int gap = props && props->gap ? props->gap : BAR_GAP;
  int max_w = props && props->max_width ? props->max_width : BAR_MAX_W;
  uint32_t ms = props && props->transition_ms ? props->transition_ms : BAR_MS;
  if (props && props->reduced_motion)
    ms = 0;
  int glyph = 30;
  if (props && (!props->size || props->size >= offsetof(mp_ui_status_bar_props, glyph_size) + sizeof(int)) &&
      props->glyph_size > 0)
    glyph = props->glyph_size;
  mp_ui_id id = mp_ui_id_of(ui, key, 0);

  /* States, and which items show: every visible reserved item; then visible extra items, newest first, while the
   * row still fits max_w (the rest wait, hidden, until space frees). */
  item_state *st[BAR_ITEMS] = {0};
  bool want[BAR_ITEMS] = {0};
  int used = 0, height = 0;
  for (unsigned i = 0; i < count; ++i) {
    const mp_ui_status_item *it = &items[i];
    bool created;
    const char *k = it->key ? it->key : "";
    st[i] = mp_ui__state_get(ui, mp_ui__hash_bytes(id, k, strlen(k)), sizeof(item_state), &created);
    if (!st[i])
      return;
    if (created)
      st[i]->seen_us = ui->now_us;
    if (it->icon && it->icon->height > height)
      height = it->icon->height;
    if (item_glyph(it) && glyph > height)
      height = glyph;
    if (it->reserved && it->visible) {
      want[i] = true;
      used += item_w(ui, it, gap, true, glyph) + gap;
    }
  }
  for (;;) {
    int pick = -1;
    for (unsigned i = 0; i < count; ++i)
      if (!items[i].reserved && items[i].visible && !want[i] && (pick < 0 || st[i]->seen_us > st[pick]->seen_us))
        pick = (int)i;
    if (pick < 0)
      break;
    int w = item_w(ui, &items[pick], gap, false, glyph) + gap;
    if (used + w > max_w)
      break;
    want[pick] = true;
    used += w;
  }
  int scale = mp_ui__type_scale(ui, MP_UI_T_MD);
  if (7 * scale > height)
    height = 7 * scale;

  mp_ui_open(ui, key, 0, ST(.w = MP_UI_GROW(1), .h = MP_UI_FIT, .dir = MP_UI_DIR_ROW, .justify = MP_UI_ALIGN_END,
                            .exact = MP_UI_PX_PAD, .pad_px = {0, (uint16_t)right, (uint16_t)top, 0}));
  /* Extra items left of the reserved ones, newest first; reserved items in the caller's order. */
  unsigned order[BAR_ITEMS], n = 0;
  for (unsigned pass = 0; pass < 2; ++pass)
    for (unsigned i = 0; i < count; ++i) {
      if ((items[i].reserved != 0) != (pass == 1))
        continue;
      unsigned at = n++;
      if (pass == 0)
        while (at > 0 && !items[order[at - 1]].reserved && st[order[at - 1]]->seen_us < st[i]->seen_us) {
          order[at] = order[at - 1];
          --at;
        }
      order[at] = i;
    }
  bool any_moving = false;
  for (unsigned o = 0; o < n; ++o) {
    unsigned i = order[o];
    const mp_ui_status_item *it = &items[i];
    item_state *s = st[i];
    if (s->shown != want[i]) {
      bool moving;
      s->from = slide(s, ui->now_us, ms, &moving);
      s->to = want[i] ? 1.0f : 0.0f;
      s->start_us = ui->now_us;
      s->shown = want[i];
    }
    bool moving;
    float share = slide(s, ui->now_us, ms, &moving);
    any_moving |= moving;
    /* Every slot carries the gap on its left, so a slot's width never depends on its neighbours (the leftmost
     * gap is empty, transparent space). */
    int full = item_w(ui, it, gap, it->reserved != 0, glyph) + gap;
    int w = (int)(share * (float)full + 0.5f);
    if (w <= 0)
      continue;
    /* The slot's content keeps its full width and is cut by the slot: it moves in from the right edge. */
    /* The slot is the icon row plus the descender rows of the font (10-11 of the cell), so g and y are not cut. */
    int slot_h = height + 2 * scale;
    MP_UI_ROW(ui, it->key ? it->key : "item", .w = MP_UI_PX(w), .h = MP_UI_PX(slot_h), .clip = 1) {
      MP_UI_ROW(ui, "content", .w = MP_UI_PX(full), .h = MP_UI_PX(slot_h), .justify = MP_UI_ALIGN_END,
                .align = MP_UI_ALIGN_START, .exact = MP_UI_PX_GAP, .gap_px = (uint16_t)gap, .shrink = 1) {
        if (it->text && *it->text) {
          /* Cap ink (rows 3-9 of the Monogram cell) centred on the row. */
          int y = (height - 7 * scale) / 2 - 3 * scale;
          mp_ui_open_stack(ui, "text", 0, ST(.w = MP_UI_PX(text_w(ui, it->text)), .h = MP_UI_PX(height)));
          mp_ui_text(ui, "label", it->text,
                     ST(.type = MP_UI_T_MD, .fg = tone_color(it->tone), .lines = 1, .y = (int16_t)y));
          mp_ui_close(ui);
        }
        if (it->icon)
          mp_ui_image_element(ui, "icon", it->icon, MP_UI_FIT_STRETCH,
                              ST(.w = MP_UI_PX(it->icon->width), .h = MP_UI_PX(it->icon->height)));
        else if (item_glyph(it))
          /* Centred on the row like the text; whole-pixel edges come from icon_fit's coverage alpha. */
          mp_ui_icon(ui, "glyph", item_glyph(it),
                     ST(.w = MP_UI_PX(glyph), .h = MP_UI_PX(glyph), .fg = tone_color(it->tone), .icon_fit = 1,
                        .y = (int16_t)((height - glyph) / 2)));
      }
    }
  }
  if (any_moving)
    mp_ui__wake_at(ui, ui->now_us + FRAME_US);
  mp_ui_close(ui);
}
