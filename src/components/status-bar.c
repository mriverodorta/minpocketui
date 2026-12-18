/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* StatusBar: the system tray row at the top right (battery, Wi-Fi, clock and extra items). Reserved items keep their
 * widest width at the right; extra items go to their left, newest first, while they fit. Items slide in and out by
 * their own width with a timed out-cubic ease, clipped, so the row moves by whole pixels and icons never stretch. */
#include "components-internal.h"
#include "status-art.h"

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

static uint8_t item_meter(const mp_ui_status_item *it) {
  if (it->icon || (it->size && it->size < offsetof(mp_ui_status_item, meter_palette) + sizeof it->meter_palette))
    return MP_UI_STATUS_METER_NONE;
  return it->meter <= MP_UI_STATUS_METER_USB ? it->meter : MP_UI_STATUS_METER_NONE;
}

static int meter_w(uint8_t meter, int glyph) {
  return meter == MP_UI_STATUS_METER_BATTERY ? glyph + 8 : meter == MP_UI_STATUS_METER_WIFI || meter == MP_UI_STATUS_METER_USB ? glyph + 2 : 0;
}

/* The Storm icon palette (MinPocket theme 0). */
static const uint32_t storm_palette[13] = {0x24283b, 0x1b1e2e, 0x1f2335, 0x414868, 0x7aa2f7, 0x7dcfff, 0xc0caf5,
                                           0x7badf9, 0x7cb9fb, 0x7cc4fd, 0x6eadd9, 0x5f8cb4, 0x506a8e};

/* One row of art: runs of the same palette index filled at once; index 0 is transparent. */
static void paint_row(mp_ui_painter *p, int x, int y, const uint8_t *ink, int n, const uint32_t *palette,
                      uint32_t alert) {
  for (int i = 0; i < n;) {
    int run = i;
    while (run < n && ink[run] == ink[i])
      ++run;
    if (ink[i] && ink[i] < 13)
      mp_ui_paint_fill(p, x + i, y, run - i, 1, alert ? alert : 0xff000000u | palette[ink[i]]);
    i = run;
  }
}

/* The USB trident on the Wi-Fi art's 24-pixel grid: the same rows (4-20) and two-pixel strokes. Bit x is column x. */
static const uint32_t usb_art[24] = {
    [4] = 0x001800,  [5] = 0x001800,  [6] = 0x007e00,  [7] = 0x007e00,  [8] = 0x001800,  [9] = 0x001800,
    [10] = 0x0018f0, [11] = 0x0f18f0, [12] = 0x0f1860, [13] = 0x061860, [14] = 0x061fe0, [15] = 0x061fc0,
    [16] = 0x07f800, [17] = 0x03f800, [18] = 0x001800, [19] = 0x003c00, [20] = 0x003c00,
};

/* The meter's art at the item's glyph size, as the v1 tray drew it: the battery glyph scaled from 48 px (to the full
 * glyph size at 42, else 6 px less), the Wi-Fi silhouette from 24 px to 6 px less, both nearest-neighbour, 4 px in
 * from the left of the slot and centred on the row. */
static void paint_meter(mp_ui_painter *p, int width, int height, void *user) {
  (void)width;
  const mp_ui_status_item *it = user;
  const uint32_t *palette = it->meter_palette ? it->meter_palette : storm_palette;
  uint8_t row_ink[64];
  if (it->meter == MP_UI_STATUS_METER_BATTERY) {
    if (it->meter_state == MP_UI_STATUS_METER_BLANK)
      return;
    int size = height == 42 ? height : height - 6;
    if (size < 1 || size > 64)
      return;
    const uint8_t *glyph = mp_ui__battery_art[it->meter_level < MP_UI__BATTERY_GLYPHS ? it->meter_level : 3];
    uint32_t alert = it->meter_state == MP_UI_STATUS_METER_ALERT ? mp_ui_paint_color(p, MP_UI_C_DANGER) : 0;
    for (int row = 0; row < size; ++row) {
      const uint8_t *src = glyph + (row * MP_UI__BATTERY_EDGE / size) * MP_UI__BATTERY_EDGE;
      for (int col = 0; col < size; ++col)
        row_ink[col] = src[col * MP_UI__BATTERY_EDGE / size];
      paint_row(p, 4, (height - size) / 2 + row, row_ink, size, palette, alert);
    }
    return;
  }
  if (it->meter == MP_UI_STATUS_METER_USB) {
    int size = height - 6;
    if (size < 1 || size > 64)
      return;
    for (int row = 0; row < size; ++row) {
      uint32_t bits = usb_art[row * 24 / size];
      for (int col = 0; col < size; ++col)
        row_ink[col] = bits >> (col * 24 / size) & 1u ? 5 : 0;
      paint_row(p, 4, (height - size) / 2 + row, row_ink, size, palette, 0);
    }
    return;
  }
  /* Wi-Fi: the silhouette split into the outer (3), middle (2) and inner (1) arcs. */
  static const uint8_t fade[] = {3, 12, 11, 10, 5};
  uint8_t art[MP_UI__WIFI_EDGE * MP_UI__WIFI_EDGE] = {0};
  unsigned level = it->meter_level > 3 ? 3 : it->meter_level, stage = it->meter_stage > 4 ? 4 : it->meter_stage;
  for (unsigned y = 0; y < MP_UI__WIFI_EDGE; ++y)
    for (unsigned x = 0; x < MP_UI__WIFI_EDGE; ++x) {
      if (!(mp_ui__wifi_art[y] >> x & 1u))
        continue;
      unsigned required = y < 9 || x < 3 || x >= 21 ? 3 : y < 14 || (y == 14 && (x <= 5 || x >= 18)) ? 2 : 1;
      uint8_t ink = 3;
      if (it->meter_state == MP_UI_STATUS_METER_NORMAL && required <= level)
        ink = 5;
      else if (it->meter_state == MP_UI_STATUS_METER_JOINING && required <= level)
        ink = required == level ? fade[stage] : 5;
      art[y * MP_UI__WIFI_EDGE + x] = ink;
    }
  if (it->meter_state == MP_UI_STATUS_METER_OFFLINE)
    for (unsigned y = 3; y < 21; ++y) {
      art[y * MP_UI__WIFI_EDGE + 22 - y] = 6;
      art[y * MP_UI__WIFI_EDGE + 23 - y] = 6;
    }
  int size = height - 6;
  if (size < 1 || size > 64)
    return;
  for (int row = 0; row < size; ++row) {
    const uint8_t *src = art + (row * MP_UI__WIFI_EDGE / size) * MP_UI__WIFI_EDGE;
    for (int col = 0; col < size; ++col)
      row_ink[col] = src[col * MP_UI__WIFI_EDGE / size];
    paint_row(p, 4, (height - size) / 2 + row, row_ink, size, palette, 0);
  }
}

/* Changes whenever the meter's picture would: its values and its palette's colours. */
static uint32_t meter_revision(const mp_ui_status_item *it, int glyph) {
  const uint32_t *palette = it->meter_palette ? it->meter_palette : storm_palette;
  uint32_t h = 2166136261u;
  uint32_t v[5] = {it->meter, it->meter_level, it->meter_state, it->meter_stage, (uint32_t)glyph};
  for (unsigned i = 0; i < 18; ++i)
    h = (h ^ (i < 5 ? v[i] : palette[i - 5])) * 16777619u;
  return h;
}

static int item_w(mp_ui *ui, const mp_ui_status_item *it, int gap, bool widest, int glyph) {
  const char *text = widest && it->reserve ? it->reserve : it->text;
  int t = text_w(ui, text);
  int i = it->icon ? it->icon->width : item_meter(it) ? meter_w(item_meter(it), glyph) : item_glyph(it) ? glyph : 0;
  return t + i + (t && i ? gap : 0);
}

static uint8_t tone_color(uint8_t tone) {
  return tone == MP_UI_STATUS_TONE_ALERT ? MP_UI_C_DANGER : tone == MP_UI_STATUS_TONE_SELECTED ? MP_UI_C_ACCENT
                                                                                                : MP_UI_C_FG;
}

static void status_bar_body(mp_ui *ui, const char *key, const mp_ui_status_item *items, unsigned count,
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
    if ((item_glyph(it) || item_meter(it)) && glyph > height)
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
        else if (item_meter(it))
          mp_ui_canvas(ui, "meter",
                       &(mp_ui_canvas_props){.size = sizeof(mp_ui_canvas_props), .paint = paint_meter,
                                             .user = (void *)it, .revision = meter_revision(it, glyph)},
                       ST(.w = MP_UI_PX(meter_w(item_meter(it), glyph)), .h = MP_UI_PX(glyph),
                          .y = (int16_t)((height - glyph) / 2)));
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

/* The tray always draws in built-in Monogram and icons, whatever text face or icon source the engine has (2.1.0,
 * owner rule): its elements are declared with builtin_glyphs set. */
void mp_ui_status_bar(mp_ui *ui, const char *key, const mp_ui_status_item *items, unsigned count,
                      const mp_ui_status_bar_props *props) {
  if (!ui)
    return;
  ui->builtin_glyphs++;
  status_bar_body(ui, key, items, count, props);
  ui->builtin_glyphs--;
}

/* BatteryMeter: the battery art alone, 48 px times a whole scale. 2.14.1+: what it paints is copied into the
 * element's state, so the host's props may be a compound literal (they were read at render before). */
typedef struct battery_paint { /* fits an element state slot (48 bytes): the palette as RGB bytes */
  uint8_t level, state;
  uint8_t rgb[13][3];
} battery_paint;

static void paint_battery(mp_ui_painter *p, int width, int height, void *user) {
  (void)height;
  const battery_paint *b = user;
  if (b->state == MP_UI_STATUS_METER_BLANK)
    return;
  uint32_t palette[13];
  for (int i = 0; i < 13; ++i)
    palette[i] = (uint32_t)b->rgb[i][0] << 16 | (uint32_t)b->rgb[i][1] << 8 | b->rgb[i][2];
  uint32_t alert = b->state == MP_UI_STATUS_METER_ALERT ? mp_ui_paint_color(p, MP_UI_C_DANGER) : 0;
  const uint8_t *glyph = mp_ui__battery_art[b->level < MP_UI__BATTERY_GLYPHS ? b->level : 3];
  uint8_t row_ink[MP_UI__BATTERY_EDGE * 8];
  int size = width < (int)sizeof row_ink ? width : (int)sizeof row_ink;
  for (int row = 0; row < size; ++row) {
    const uint8_t *src = glyph + (row * MP_UI__BATTERY_EDGE / size) * MP_UI__BATTERY_EDGE;
    for (int col = 0; col < size; ++col)
      row_ink[col] = src[col * MP_UI__BATTERY_EDGE / size];
    paint_row(p, 0, row, row_ink, size, palette, alert);
  }
}

void mp_ui_battery_meter(mp_ui *ui, const char *key, const mp_ui_battery_meter_props *props) {
  if (!ui || !props)
    return;
  int scale = props->scale ? props->scale : 1;
  if (scale > 8)
    scale = 8;
  const uint32_t *palette = props->palette ? props->palette : storm_palette;
  uint32_t h = 2166136261u;
  uint32_t v[3] = {props->level, props->state, (uint32_t)scale};
  for (unsigned i = 0; i < 16; ++i)
    h = (h ^ (i < 3 ? v[i] : palette[i - 3])) * 16777619u;
  int edge = MP_UI__BATTERY_EDGE * scale;
  key = key ? key : "battery";
  battery_paint *b = mp_ui__state_get(ui, mp_ui__hash_bytes(mp_ui_id_of(ui, key, 0), "paint", 5), sizeof *b, NULL);
  if (!b)
    return;
  b->level = props->level;
  b->state = props->state;
  for (int i = 0; i < 13; ++i) {
    b->rgb[i][0] = (uint8_t)(palette[i] >> 16);
    b->rgb[i][1] = (uint8_t)(palette[i] >> 8);
    b->rgb[i][2] = (uint8_t)palette[i];
  }
  mp_ui_canvas(ui, key,
               &(mp_ui_canvas_props){.size = sizeof(mp_ui_canvas_props), .paint = paint_battery,
                                     .user = b, .revision = h},
               ST(.w = MP_UI_PX(edge), .h = MP_UI_PX(edge)));
}
