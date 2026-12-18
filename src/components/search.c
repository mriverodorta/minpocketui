/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Search (2.7.0, MP_UI_FEATURE_SEARCH): the search input and the expanding media list. The floating keyboard is in
 * keyboard.c. Sizes are logical pixels at 960x720 (proposal 0013, design E2 of MinPocket's game search). */
#include "components-internal.h"
#include "../core/canvas.h"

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

enum {
  INPUT_H = 64,
  INPUT_FRAME = 3,
  INPUT_TEXT_X = 68, /* text start from the box's left */
  CARET_W = 4,
  ROW_H = 100,      /* a row at rest */
  ROW_GROWN = 192,  /* the focused row */
  ART = 84,         /* thumbnail at rest */
  ART_GROWN = 176,  /* focused */
  ART_INSET = 8,
  TITLE_GAP = 16,   /* thumbnail to title */
  TITLE_END = 20,   /* room right of the title */
  INSET = 24,       /* rows from the list's sides */
  RING = 4,         /* focus frame */
  RING_GAP = 2,     /* frame to row */
  SLOT_PAD = RING + RING_GAP,
  STEP = ROW_H + 2 * SLOT_PAD, /* 112: a resting row and the room around it */
  GROWTH = ROW_GROWN - ROW_H,
  LINE_GAP = 6,     /* between the title, the detail and the tags */
  TAG_H = 32,
  MOVE_US = 200000, /* grow and scroll, as the snappy spring */
  FRAME_US = 16666,
  MAX_TITLE = 512,
};

static void px_box(mp_ui *ui, const char *key, unsigned index, int w, int h) {
  mp_ui_open(ui, key, index, ST(.w = MP_UI_PX(w > 0 ? w : 0), .h = MP_UI_PX(h > 0 ? h : 0)));
  mp_ui_close(ui);
}

/* ---- Search input ---- */

void mp_ui_search_input(mp_ui *ui, const char *key, const char *text, const mp_ui_search_input_props *props_in) {
  if (!ui)
    return;
  mp_ui_search_input_props p;
  COPY_PROPS(mp_ui_search_input_props, p, props_in);
  if (!text)
    text = "";
  unsigned digits = p.count_digits ? p.count_digits : 4;
  char zeros[16] = {0};
  for (unsigned i = 0; i < digits && i + 1 < sizeof(zeros); ++i)
    zeros[i] = '0';
  int count_w = mp_ui__text_px(ui, zeros, MP_UI_T_MD);
  mp_ui_id id = mp_ui_id_of(ui, key, 0); /* 2.15.0: the input's own box (this read the gap's before) */
  mp_ui_open(ui, key, 0,
             ST(.dir = MP_UI_DIR_ROW, .w = MP_UI_GROW(1), .h = MP_UI_PX(INPUT_H), .align = MP_UI_ALIGN_CENTER,
                .bg = MP_UI_C_SURFACE_2, .exact = MP_UI_PX_BORDER, .border_px = INPUT_FRAME,
                .border_color = p.active ? MP_UI_C_ACCENT : MP_UI_C_BORDER, .type = MP_UI_T_MD));
  px_box(ui, "lead", 0, 20 - INPUT_FRAME, 1);
  mp_ui_icon(ui, "icon", MP_UI_ICON_SEARCH, ST(.fg = p.active ? MP_UI_C_ACCENT : MP_UI_C_FG_SUBTLE));
  px_box(ui, "gap", 0, INPUT_TEXT_X - 20 - 24, 1);
  /* The text keeps its end in view: a row that clips at its left, its content aligned to the end once it is wider. */
  int room = 0;
  mp_ui_rect box;
  if (mp_ui_element_box(ui, id, &box) == 0)
    room = box.w / (ui->scale > 0 ? ui->scale : 1) - INPUT_TEXT_X - count_w - 20 - 24 - CARET_W;
  else if (text && text[0])
    mp_ui__wake_at(ui, ui->now_us + 1); /* 2.15.0: no layout yet (the first frame): declare again once it has one */
  bool empty = !text[0];
  int text_w = empty ? 0 : mp_ui__text_px(ui, text, MP_UI_T_MD);
  bool overflow = room > 0 && text_w > room;
  /* 2.15.0: shrink, so a text wider than the room never widens the row (and the input), and the next frame sees the
   * same room */
  MP_UI_ROW(ui, "text", .w = MP_UI_GROW(1), .h = MP_UI_PX(INPUT_H - 2 * INPUT_FRAME), .align = MP_UI_ALIGN_CENTER,
            .justify = overflow ? MP_UI_ALIGN_END : MP_UI_ALIGN_START, .clip = 1, .shrink = 1) {
    if (empty && p.placeholder && !p.active)
      mp_ui_text(ui, "placeholder", p.placeholder, ST(.fg = MP_UI_C_FG_SUBTLE, .lines = 1));
    else if (!empty)
      /* 2.15.0: wider than the room it keeps its own width, so the row's end alignment and clip show its end */
      mp_ui_text(ui, "value", text,
                 overflow ? ST(.w = MP_UI_PX(text_w), .fg = MP_UI_C_FG, .lines = 1)
                          : ST(.fg = MP_UI_C_FG, .lines = 1, .shrink = 1));
    if (p.active) {
      px_box(ui, "caret-gap", 0, 2, 1);
      mp_ui_open(ui, "caret", 0, ST(.w = MP_UI_PX(CARET_W), .h = MP_UI_PX(INPUT_H - 28), .bg = MP_UI_C_ACCENT));
      mp_ui_close(ui);
    }
  }
  px_box(ui, "count-gap", 0, 24, 1);
  MP_UI_ROW(ui, "count-box", .w = MP_UI_PX(count_w), .justify = MP_UI_ALIGN_END) {
    if (p.count >= 0) {
      char number[16];
      unsigned n = (unsigned)p.count, i = sizeof(number) - 1;
      number[i] = 0;
      do {
        number[--i] = (char)('0' + n % 10);
        n /= 10;
      } while (n && i);
      mp_ui_text(ui, "count", number + i, ST(.fg = MP_UI_C_FG_SUBTLE, .lines = 1));
    }
  }
  px_box(ui, "trail", 0, 20 - INPUT_FRAME, 1);
  mp_ui_close(ui);
}

/* ---- Media list ---- */

typedef struct media_state {
  uint64_t start;                  /* of the move; 0 = settled */
  unsigned cur, prev;              /* the focused row and the one before it */
  unsigned count;                  /* count at the last declaration: a new count snaps instead of moving */
  float cur_from, cur_to, prev_from; /* growth: the focused row's from and to, the previous row's from (to 0) */
  int scroll_from, scroll_to;
  bool init, lit;
} media_state;
_Static_assert(sizeof(media_state) <= 48, "media list state must fit a state entry");

static float ease_out(float t) { return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t); }

/* UTF-8 length of the code point at s. */
static unsigned point(const char *s) {
  unsigned n = 1;
  while (s[n] && ((unsigned char)s[n] & 0xc0) == 0x80)
    ++n;
  return n;
}

static int span_px(const mp_ui *ui, const char *s, unsigned from, unsigned to) {
  char piece[MAX_TITLE + 4];
  unsigned n = to - from < MAX_TITLE ? to - from : MAX_TITLE;
  memcpy(piece, s + from, n);
  piece[n] = 0;
  return mp_ui__text_px(ui, piece, MP_UI_T_MD);
}

/* A title in at most two lines of width w: whole words where they fit, the second line cut with "..." when the
 * rest does not fit. Lines are byte ranges of title; *ellipsis when the second is cut. Returns the line count. */
static unsigned wrap_title(const mp_ui *ui, const char *title, int w, unsigned start[2], unsigned end[2],
                           bool *ellipsis) {
  unsigned n = (unsigned)strlen(title);
  if (n > MAX_TITLE)
    n = MAX_TITLE;
  *ellipsis = false;
  while (n && title[n - 1] == ' ')
    --n;
  unsigned s = 0;
  while (s < n && title[s] == ' ')
    ++s;
  start[0] = s;
  if (span_px(ui, title, s, n) <= w) {
    end[0] = n;
    return 1;
  }
  /* First line: up to the last space that fits, or as many characters as fit. */
  unsigned fit = s, last_space = 0;
  for (unsigned i = s; i < n; i += point(title + i)) {
    unsigned next = i + point(title + i);
    if (span_px(ui, title, s, next) > w)
      break;
    fit = next;
    if (title[i] == ' ')
      last_space = i;
  }
  if (fit == s)
    fit = s + point(title + s);
  unsigned cut = fit < n && title[fit] != ' ' && last_space > s ? last_space : fit;
  end[0] = cut;
  while (end[0] > s && title[end[0] - 1] == ' ')
    --end[0];
  unsigned t = cut;
  while (t < n && title[t] == ' ')
    ++t;
  start[1] = t;
  if (span_px(ui, title, t, n) <= w) {
    end[1] = n;
    return t < n ? 2 : 1;
  }
  int dots = mp_ui__text_px(ui, "...", MP_UI_T_MD) + MP_UI__GLYPH_ADVANCE;
  unsigned e = t;
  for (unsigned i = t; i < n; i += point(title + i)) {
    unsigned next = i + point(title + i);
    if (span_px(ui, title, t, next) + dots > w)
      break;
    e = next;
  }
  while (e > t && title[e - 1] == ' ')
    --e;
  end[1] = e;
  *ellipsis = true;
  return 2;
}

/* A text line: bytes [a, b) of s, "..." after it when cut, its matches drawn when shown. */
typedef struct text_line {
  const char *s;
  unsigned a, b;
  bool dots, matches;
} text_line;

/* Bytes [from, n) of s on one line of width w: trimmed, cut with "..." when too long. */
static text_line fit_line(const mp_ui *ui, const char *s, unsigned from, unsigned n, int w, bool matches) {
  text_line l = {.s = s, .matches = matches};
  if (n > MAX_TITLE)
    n = MAX_TITLE;
  while (from < n && s[from] == ' ')
    ++from;
  while (n > from && s[n - 1] == ' ')
    --n;
  l.a = from;
  l.b = n;
  if (span_px(ui, s, from, n) <= w)
    return l;
  int dots = mp_ui__text_px(ui, "...", MP_UI_T_MD) + MP_UI__GLYPH_ADVANCE;
  unsigned e = from;
  for (unsigned i = from; i < n; i += point(s + i)) {
    unsigned next = i + point(s + i);
    if (span_px(ui, s, from, next) + dots > w)
      break;
    e = next;
  }
  while (e > from && s[e - 1] == ' ')
    --e;
  l.b = e;
  l.dots = true;
  return l;
}

/* One title line, its matched characters in the accent colour when shown. */
static void title_line(mp_ui *ui, unsigned line, const text_line *l, const mp_ui_media_row *r, bool show) {
  const char *title = l->s;
  unsigned from = l->a, to = l->b;
  bool ellipsis = l->dots;
  show = show && l->matches;
  char piece[MAX_TITLE + 4];
  mp_ui_open(ui, "line", line, ST(.dir = MP_UI_DIR_ROW, .h = MP_UI_PX(MP_UI__GLYPH_HEIGHT * mp_ui__type_scale(ui, MP_UI_T_MD) /
                                      (ui->scale > 0 ? ui->scale : 1))));
  {
    unsigned at = from, k = 0;
    int blank = mp_ui__type_scale(ui, MP_UI_T_MD) / (ui->scale > 0 ? ui->scale : 1);
    while (at < to) {
      unsigned stop = to;
      bool lit = false;
      if (show && r->matches) {
        for (unsigned m = 0; m < r->match_count; ++m) {
          unsigned a = r->matches[m][0], b = r->matches[m][1];
          if (b <= at || a >= b)
            continue;
          if (a <= at) {
            lit = true;
            stop = b < to ? b : to;
          } else if (a < stop) {
            stop = a;
          }
          break;
        }
      }
      unsigned n = stop - at;
      memcpy(piece, title + at, n);
      piece[n] = 0;
      /* A text box ends at its last glyph's ink: the blank column after it keeps the pieces on the font's grid. */
      bool joined = stop < to || ellipsis;
      mp_ui_open(ui, "piece", k,
                 ST(.dir = MP_UI_DIR_ROW, .exact = joined ? MP_UI_PX_PAD : 0, .pad_px = {0, (uint16_t)(joined ? blank : 0), 0, 0}));
      mp_ui_text(ui, "text", piece, ST(.lines = 1, .fg = lit ? MP_UI_C_ACCENT : MP_UI_C_FG));
      mp_ui_close(ui);
      at = stop;
      if (++k > 64)
        break;
    }
    if (ellipsis)
      mp_ui_text(ui, "dots", "...", ST(.lines = 1, .fg = MP_UI_C_FG));
  }
  mp_ui_close(ui);
}

/* The row's tags as chips on the surface colour, left to right. */
static void tag_chips(mp_ui *ui, const mp_ui_media_row *r) {
  MP_UI_ROW(ui, "tags", .gap = MP_UI_SP_2_5, .type = MP_UI_T_SM) {
    for (unsigned i = 0; i < r->tag_count; ++i) {
      const mp_ui_media_tag *t = &r->tags[i];
      uint8_t ink = t->color ? t->color : MP_UI_C_FG;
      mp_ui_open(ui, "tag", i,
                 ST(.dir = MP_UI_DIR_ROW, .h = MP_UI_PX(TAG_H), .px = MP_UI_SP_2_5, .gap = MP_UI_SP_1_5,
                    .align = MP_UI_ALIGN_CENTER, .bg = MP_UI_C_SURFACE, .fg = ink));
      if (t->icon)
        mp_ui__icon_beside(ui, "icon", t->icon, MP_UI_T_SM, ink); /* 2.13.0: the label's capitals */
      mp_ui_text(ui, "label", t->label ? t->label : "", ST(.lines = 1));
      mp_ui_close(ui);
    }
  }
}

/* One row as a slot of the list: the box is the part of the slot in view (vis_h high, the slot's top off pixels above
 * it), clipped, and every layer of the row floats in it at its place. Floating layers keep only their own parent's
 * clip, so the slot is the one clip that cuts a row at the list's edges. */
static void media_row(mp_ui *ui, unsigned index, int off, int vis_h, int slot_w, float f, bool ring,
                      const mp_ui_media_list_props *p, mp_ui_media_row_fn rowfn, void *user) {
  mp_ui_media_row r;
  memset(&r, 0, sizeof(r));
  r.size = sizeof(r);
  if (rowfn)
    rowfn(ui, index, &r, user);
  int h = ROW_H + (int)(GROWTH * f + 0.5f), art = ART + (int)((ART_GROWN - ART) * f + 0.5f);
  int rw = slot_w - 2 * SLOT_PAD;
  int tw = rw - (ART_INSET + ART_GROWN + TITLE_GAP) - TITLE_END; /* the same at both sizes: no reflow */
  int16_t rx = SLOT_PAD, ry = (int16_t)(SLOT_PAD - off);
  mp_ui_open_stack(ui, "slot", index, ST(.w = MP_UI_PX(slot_w), .h = MP_UI_PX(vis_h), .clip = 1));
  px_box(ui, "room", 0, slot_w, vis_h);
  mp_ui_open(ui, "bg", 0, ST(.w = MP_UI_PX(rw), .h = MP_UI_PX(h), .x = rx, .y = ry, .bg = MP_UI_C_SURFACE_2));
  mp_ui_close(ui);
  if (r.backdrop) {
    int bx = rw / 2;
    mp_ui_picture_props pic = {.size = sizeof(pic), .image = r.backdrop, .fit = MP_UI_FIT_COVER,
                               .fade = {(uint8_t)(rw * 30 / (rw - bx)), 0, 0, 0}};
    mp_ui_picture(ui, "backdrop", &pic,
                  ST(.w = MP_UI_PX(rw - bx), .h = MP_UI_PX(h), .x = (int16_t)(rx + bx), .y = ry,
                     .opacity = (uint8_t)(255.0f * (0.42f + 0.23f * f))));
  }
  MP_UI_ROW(ui, "content", .w = MP_UI_PX(rw), .h = MP_UI_PX(h), .x = rx, .y = ry, .clip = 1, .exact = MP_UI_PX_PAD,
            .pad_px = {ART_INSET, 0, 0, 0}) {
    mp_ui_open(ui, "art", 0, ST(.dir = MP_UI_DIR_COL, .w = MP_UI_PX(art), .h = MP_UI_PX(art + ART_INSET)));
    px_box(ui, "inset", 0, art, ART_INSET);
    if (r.thumb) {
      mp_ui_image_element(ui, "thumb", r.thumb, MP_UI_FIT_CONTAIN, ST(.w = MP_UI_PX(art), .h = MP_UI_PX(art)));
    } else {
      MP_UI_ROW(ui, "placeholder", .w = MP_UI_PX(art), .h = MP_UI_PX(art), .bg = MP_UI_C_INPUT,
                .justify = MP_UI_ALIGN_CENTER, .align = MP_UI_ALIGN_CENTER) {
        mp_ui_icon(ui, "icon", p->placeholder_icon ? p->placeholder_icon : MP_UI_ICON_CARTRIDGE,
                   ST(.fg = MP_UI_C_BORDER_STRONG));
      }
    }
    mp_ui_close(ui); /* art */
    px_box(ui, "gap", 0, TITLE_GAP, 1);
    const char *title = r.title ? r.title : "";
    int line_h = MP_UI__GLYPH_HEIGHT * mp_ui__type_scale(ui, MP_UI_T_MD) / (ui->scale > 0 ? ui->scale : 1);
    int small_h = MP_UI__GLYPH_HEIGHT * mp_ui__type_scale(ui, MP_UI_T_SM) / (ui->scale > 0 ? ui->scale : 1);
    bool more = f > 0.45f;
    bool detail = r.detail && *r.detail, tags = r.tags && r.tag_count, brief = (r.brief && *r.brief) || tags;
    /* Collapsed: the title on one line. Focused: the heading's two lines as given, or the title wrapped. */
    /* The collapsed lines use the room beside the current thumbnail; the heading keeps the focused width. */
    int now_w = rw - (ART_INSET + art + TITLE_GAP) - TITLE_END;
    text_line rest = fit_line(ui, title, 0, (unsigned)strlen(title), now_w, true), lines[2];
    unsigned count = 0;
    if (r.heading) {
      const char *nl = strchr(r.heading, '\n');
      unsigned n = (unsigned)strlen(r.heading), cut = nl ? (unsigned)(nl - r.heading) : n;
      lines[count++] = fit_line(ui, r.heading, 0, cut, tw, false);
      if (nl) {
        lines[count] = fit_line(ui, r.heading, cut + 1, n, tw, false);
        if (lines[count].b > lines[count].a)
          ++count;
      }
    } else {
      unsigned start[2], end[2];
      bool ellipsis;
      count = wrap_title(ui, title, tw, start, end, &ellipsis);
      for (unsigned i = 0; i < count; ++i)
        lines[i] = (text_line){title, start[i], end[i], ellipsis && i == count - 1, true};
    }
    int second = small_h > TAG_H || !tags ? small_h : TAG_H;
    int block = line_h + (brief ? LINE_GAP + second : 0);
    int grown = (int)count * line_h + (detail ? LINE_GAP + small_h : 0) + (tags ? LINE_GAP + TAG_H : 0);
    int rest_top = (ROW_H - block) / 2, grown_top = (ROW_GROWN - grown) / 2;
    int top = rest_top + (int)((grown_top - rest_top) * f + (grown_top >= rest_top ? 0.5f : -0.5f));
    MP_UI_COL(ui, "text", .w = MP_UI_PX(now_w), .h = MP_UI_PX(h), .type = MP_UI_T_MD) {
      px_box(ui, "top", 0, 1, top);
      if (!more) {
        title_line(ui, 0, &rest, &r, p->show_matches);
        if (brief) {
          px_box(ui, "brief-gap", 0, 1, LINE_GAP);
          MP_UI_ROW(ui, "brief-row", .w = MP_UI_PX(now_w), .h = MP_UI_PX(second), .align = MP_UI_ALIGN_CENTER,
                    .gap = MP_UI_SP_2_5, .type = MP_UI_T_SM) {
            mp_ui_text(ui, "brief", r.brief ? r.brief : "",
                       ST(.w = MP_UI_GROW(1), .fg = MP_UI_C_FG_SUBTLE, .lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
            if (tags)
              tag_chips(ui, &r);
          }
        }
      }
      for (unsigned i = 0; more && i < count; ++i)
        title_line(ui, i, &lines[i], &r, p->show_matches);
      if (more && detail) {
        px_box(ui, "detail-gap", 0, 1, LINE_GAP);
        mp_ui_text(ui, "detail", r.detail,
                   ST(.type = MP_UI_T_SM, .fg = MP_UI_C_FG_SUBTLE, .lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
      }
      if (more && tags) {
        /* The tags in the bottom right corner, as far from the bottom as on the collapsed row; the heading and the
         * detail keep their place (centred as if the tags were a line under them). */
        int bottom = ROW_H - (rest_top + block) + (second - TAG_H) / 2;
        mp_ui_open(ui, "tags-gap", 0, ST(.w = MP_UI_GROW(1), .h = MP_UI_GROW(1)));
        mp_ui_close(ui);
        MP_UI_ROW(ui, "tags-row", .w = MP_UI_PX(now_w), .h = MP_UI_PX(TAG_H), .justify = MP_UI_ALIGN_END) {
          tag_chips(ui, &r);
        }
        px_box(ui, "tags-bottom", 0, 1, bottom);
      }
    }
  }
  if (ring) {
    mp_ui_open(ui, "ring", 0,
               ST(.w = MP_UI_PX(slot_w), .h = MP_UI_PX(h + 2 * SLOT_PAD), .y = (int16_t)-off, .x = 0,
                  .exact = MP_UI_PX_BORDER, .border_px = RING, .border_color = MP_UI_C_ACCENT));
    mp_ui_close(ui);
  }
  mp_ui_close(ui); /* slot */
}

bool mp_ui_media_list(mp_ui *ui, const char *key, unsigned count, unsigned *focused, mp_ui_media_row_fn row,
                      void *user, const mp_ui_media_list_props *props_in) {
  if (!ui || !focused)
    return false;
  mp_ui_media_list_props p;
  COPY_PROPS(mp_ui_media_list_props, p, props_in);
  mp_ui_id id = mp_ui_id_of(ui, key, 0);
  media_state *st = mp_ui__state_get(ui, mp_ui__hash_bytes(id, "media", 5), sizeof(media_state), NULL);
  media_state spare = {0};
  if (!st)
    st = &spare;
  int scale = ui->scale > 0 ? ui->scale : 1;
  mp_ui_rect box;
  bool measured = mp_ui_element_box(ui, id, &box) == 0 && box.h > 0;
  int view_w = measured ? box.w / scale : ui->width / scale, view_h = measured ? box.h / scale : 0;
  if (!measured)
    mp_ui__wake_at(ui, ui->now_us + 1); /* lay out once to know the room, then declare the rows */
  if (!count)
    *focused = 0;
  else if (*focused >= count)
    *focused = count - 1;
  unsigned before = *focused;
  bool lit = mp_ui_has_focus(ui, id, true);
  bool accepted = false;
  unsigned page = view_h > STEP ? (unsigned)(view_h / STEP) : 1;

  mp_ui_open_stack(ui, key, 0,
                   ST(.w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .clip = 1, .focus = MP_UI_FOCUSABLE));
  if (count) {
    mp_ui_handles(ui, MP_UI_ACT_UP, NULL);
    mp_ui_handles(ui, MP_UI_ACT_DOWN, NULL);
    mp_ui_action page_prev = p.pages == MP_UI_LIST_PAGES_TRIGGERS ? MP_UI_ACT_L2 : MP_UI_ACT_PAGE_PREV;
    mp_ui_action page_next = p.pages == MP_UI_LIST_PAGES_TRIGGERS ? MP_UI_ACT_R2 : MP_UI_ACT_PAGE_NEXT;
    if (p.pages) {
      mp_ui_handles(ui, page_prev, NULL);
      mp_ui_handles(ui, page_next, NULL);
    }
    if (p.accept)
      mp_ui_handles(ui, MP_UI_ACT_ACCEPT, p.accept);
    if (mp_ui_took(ui, MP_UI_ACT_UP))
      *focused = *focused > 0 ? *focused - 1 : count - 1;
    if (mp_ui_took(ui, MP_UI_ACT_DOWN))
      *focused = *focused + 1 < count ? *focused + 1 : 0;
    if (p.pages && mp_ui_took(ui, page_prev))
      *focused = *focused > page ? *focused - page : 0;
    if (p.pages && mp_ui_took(ui, page_next))
      *focused = *focused + page < count ? *focused + page : count - 1;
    if (p.accept && mp_ui_took(ui, MP_UI_ACT_ACCEPT))
      accepted = true;
    if (p.actions)
      p.actions(ui, *focused, p.actions_user);
  }
  (void)before;

  /* The move: while the list has focus the focused row grows and the one before shrinks; the view eases to keep the
   * focused row second from the top (the row above it in view), as far as the end allows. */
  uint64_t now = ui->now_us;
  float t = 1.0f;
  if (st->start && !ui->reduced_motion && now < st->start + MOVE_US)
    t = ease_out((float)(now - st->start) / (float)MOVE_US);
  float cur_f = st->cur_from + (st->cur_to - st->cur_from) * t;
  float prev_f = st->prev_from * (1.0f - t);
  int scroll = st->scroll_from + (int)((float)(st->scroll_to - st->scroll_from) * t + 0.5f);
  bool snap = !st->init || st->count != count;
  if (snap || st->cur != *focused || st->lit != lit) {
    if (snap) {
      st->prev = *focused;
      st->prev_from = 0;
      st->cur_from = lit ? 1.0f : 0.0f;
    } else if (st->cur != *focused) {
      st->cur_from = st->prev == *focused ? prev_f : 0.0f;
      st->prev = st->cur;
      st->prev_from = cur_f;
    } else {
      st->cur_from = cur_f;
      st->prev_from = prev_f;
    }
    st->cur = *focused;
    st->cur_to = lit ? 1.0f : 0.0f;
    st->lit = lit;
    int total = (int)count * STEP + (lit ? GROWTH : 0);
    int target = (int)*focused * STEP - STEP;
    int most = total - view_h;
    if (target > most)
      target = most;
    if (target < 0)
      target = 0;
    st->scroll_from = snap ? target : scroll;
    st->scroll_to = target;
    st->start = snap || ui->reduced_motion ? 0 : now;
    st->count = count;
    st->init = true;
    t = st->start ? 0.0f : 1.0f;
    cur_f = st->cur_from + (st->cur_to - st->cur_from) * t;
    prev_f = st->prev_from * (1.0f - t);
    scroll = st->scroll_from + (int)((float)(st->scroll_to - st->scroll_from) * t + 0.5f);
  }
  if (st->start && now < st->start + MOVE_US)
    mp_ui__wake_at(ui, now + FRAME_US);
  else
    st->start = 0;

  if (!count && p.empty) {
    mp_ui_empty_state(ui, "empty", p.empty);
  } else if (count && measured && row) {
    /* Rows in view: a slot is STEP high plus the growth of the focused and previous rows above it. */
    unsigned cur = st->cur, prev = st->prev;
    int slot_w = view_w - 2 * (INSET - SLOT_PAD);
    unsigned first = scroll > STEP ? (unsigned)((scroll - GROWTH) / STEP) : 0;
    if (first > 0)
      --first;
    /* Each row is the part of its slot in view (media_row), one under the other; a gap above the first when it
     * starts lower. */
    MP_UI_COL(ui, "rows", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .clip = 1, .exact = MP_UI_PX_PAD,
              .pad_px = {INSET - SLOT_PAD, 0, 0, 0}) {
      bool placed = false;
      for (unsigned i = first; i < count; ++i) {
        int extra = 0;
        if (cur < i)
          extra += (int)(GROWTH * cur_f + 0.5f);
        if (prev < i && prev != cur)
          extra += (int)(GROWTH * prev_f + 0.5f);
        float f = i == cur ? cur_f : i == prev ? prev_f : 0.0f;
        int top = (int)i * STEP + extra - scroll;
        int h = ROW_H + (int)(GROWTH * f + 0.5f) + 2 * SLOT_PAD;
        if (top >= view_h)
          break;
        if (top + h <= 0)
          continue;
        int a = top > 0 ? top : 0, b = top + h < view_h ? top + h : view_h;
        if (!placed && a > 0)
          px_box(ui, "above", 0, 1, a);
        media_row(ui, i, a - top, b - a, slot_w, f, lit && i == cur && f > 0.33f, &p, row, user);
        placed = true;
      }
    }
  }
  mp_ui_close(ui);
  return accepted;
}
