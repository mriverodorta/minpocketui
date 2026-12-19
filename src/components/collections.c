/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Collections: List (virtualised), ListItem, EmptyState, Progress, Spinner, Pane, Screen, Grid, GridTile and
 * ImageViewer. */
#include "components-internal.h"
#include "../core/canvas.h"

#include <math.h>
#include <stdio.h>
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

/* ---- EmptyState ---- */

void mp_ui_empty_state(mp_ui *ui, const char *key, const mp_ui_empty_state_props *props_in) {
  if (!ui)
    return;
  mp_ui_empty_state_props p;
  COPY_PROPS(mp_ui_empty_state_props, p, props_in);
  MP_UI_COL(ui, key, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .px = MP_UI_SP_6, .gap = MP_UI_SP_2,
            .align = MP_UI_ALIGN_CENTER, .justify = MP_UI_ALIGN_CENTER) {
    if (p.icon)
      mp_ui_icon(ui, "icon", p.icon, ST(.fg = MP_UI_C_FG_SUBTLE));
    if (p.title)
      mp_ui_text(ui, "title", p.title, ST(.type = MP_UI_T_MD, .fg = MP_UI_C_FG, .text_align = MP_UI_TEXT_CENTER));
    if (p.hint)
      mp_ui_text(ui, "hint", p.hint, ST(.type = MP_UI_T_SM, .fg = MP_UI_C_FG_MUTED, .text_align = MP_UI_TEXT_CENTER));
  }
}

/* ---- List ---- */

typedef struct list_state {
  unsigned first; /* index of the first declared row */
  unsigned skipped_row; /* the row the title scroll belongs to */
  uint16_t skip;  /* characters the focused row's title is scrolled by (scroll_titles) */
} list_state;

static unsigned rows_that_fit(mp_ui *ui, mp_ui_id rows_id, int row_px, int gap_px) {
  /* 2.12.0: the room the rows have, not their box: in a scrolling body the list is never compressed (a hint that
   * appears above it would leave the last rows under the footer) */
  mp_ui_rect box;
  if (mp_ui_element_box(ui, rows_id, &box) != 0 || box.h <= 0)
    return 0; /* not laid out yet */
  const int room = mp_ui__room_height(ui, rows_id);
  mp_ui__watch_height(ui, rows_id, room); /* 2.11.0: counted again at once when the layout resizes the rows */
  int h = room / (ui->scale > 0 ? ui->scale : 1);
  int n = (h + gap_px) / (row_px + gap_px);
  return n > 0 ? (unsigned)n : 1;
}

/* 2.10.0: whether index can be focused (props enabled; NULL = all). */
static bool can_focus(mp_ui_enabled_fn enabled, void *user, unsigned index) {
  return !enabled || enabled(index, user);
}

/* The nearest index from start (itself included) that can be focused, walking by step; wrap goes round once. -1 = none. */
static int64_t seek_enabled(mp_ui_enabled_fn enabled, void *user, unsigned count, int64_t start, int step, bool wrap) {
  int64_t i = start;
  for (unsigned n = 0; n < count; ++n, i += step) {
    if (i < 0 || i >= (int64_t)count) {
      if (!wrap)
        return -1;
      i = i < 0 ? (int64_t)count - 1 : 0;
    }
    if (can_focus(enabled, user, (unsigned)i))
      return i;
  }
  return -1;
}

/* *focused moved onto an index that cannot be focused: the next one after it, else the one before. false = none. */
static bool settle_enabled(mp_ui_enabled_fn enabled, void *user, unsigned count, unsigned *focused) {
  if (!count || can_focus(enabled, user, *focused))
    return count > 0;
  int64_t i = seek_enabled(enabled, user, count, *focused, 1, false);
  if (i < 0)
    i = seek_enabled(enabled, user, count, *focused, -1, false);
  if (i < 0)
    return false;
  *focused = (unsigned)i;
  return true;
}

bool mp_ui_list(mp_ui *ui, const char *key, unsigned count, unsigned *focused, mp_ui_list_row_fn row, void *user,
                const mp_ui_list_props *props_in) {
  if (!ui || !focused)
    return false;
  mp_ui_list_props p;
  COPY_PROPS(mp_ui_list_props, p, props_in);
  mp_ui_id id = mp_ui_id_of(ui, key, 0);
  mp_ui_id rows_id = mp_ui_id_child(id, "rows", 0);
  list_state *st = mp_ui__state_get(ui, mp_ui__hash_bytes(id, "list", 4), sizeof(list_state), NULL);
  list_state spare = {0};
  if (!st)
    st = &spare;
  uint8_t row_token = p.row_height ? p.row_height : MP_UI_SZ_ROW_LIST;
  int row_px = mp_ui_theme_size(ui->theme, row_token);
  int gap_px = p.gap ? mp_ui_theme_space(ui->theme, p.gap) : 0;
  if (row_px < 1)
    row_px = 1;

  /* Rows that fit, from the last layout. Before the list has been laid out once it declares none and asks to be
   * declared again right away; when a layout resizes the rows, they are counted again within the same step. */
  unsigned fit = rows_that_fit(ui, rows_id, row_px, gap_px);
  bool measured = fit > 0;
  if (!measured) {
    fit = 1; /* keeps the window arithmetic valid */
    mp_ui__wake_at(ui, ui->now_us + 1);
  }

  if (!count)
    *focused = 0;
  else if (*focused >= count)
    *focused = count - 1;
  bool any = settle_enabled(p.enabled, user, count, focused);
  unsigned before = *focused;
  bool lit = mp_ui_has_focus(ui, id, true);
  bool accepted = false;

  /* 2.10.0: a list whose rows are all disabled is not focusable (an empty one still is: it shows its empty state) */
  mp_ui_open(ui, key, 0, ST(.dir = MP_UI_DIR_ROW, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1),
                             .focus = count && !any ? 0 : MP_UI_FOCUSABLE));
  if (count && any) {
    /* 2.0.0-pre.21: Up/Down at an end wrap to the other end instead of leaving the list by the engine's spatial
     * move (owner, 2026-12-08: never change section by default). */
    mp_ui_handles(ui, MP_UI_ACT_UP, NULL);
    mp_ui_handles(ui, MP_UI_ACT_DOWN, NULL);
    mp_ui_action page_prev = p.pages == MP_UI_LIST_PAGES_TRIGGERS ? MP_UI_ACT_L2 : MP_UI_ACT_PAGE_PREV;
    mp_ui_action page_next = p.pages == MP_UI_LIST_PAGES_TRIGGERS ? MP_UI_ACT_R2 : MP_UI_ACT_PAGE_NEXT;
    if (p.pages) {
      mp_ui_handles(ui, page_prev, NULL);
      mp_ui_handles(ui, page_next, NULL);
    }
    if (p.scroll_titles) {
      mp_ui_handles(ui, MP_UI_ACT_LEFT, NULL);
      mp_ui_handles(ui, MP_UI_ACT_RIGHT, NULL);
      if (mp_ui_took(ui, MP_UI_ACT_LEFT))
        st->skip = st->skip > 2 ? st->skip - 2 : 0;
      if (mp_ui_took(ui, MP_UI_ACT_RIGHT))
        st->skip += 2; /* the ListItem stops it at the end of the title */
    }
    if (p.accept)
      mp_ui_handles(ui, MP_UI_ACT_ACCEPT, p.accept);
    /* Up/Down wrap at the ends; 2.10.0: rows that cannot be focused are passed over */
    if (mp_ui_took(ui, MP_UI_ACT_UP))
      *focused = (unsigned)seek_enabled(p.enabled, user, count, (int64_t)*focused - 1, -1, true);
    if (mp_ui_took(ui, MP_UI_ACT_DOWN))
      *focused = (unsigned)seek_enabled(p.enabled, user, count, (int64_t)*focused + 1, 1, true);
    if (p.pages && mp_ui_took(ui, page_prev)) {
      int64_t t = seek_enabled(p.enabled, user, count, *focused > fit ? *focused - fit : 0, -1, false);
      if (t < 0)
        t = seek_enabled(p.enabled, user, count, *focused > fit ? *focused - fit : 0, 1, false);
      *focused = (unsigned)t;
    }
    if (p.pages && mp_ui_took(ui, page_next)) {
      unsigned at = *focused + fit < count ? *focused + fit : count - 1;
      int64_t t = seek_enabled(p.enabled, user, count, at, 1, false);
      if (t < 0)
        t = seek_enabled(p.enabled, user, count, at, -1, false);
      *focused = (unsigned)t;
    }
    if (p.accept && mp_ui_took(ui, MP_UI_ACT_ACCEPT))
      accepted = true;
    if (p.actions)
      p.actions(ui, *focused, p.actions_user);
  }
  if (*focused != before)
    lit = mp_ui_has_focus(ui, id, true);
  if (!p.scroll_titles || !lit || st->skipped_row != *focused)
    st->skip = 0;
  st->skipped_row = *focused;

  /* The window: whole rows, the focused one inside, no empty rows at the end while there are more above. */
  unsigned first = st->first;
  if (*focused < first)
    first = *focused;
  else if (*focused >= first + fit)
    first = *focused - fit + 1;
  if (first + fit > count)
    first = count > fit ? count - fit : 0;
  if (measured)
    st->first = first; /* before the first layout the window is not known yet: keep the stored one */
  unsigned last = !measured ? first : first + fit < count ? first + fit : count;

  /* 2.11.0: the rows clip, so the list shrinks to the room it is given; the rows that fit are counted again from the
   * new height. Before, the rows of the last frame held the list at its old height when the room shrank (a legend
   * that came back under a search list pushed it 15 px past the screen). */
  mp_ui_open(ui, "rows", 0,
             ST(.dir = MP_UI_DIR_COL, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .gap = p.gap, .clip = 1));
  if (!count && p.empty) {
    mp_ui_empty_state(ui, "empty", p.empty);
  } else if (row) {
    for (unsigned i = first; i < last; ++i) {
      bool here = i == *focused;
      /* The focused row is raised, with an accent mark while the list has focus; elsewhere it stays visible in the
       * border colour (the other pane of a two-pane screen). */
      uint8_t rest = p.stripes && (i & 1) ? MP_UI_C_SURFACE_2 : p.stripes ? MP_UI_C_SURFACE : MP_UI_C_NONE;
      uint8_t bg = here ? (lit ? MP_UI_C_INPUT : MP_UI_C_BORDER) : rest;
      mp_ui_open(ui, "row", i,
                 ST(.dir = MP_UI_DIR_ROW, .w = MP_UI_GROW(1), .h = MP_UI_FIXED(row_token), .pr = MP_UI_SP_4,
                    .gap = MP_UI_SP_2, .align = MP_UI_ALIGN_CENTER, .bg = bg, .fg = MP_UI_C_FG,
                    .transition = MP_UI__FOCUS_SPRING));
      if (here && lit) {
        mp_ui_open(ui, "mark", 0, ST(.w = MP_UI_PX(2), .h = MP_UI_GROW(1), .bg = MP_UI_C_ACCENT));
        mp_ui_close(ui);
      } else {
        mp_ui_open(ui, "mark", 0, ST(.w = MP_UI_PX(2), .h = MP_UI_PX(1)));
        mp_ui_close(ui);
      }
      uint8_t saved = ui->list_row;
      uint16_t *saved_skip = ui->list_skip;
      ui->list_row = here ? (lit ? 2 : 3) : 1;
      ui->list_skip = here && lit && p.scroll_titles ? &st->skip : NULL;
      row(ui, i, user);
      ui->list_row = saved;
      ui->list_skip = saved_skip;
      mp_ui_close(ui);
    }
  }
  mp_ui_close(ui); /* rows */
  if (measured && count > fit) {
    int thumb = (int)(fit * 100 / count);
    if (thumb < 4)
      thumb = 4;
    int top = (int)((long long)first * (100 - thumb) / (count - fit));
    MP_UI_COL(ui, "scrollbar", .w = MP_UI_PX(2), .h = MP_UI_GROW(1), .bg = MP_UI_C_BORDER) {
      if (top > 0) {
        mp_ui_open(ui, "above", 0, ST(.w = MP_UI_GROW(1), .h = MP_UI_PCT(top)));
        mp_ui_close(ui);
      }
      mp_ui_open(ui, "thumb", 0, ST(.w = MP_UI_GROW(1), .h = MP_UI_PCT(thumb), .bg = MP_UI_C_FG_MUTED));
      mp_ui_close(ui);
    }
  }
  mp_ui_close(ui); /* list */
  return accepted;
}

/* ---- ListItem ---- */

void mp_ui_list_item(mp_ui *ui, const mp_ui_list_item_props *props_in) {
  if (!ui)
    return;
  mp_ui_list_item_props p;
  COPY_PROPS(mp_ui_list_item_props, p, props_in);
  bool focused = ui->list_row == 2;
  uint8_t ink = p.disabled ? MP_UI_C_FG_SUBTLE : p.selected ? MP_UI_C_SUCCESS : MP_UI_C_FG;
  uint8_t icon_ink = p.disabled ? MP_UI_C_FG_SUBTLE : focused ? MP_UI_C_ACCENT : MP_UI_C_FG_MUTED;
  mp_ui_open(ui, "lead", 0, ST(.w = MP_UI_PX(6), .h = MP_UI_PX(1)));
  mp_ui_close(ui);
  if (p.selected)
    mp_ui__icon_beside(ui, "check", MP_UI_ICON_CHECK, MP_UI_T_SM, MP_UI_C_SUCCESS); /* 2.13.0: the title's capitals */
  else if (p.image)
    mp_ui_image_element(ui, "image", p.image, MP_UI_FIT_CONTAIN,
                        ST(.w = MP_UI_FIXED(MP_UI_SZ_ICON_SM), .h = MP_UI_FIXED(MP_UI_SZ_ICON_SM)));
  else if (p.icon)
    mp_ui__icon_beside(ui, "icon", p.icon, MP_UI_T_SM, icon_ink);
  const char *title = p.title ? p.title : "";
  unsigned title_skip = p.title_skip;
  if (ui->list_skip) {
    /* The list's title scroll: stop once the rest of the title fits the room the title and the spacer had in the last
     * layout (Monogram is monospaced), and keep the stopped value so Left starts back at once. */
    mp_ui_rect name, room;
    unsigned chars = 0;
    for (const char *c = title; *c; ++c)
      chars += ((unsigned char)*c & 0xc0) != 0x80;
    int advance = MP_UI__GLYPH_ADVANCE * mp_ui__type_scale(ui, MP_UI_T_SM);
    if (mp_ui__face_of(ui) && chars) /* 2.1.0: a proportional face: its mean advance over the title */
      advance = mp_ui__face_width(mp_ui__face_of(ui), title, -1, mp_ui__type_scale(ui, MP_UI_T_SM)) / (int)chars;
    unsigned fits = chars;
    if (mp_ui_element_box(ui, mp_ui_id_of(ui, "title", 0), &name) == 0 &&
        mp_ui_element_box(ui, mp_ui_id_of(ui, "space", 0), &room) == 0 && advance > 0)
      fits = (unsigned)((name.w + room.w) / advance);
    unsigned most = chars > fits ? chars - fits : 0;
    if (*ui->list_skip > most)
      *ui->list_skip = (uint16_t)most;
    title_skip = *ui->list_skip;
  }
  for (unsigned skip = title_skip; skip && *title; --skip) /* whole UTF-8 characters */
    for (++title; ((unsigned char)*title & 0xc0) == 0x80; ++title) {
    }
  mp_ui_text(ui, "title", title, ST(.type = MP_UI_T_SM, .fg = ink, .lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
  mp_ui_spacer(ui, "space");
  bool has_detail = p.detail && *p.detail;
  if (p.detail_width) {
    MP_UI_ROW(ui, "detail-box", .w = MP_UI_PX(p.detail_width), .justify = MP_UI_ALIGN_END) {
      if (has_detail)
        mp_ui_text(ui, "detail", p.detail, ST(.type = MP_UI_T_SM, .fg = MP_UI_C_FG_MUTED, .lines = 1));
    }
  } else if (has_detail) {
    mp_ui_text(ui, "detail", p.detail, ST(.type = MP_UI_T_SM, .fg = MP_UI_C_FG_MUTED, .lines = 1));
  }
}

/* ---- Progress ---- */

enum { SWEEP_US = 1200000, FRAME_US = 33333, SPIN_US = 100000 };

void mp_ui_progress(mp_ui *ui, const char *key, int percent, const mp_ui_style *style) {
  if (!ui)
    return;
  mp_ui_style s = {.size = sizeof(s), .dir = MP_UI_DIR_ROW, .w = MP_UI_GROW(1), .h = MP_UI_PX(6), .bg = MP_UI_C_TRACK};
  if (style) {
    mp_ui_style overlay = *style;
    overlay.dir = 0;
    overlay.h = MP_UI_FIT; /* the track's height stays */
    mp_ui_style_merge(&s, &overlay);
  }
  mp_ui_open(ui, key, 0, &s);
  if (percent >= 0) {
    if (percent > 100)
      percent = 100;
    if (percent > 0) {
      mp_ui_open(ui, "fill", 0, ST(.w = MP_UI_PCT(percent), .h = MP_UI_GROW(1), .bg = MP_UI_C_ACCENT));
      mp_ui_close(ui);
    }
  } else {
    /* A quarter-width segment going from one end to the other and back. */
    int at = 37; /* reduced motion: in the middle */
    if (!ui->reduced_motion) {
      uint64_t phase = ui->now_us % (2 * (uint64_t)SWEEP_US);
      uint64_t t = phase < SWEEP_US ? phase : 2 * (uint64_t)SWEEP_US - phase;
      at = (int)(t * 75 / SWEEP_US);
      mp_ui__wake_at(ui, ui->now_us + FRAME_US);
    }
    if (at > 0) {
      mp_ui_open(ui, "before", 0, ST(.w = MP_UI_PCT(at), .h = MP_UI_GROW(1)));
      mp_ui_close(ui);
    }
    mp_ui_open(ui, "segment", 0, ST(.w = MP_UI_PCT(25), .h = MP_UI_GROW(1), .bg = MP_UI_C_ACCENT));
    mp_ui_close(ui);
  }
  mp_ui_close(ui);
}

/* ---- Spinner ---- */

void mp_ui_spinner(mp_ui *ui, const char *key, const mp_ui_style *style) {
  if (!ui)
    return;
  /* Perimeter cells of a 3x3 square, clockwise from the top left: (column, row). */
  static const uint8_t ring[8][2] = {{0, 0}, {1, 0}, {2, 0}, {2, 1}, {2, 2}, {1, 2}, {0, 2}, {0, 1}};
  uint8_t lead_ink = style && style->fg ? style->fg : MP_UI_C_FG;
  unsigned lead = (unsigned)((ui->now_us / SPIN_US) % 8);
  mp_ui__wake_at(ui, (ui->now_us / SPIN_US + 1) * SPIN_US);
  mp_ui_style s = {.size = sizeof(s), .dir = MP_UI_DIR_COL, .gap = MP_UI_SP_1};
  if (style) {
    mp_ui_style overlay = *style;
    overlay.dir = 0;
    overlay.fg = 0;
    mp_ui_style_merge(&s, &overlay);
  }
  mp_ui_open(ui, key, 0, &s);
  for (unsigned r = 0; r < 3; ++r) {
    mp_ui_open(ui, "line", r, ST(.dir = MP_UI_DIR_ROW, .gap = MP_UI_SP_1));
    {
      for (unsigned c = 0; c < 3; ++c) {
        uint8_t bg = MP_UI_C_NONE;
        for (unsigned k = 0; k < 8; ++k) {
          if (ring[k][0] != c || ring[k][1] != r)
            continue;
          bg = k == lead ? lead_ink : k == (lead + 7) % 8 ? MP_UI_C_FG_MUTED : MP_UI_C_BORDER;
        }
        mp_ui_open(ui, "cell", c, ST(.w = MP_UI_PX(6), .h = MP_UI_PX(6), .bg = bg));
        mp_ui_close(ui);
      }
    }
    mp_ui_close(ui);
  }
  mp_ui_close(ui);
}

/* ---- Pane ---- */

void mp_ui_pane_begin(mp_ui *ui, const char *key, const mp_ui_pane_props *props_in) {
  if (!ui)
    return;
  mp_ui_pane_props p;
  COPY_PROPS(mp_ui_pane_props, p, props_in);
  mp_ui_open(ui, key, 0, ST(.dir = MP_UI_DIR_COL, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .gap = MP_UI_SP_1_5));
  uint8_t ink = p.active ? MP_UI_C_ACCENT : MP_UI_C_FG_MUTED;
  MP_UI_ROW(ui, "header", .w = MP_UI_GROW(1), .h = MP_UI_FIXED(MP_UI_SZ_HEADER), .pl = MP_UI_SP_2_5, .pr = MP_UI_SP_3,
            .gap = MP_UI_SP_2, .align = MP_UI_ALIGN_CENTER, .bg = p.active ? MP_UI_C_INPUT : MP_UI_C_SURFACE, .fg = ink,
            .transition = MP_UI__FOCUS_SPRING) {
    if (p.glyph)
      mp_ui_icon(ui, "glyph", p.glyph, NULL);
    mp_ui_text(ui, "title", p.title ? p.title : "",
               ST(.type = MP_UI_T_MD, .lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
  }
  mp_ui_open(ui, "body", 0, ST(.dir = MP_UI_DIR_COL, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_SURFACE));
}

void mp_ui_pane_end(mp_ui *ui, const char *summary) {
  if (!ui)
    return;
  mp_ui_close(ui); /* body */
  if (summary)
    mp_ui_text(ui, "summary", summary,
               ST(.type = MP_UI_T_SM, .fg = MP_UI_C_FG_MUTED, .lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
  mp_ui_close(ui); /* pane */
}

/* ---- Screen ---- */

void mp_ui_screen_begin(mp_ui *ui, const char *key, const mp_ui_screen_props *props_in) {
  if (!ui)
    return;
  mp_ui_screen_props p;
  COPY_PROPS(mp_ui_screen_props, p, props_in);
  ui->screen_compact = p.compact;
  if (p.compact) {
    /* The label shares the tray bar's row; the content runs from under it to the legend bar. */
    mp_ui_open(ui, key, 0,
               ST(.dir = MP_UI_DIR_COL, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .px = MP_UI_SP_2_5, .bg = MP_UI_C_BG,
                  .fg = MP_UI_C_FG, .type = MP_UI_T_SM));
    MP_UI_ROW(ui, "heading", .w = MP_UI_GROW(1), .h = MP_UI_FIXED(MP_UI_SZ_TRAY), .gap = MP_UI_SP_4,
              .align = MP_UI_ALIGN_CENTER) {
      mp_ui_text(ui, "title", p.title ? p.title : "", ST(.lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
      if (p.detail && *p.detail)
        mp_ui_text(ui, "detail", p.detail, ST(.fg = MP_UI_C_FG_MUTED, .lines = 1));
    }
    mp_ui_open(ui, "content", 0, ST(.dir = MP_UI_DIR_ROW, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)));
    return;
  }
  mp_ui_open(ui, key, 0,
             /* 2.15.0: the legend bar holds its whole line (40 px, was 32 with 8 below it): 8 less padding under it */
             ST(.dir = MP_UI_DIR_COL, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .exact = MP_UI_PX_PAD,
                .pad_px = {10, 10, 10, 2}, .gap = MP_UI_SP_2, .bg = MP_UI_C_BG, .fg = MP_UI_C_FG, .type = MP_UI_T_SM));
  if (p.detail && *p.detail) {
    MP_UI_ROW(ui, "heading", .w = MP_UI_GROW(1), .gap = MP_UI_SP_4, .align = MP_UI_ALIGN_END) {
      mp_ui_text(ui, "title", p.title ? p.title : "",
                 ST(.type = MP_UI_T_LG, .fg = MP_UI_C_ACCENT, .lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
      mp_ui_text(ui, "detail", p.detail, ST(.type = MP_UI_T_MD, .fg = MP_UI_C_FG_MUTED, .lines = 1, .pb = MP_UI_SP_1));
    }
  } else {
    mp_ui_text(ui, "title", p.title ? p.title : "",
               ST(.type = MP_UI_T_LG, .fg = MP_UI_C_ACCENT, .lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
  }
  mp_ui_open(ui, "content", 0, ST(.dir = MP_UI_DIR_ROW, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .gap = MP_UI_SP_2_5));
}

void mp_ui_screen_end(mp_ui *ui, const char *status) { mp_ui_screen_end_tone(ui, status, MP_UI_TONE_NEUTRAL); }

void mp_ui_screen_end_tone(mp_ui *ui, const char *status, mp_ui_tone tone) {
  if (!ui)
    return;
  static const uint8_t tones[] = {MP_UI_C_FG_MUTED, MP_UI_C_INFO, MP_UI_C_SUCCESS, MP_UI_C_WARNING, MP_UI_C_DANGER};
  uint8_t ink = (unsigned)tone < sizeof(tones) ? tones[tone] : MP_UI_C_FG_MUTED;
  mp_ui_close(ui); /* content */
  if (ui->screen_compact) {
    ui->screen_compact = 0;
    MP_UI_ROW(ui, "footer", .w = MP_UI_GROW(1), .py = MP_UI_SP_1, .align = MP_UI_ALIGN_CENTER)
      mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.size = sizeof(mp_ui_legend_props),
                                                            .layout = MP_UI_LEGEND_INLINE});
    mp_ui_close(ui); /* screen */
    return;
  }
  mp_ui_text(ui, "status", status ? status : "",
             ST(.type = MP_UI_T_SM, .fg = ink, .lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
  mp_ui_legend_bar(ui, "legend", NULL);
  mp_ui_close(ui); /* screen */
}

/* ---- Grid ---- */

enum { TILE_GROW = 4, TILE_SHADOW = 4, CAPTION_GAP = 6, GRID_MAX_COLUMNS = 8, GRID_MAX_ROWS = 6 };

typedef struct grid_state {
  unsigned first; /* first tile on the page, on a row boundary */
  int offset;     /* flow layout: scroll position in logical pixels */
} grid_state;

/* Flow layout: the cells box scrolls by pixels so the focused row is whole; the row cut at the top is declared at its
 * visible height with its tiles aligned to the bottom (the box clips it), the row cut at the bottom overflows. */
static void grid_flow_cells(mp_ui *ui, grid_state *st, unsigned count, unsigned focused, bool lit, unsigned columns,
                            bool measured, int view_h, int cell_w, int cell_h, int gap_px, mp_ui_grid_cell_fn cell,
                            void *user, const mp_ui_grid_props *p, int scale) {
  unsigned total_rows = count ? (count - 1) / columns + 1 : 0;
  int pitch = cell_h + gap_px;
  int first_row = 0, shift = 0;
  unsigned first = 0, shown = 0;
  if (measured && count) {
    int content = (int)total_rows * pitch - gap_px;
    int top = (int)(focused / columns) * pitch;
    if (top < st->offset)
      st->offset = top;
    if (top + cell_h > st->offset + view_h)
      st->offset = top + cell_h - view_h;
    if (st->offset > content - view_h)
      st->offset = content - view_h;
    if (st->offset < 0)
      st->offset = 0;
    /* 2.0.0-pre.12: the drawn offset eases to the target with the snappy spring, so a held direction scrolls at the
     * frame rate instead of a row per repeat; the view reports what is drawn. */
    int at = st->offset;
    if (!ui->reduced_motion) {
      at = (int)lroundf(mp_ui_animate(ui, "scroll", 0, (float)st->offset, MP_UI_SPRING_SNAPPY));
      if (at > content - view_h)
        at = content - view_h;
      if (at < 0)
        at = 0;
    }
    first_row = at / pitch;
    shift = at - first_row * pitch;
    int last_row = (at + view_h - 1) / pitch;
    if (last_row >= (int)total_rows)
      last_row = (int)total_rows - 1;
    first = (unsigned)first_row * columns;
    unsigned end = (unsigned)(last_row + 1) * columns;
    shown = (end < count ? end : count) - first;
  }
  if (p->view) {
    p->view->size = sizeof(mp_ui_grid_view);
    p->view->first = first;
    p->view->shown = shown;
    p->view->columns = columns;
    p->view->image_width = cell_w * scale;
    p->view->image_height = cell_h * scale;
  }
  /* Clipped only with tiles: a clip container does not narrow its children, so the empty state's text would not
   * wrap inside it. */
  mp_ui_open(ui, "cells", 0, ST(.dir = MP_UI_DIR_COL, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .clip = count ? 1 : 0));
  if (!count && p->empty) {
    mp_ui_empty_state(ui, "empty", p->empty);
  } else if (cell && shown) {
    int16_t saved_w = ui->grid_image_w, saved_h = ui->grid_image_h;
    uint8_t saved_row = ui->list_row, saved_flow = ui->grid_flow;
    ui->grid_image_w = (int16_t)cell_w;
    ui->grid_image_h = (int16_t)cell_h;
    ui->grid_flow = 1;
    unsigned r = (unsigned)first_row;
    if (shift >= cell_h) { /* only the gap under the top row is in view */
      mp_ui_open(ui, "lead", 0, ST(.h = MP_UI_PX(pitch - shift)));
      mp_ui_close(ui);
      ++r;
      shift = 0;
    }
    for (bool lead = true; r * columns < first + shown; ++r, lead = false) {
      if (!lead) {
        mp_ui_open(ui, "gap", r, ST(.h = MP_UI_PX(gap_px)));
        mp_ui_close(ui);
      }
      int visible = lead ? cell_h - shift : cell_h;
      mp_ui_open(ui, "line", r,
                 ST(.dir = MP_UI_DIR_ROW, .w = MP_UI_GROW(1), .h = MP_UI_PX(visible), .gap = p->gap ? p->gap : MP_UI_SP_2_5,
                    .clip = 1, .align = MP_UI_ALIGN_END));
      for (unsigned c = 0; c < columns && r * columns + c < count; ++c) {
        unsigned index = r * columns + c;
        mp_ui_open(ui, "cell", index, ST(.dir = MP_UI_DIR_COL, .w = MP_UI_PX(cell_w), .h = MP_UI_PX(cell_h)));
        ui->list_row = index == focused ? (lit ? 2 : 3) : 1;
        cell(ui, index, user);
        mp_ui_close(ui);
      }
      mp_ui_close(ui);
    }
    ui->grid_image_w = saved_w;
    ui->grid_image_h = saved_h;
    ui->list_row = saved_row;
    ui->grid_flow = saved_flow;
  }
  mp_ui_close(ui); /* cells */
}

/* One grid move from f (the rules of 2.0.0-pre.21: Left/Right stop at the ends, Up/Down wrap within the column);
 * -1 = no move. */
static int64_t grid_step(unsigned f, unsigned count, unsigned columns, uint8_t action) {
  unsigned last_row = count ? (count - 1) / columns : 0;
  switch (action) {
  case MP_UI_ACT_LEFT:
    return f > 0 ? (int64_t)f - 1 : -1;
  case MP_UI_ACT_RIGHT:
    return f + 1 < count ? (int64_t)f + 1 : -1;
  case MP_UI_ACT_UP:
    if (f >= columns)
      return f - columns;
    else {
      unsigned bottom = last_row * columns + f;
      return bottom < count ? bottom : bottom - columns;
    }
  case MP_UI_ACT_DOWN:
    if (f / columns < last_row)
      return f + columns < count ? f + columns : count - 1;
    return f % columns;
  default:
    return -1;
  }
}

/* 2.10.0: the move, passing over tiles that cannot be focused; -1 = none in that direction. */
static int64_t grid_move(mp_ui_enabled_fn enabled, void *user, unsigned f, unsigned count, unsigned columns,
                         uint8_t action) {
  int64_t at = f;
  for (unsigned n = 0; n < count; ++n) {
    at = grid_step((unsigned)at, count, columns, action);
    if (at < 0 || at == (int64_t)f)
      return -1;
    if (can_focus(enabled, user, (unsigned)at))
      return at;
  }
  return -1;
}

bool mp_ui_grid(mp_ui *ui, const char *key, unsigned count, unsigned *focused, mp_ui_grid_cell_fn cell, void *user,
                const mp_ui_grid_props *props_in) {
  if (!ui || !focused)
    return false;
  mp_ui_grid_props p;
  COPY_PROPS(mp_ui_grid_props, p, props_in);
  unsigned columns = p.columns ? (p.columns < GRID_MAX_COLUMNS ? p.columns : GRID_MAX_COLUMNS) : 4;
  unsigned rows = p.rows ? (p.rows < GRID_MAX_ROWS ? p.rows : GRID_MAX_ROWS) : 3;
  bool flow = p.layout == MP_UI_GRID_FLOW;
  int aw = p.aspect_width ? p.aspect_width : 4, ah = p.aspect_height ? p.aspect_height : 3;
  uint8_t gap = p.gap ? p.gap : flow ? MP_UI_SP_2_5 : MP_UI_SP_6;
  int gap_px = mp_ui_theme_space(ui->theme, gap);
  int scale = ui->scale > 0 ? ui->scale : 1;
  mp_ui_id id = mp_ui_id_of(ui, key, 0);
  grid_state *st = mp_ui__state_get(ui, mp_ui__hash_bytes(id, "grid", 4), sizeof(grid_state), NULL);
  grid_state spare = {0};
  if (!st)
    st = &spare;

  /* Cell and picture sizes from the last layout of the cells box (logical pixels). */
  mp_ui_rect box;
  int cell_w = 0, cell_h = 0, image_w = 0, image_h = 0;
  bool boxed = mp_ui_element_box(ui, mp_ui_id_child(id, "cells", 0), &box) == 0 && box.w > 0 && box.h > 0;
  if (boxed && flow) {
    /* Flow: the tiles fill the width at the picture's shape; as many rows as fit, the last one in part. */
    cell_w = (box.w / scale - gap_px * (int)(columns - 1)) / (int)columns;
    cell_h = cell_w * ah / aw;
    if (cell_w > 0 && cell_h > 0) {
      image_w = cell_w;
      image_h = cell_h;
      rows = (unsigned)((box.h / scale + gap_px + cell_h + gap_px - 1) / (cell_h + gap_px)) + 1;
    }
  } else if (boxed) {
    /* 2.11.0: the width from the grid's own box less the scrollbar when there is more than a page. The cells box
     * was measured before the scrollbar was there, so tiles sized from it pushed the grid out by the scrollbar. */
    mp_ui_rect whole;
    if (mp_ui_element_box(ui, id, &whole) == 0 && whole.w > 0) {
      box.w = whole.w;
      if (count > columns * rows)
        box.w -= (2 + mp_ui__space_px(ui, MP_UI_SP_4) / scale) * scale;
    }
    cell_w = (box.w / scale - gap_px * (int)(columns - 1)) / (int)columns;
    cell_h = (box.h / scale - gap_px * (int)(rows - 1)) / (int)rows;
    int caption = mp_ui__face_cell(mp_ui__face_of(ui), mp_ui__type_scale(ui, MP_UI_T_SM), NULL) / scale;
    int room_w = cell_w - 2 * TILE_GROW - TILE_SHADOW, room_h = cell_h - caption - CAPTION_GAP - 2 * TILE_GROW - TILE_SHADOW;
    if (room_w > 0 && room_h > 0) {
      image_w = room_w;
      image_h = room_w * ah / aw;
      if (image_h > room_h) {
        image_h = room_h;
        image_w = room_h * aw / ah;
      }
    }
  }
  bool measured = image_w > 0 && image_h > 0;
  unsigned page = columns * rows;
  if (!measured)
    mp_ui__wake_at(ui, ui->now_us + 1);

  if (!count)
    *focused = 0;
  else if (*focused >= count)
    *focused = count - 1;
  bool accepted = false;
  unsigned last_row = count ? (count - 1) / columns : 0;
  bool any = settle_enabled(p.enabled, user, count, focused);

  mp_ui_open(ui, key, 0,
             ST(.dir = MP_UI_DIR_ROW, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .gap = MP_UI_SP_4,
                .focus = count && !any ? 0 : MP_UI_FOCUSABLE));
  if (count && any) {
    /* Left/Right only while there is a tile to go to (else they leave the grid by the spatial move);
     * 2.0.0-pre.21: Up/Down at the first or last row wrap within the column; they never leave the grid.
     * 2.10.0: tiles that cannot be focused are passed over. */
    int64_t moves[4];
    const uint8_t dirs[4] = {MP_UI_ACT_LEFT, MP_UI_ACT_RIGHT, MP_UI_ACT_UP, MP_UI_ACT_DOWN};
    for (int k = 0; k < 4; ++k)
      moves[k] = grid_move(p.enabled, user, *focused, count, columns, dirs[k]);
    if (moves[0] >= 0)
      mp_ui_handles(ui, MP_UI_ACT_LEFT, NULL);
    if (moves[1] >= 0)
      mp_ui_handles(ui, MP_UI_ACT_RIGHT, NULL);
    mp_ui_handles(ui, MP_UI_ACT_UP, NULL);
    mp_ui_handles(ui, MP_UI_ACT_DOWN, NULL);
    if (p.accept)
      mp_ui_handles(ui, MP_UI_ACT_ACCEPT, p.accept);
    for (int k = 0; k < 4; ++k)
      if (mp_ui_took(ui, dirs[k]) && moves[k] >= 0)
        *focused = (unsigned)moves[k];
    if (p.accept && mp_ui_took(ui, MP_UI_ACT_ACCEPT))
      accepted = true;
    if (p.actions)
      p.actions(ui, *focused, p.actions_user);
  }
  bool lit = mp_ui_has_focus(ui, id, true);
  if (flow) {
    grid_flow_cells(ui, st, count, *focused, lit, columns, measured, box.h / scale, cell_w, cell_h, gap_px, cell, user,
                    &p, scale);
    mp_ui_close(ui); /* grid */
    return accepted;
  }

  /* The page: whole rows, the focused tile on it, filled at the end while there are rows above. */
  unsigned first = st->first / columns * columns;
  if (*focused < first)
    first = *focused / columns * columns;
  else if (*focused >= first + page)
    first = (*focused / columns + 1) * columns - page;
  unsigned latest = (last_row + 1) * columns > page ? (last_row + 1) * columns - page : 0;
  if (first > latest)
    first = latest;
  st->first = first;
  unsigned shown = measured && count > first ? (count - first < page ? count - first : page) : 0;
  if (p.view) {
    p.view->size = sizeof(mp_ui_grid_view);
    p.view->first = first;
    p.view->shown = count > first ? (count - first < page ? count - first : page) : 0;
    p.view->columns = columns;
    p.view->image_width = image_w * scale;
    p.view->image_height = image_h * scale;
  }

  mp_ui_open(ui, "cells", 0, ST(.dir = MP_UI_DIR_COL, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .gap = gap));
  if (!count && p.empty) {
    mp_ui_empty_state(ui, "empty", p.empty);
  } else if (cell && shown) {
    int16_t saved_w = ui->grid_image_w, saved_h = ui->grid_image_h;
    uint8_t saved_row = ui->list_row;
    ui->grid_image_w = (int16_t)image_w;
    ui->grid_image_h = (int16_t)image_h;
    for (unsigned r = 0; r * columns < shown; ++r) {
      mp_ui_open(ui, "line", first / columns + r, ST(.dir = MP_UI_DIR_ROW, .h = MP_UI_PX(cell_h), .gap = gap));
      for (unsigned c = 0; c < columns && r * columns + c < shown; ++c) {
        unsigned index = first + r * columns + c;
        mp_ui_open(ui, "cell", index,
                   ST(.dir = MP_UI_DIR_COL, .w = MP_UI_PX(cell_w), .h = MP_UI_PX(cell_h), .align = MP_UI_ALIGN_CENTER,
                      .gap = MP_UI_SP_1_5));
        ui->list_row = index == *focused ? (lit ? 2 : 3) : 1;
        cell(ui, index, user);
        mp_ui_close(ui);
      }
      mp_ui_close(ui);
    }
    ui->grid_image_w = saved_w;
    ui->grid_image_h = saved_h;
    ui->list_row = saved_row;
  }
  mp_ui_close(ui); /* cells */
  unsigned total_rows = last_row + 1;
  if (measured && count > page) {
    int thumb = (int)(rows * 100 / total_rows);
    if (thumb < 4)
      thumb = 4;
    int top = (int)((long long)(first / columns) * (100 - thumb) / (total_rows - rows));
    MP_UI_COL(ui, "scrollbar", .w = MP_UI_PX(2), .h = MP_UI_GROW(1), .bg = MP_UI_C_BORDER) {
      if (top > 0) {
        mp_ui_open(ui, "above", 0, ST(.w = MP_UI_GROW(1), .h = MP_UI_PCT(top)));
        mp_ui_close(ui);
      }
      mp_ui_open(ui, "thumb", 0, ST(.w = MP_UI_GROW(1), .h = MP_UI_PCT(thumb), .bg = MP_UI_C_FG_MUTED));
      mp_ui_close(ui);
    }
  }
  mp_ui_close(ui); /* grid */
  return accepted;
}

/* ---- GridTile ---- */

void mp_ui_grid_tile(mp_ui *ui, const mp_ui_grid_tile_props *props_in) {
  if (!ui)
    return;
  mp_ui_grid_tile_props p;
  COPY_PROPS(mp_ui_grid_tile_props, p, props_in);
  bool focused = ui->list_row == 2;
  int iw = ui->grid_image_w > 0 ? ui->grid_image_w : 1, ih = ui->grid_image_h > 0 ? ui->grid_image_h : 1;
  if (ui->grid_flow) {
    /* Flow tile: the picture fills the cell; the focus ring is drawn inside it; no caption. */
    MP_UI_STACK(ui, "tile", .w = MP_UI_PX(iw), .h = MP_UI_PX(ih), .bg = MP_UI_C_SURFACE, .align = MP_UI_ALIGN_CENTER,
                .justify = MP_UI_ALIGN_CENTER) {
      if (p.image)
        mp_ui_image_element(ui, "image", p.image, MP_UI_FIT_CONTAIN, ST(.w = MP_UI_GROW(1), .h = MP_UI_GROW(1)));
      else if (p.failed)
        MP_UI_COL(ui, "notice", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .px = MP_UI_SP_1_5, .align = MP_UI_ALIGN_CENTER,
                  .justify = MP_UI_ALIGN_CENTER) {
          mp_ui_text(ui, "text", p.failed_text ? p.failed_text : "Cannot open",
                     ST(.type = MP_UI_T_XS, .fg = focused ? MP_UI_C_FG : MP_UI_C_FG_MUTED, .lines = 1,
                        .overflow = MP_UI_OVERFLOW_ELLIPSIS, .text_align = MP_UI_TEXT_CENTER));
        }
      if (focused) {
        mp_ui_open(ui, "ring", 0, ST(.w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .border = MP_UI_B_3,
                                     .border_color = MP_UI_C_FOCUS));
        mp_ui_close(ui);
      }
    }
    return;
  }
  /* The focused box grows around its centre (4 px each side, 3 px top and bottom, as the v1 gallery). */
  int bw = focused ? iw + 2 * TILE_GROW : iw, bh = focused ? ih + 2 * (TILE_GROW * 3 / 4) : ih;
  MP_UI_COL(ui, "room", .w = MP_UI_PX(iw + 2 * TILE_GROW + TILE_SHADOW), .h = MP_UI_PX(ih + 2 * TILE_GROW + TILE_SHADOW),
            .align = MP_UI_ALIGN_CENTER, .justify = MP_UI_ALIGN_CENTER) {
    MP_UI_STACK(ui, "tile", .w = MP_UI_PX(bw + TILE_SHADOW), .h = MP_UI_PX(bh + TILE_SHADOW)) {
      MP_UI_COL(ui, "shadow-room", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .pl = MP_UI_SP_1, .pt = MP_UI_SP_1) {
        mp_ui_open(ui, "shadow", 0, ST(.w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BORDER));
        mp_ui_close(ui);
      }
      MP_UI_STACK(ui, "box", .w = MP_UI_PX(bw), .h = MP_UI_PX(bh), .bg = MP_UI_C_SURFACE,
                  .p = focused ? MP_UI_SP_1 : MP_UI_SP_0, .border = focused ? MP_UI_B_3 : MP_UI_B_0,
                  .border_color = MP_UI_C_FOCUS, .align = MP_UI_ALIGN_CENTER, .justify = MP_UI_ALIGN_CENTER) {
        if (p.image)
          mp_ui_image_element(ui, "image", p.image, MP_UI_FIT_CONTAIN, ST(.w = MP_UI_GROW(1), .h = MP_UI_GROW(1)));
        else if (p.failed)
          MP_UI_COL(ui, "notice", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .px = MP_UI_SP_1_5,
                    .align = MP_UI_ALIGN_CENTER, .justify = MP_UI_ALIGN_CENTER) {
            mp_ui_text(ui, "text", p.failed_text ? p.failed_text : "Cannot open",
                       ST(.type = MP_UI_T_XS, .fg = focused ? MP_UI_C_FG : MP_UI_C_FG_MUTED, .lines = 1,
                          .overflow = MP_UI_OVERFLOW_ELLIPSIS, .text_align = MP_UI_TEXT_CENTER));
          }
      }
    }
  }
  if (p.caption)
    mp_ui_text(ui, "caption", p.caption,
               ST(.type = MP_UI_T_SM, .fg = focused ? MP_UI_C_FG : MP_UI_C_FG_MUTED, .lines = 1,
                  .overflow = MP_UI_OVERFLOW_ELLIPSIS, .text_align = MP_UI_TEXT_CENTER));
}

/* ---- ImageViewer ---- */

bool mp_ui_image_viewer(mp_ui *ui, const char *key, bool *open, unsigned count, unsigned *index,
                        mp_ui_viewer_image_fn image, void *user, const mp_ui_image_viewer_props *props_in) {
  if (!ui || !open || !*open || !index)
    return false;
  mp_ui_image_viewer_props p;
  COPY_PROPS(mp_ui_image_viewer_props, p, props_in);
  if (!count)
    *index = 0;
  else if (*index >= count)
    *index = count - 1;
  unsigned before = *index;
  bool own_hidden = false, own_info = false;
  bool *hidden = p.hidden ? p.hidden : &own_hidden;
  mp_ui_action toggle = p.toggle && p.toggle < MP_UI_ACT_COUNT_ ? (mp_ui_action)p.toggle
                        : p.info                                  ? MP_UI_ACT_ACCEPT
                                                                  : MP_UI_ACT_INFO;
  mp_ui_open(ui, key, 0,
             ST(.dir = MP_UI_DIR_COL, .layer = MP_UI_LAYER_MODAL, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1),
                .bg = MP_UI_C_BG, .fg = MP_UI_C_FG, .type = MP_UI_T_SM));
  mp_ui_id layer = mp_ui_last_id(ui);
  if (!p.hidden) {
    bool *kept = mp_ui__state_get(ui, mp_ui__hash_bytes(layer, "hidden", 6), sizeof(bool), NULL);
    if (kept)
      hidden = kept;
  }
  bool *info_open = p.info_open ? p.info_open : &own_info;
  if (p.info && !p.info_open) {
    bool *kept = mp_ui__state_get(ui, mp_ui__hash_bytes(layer, "info", 4), sizeof(bool), NULL);
    if (kept)
      info_open = kept;
  }
  if (!p.info || !count)
    *info_open = false;
  MP_UI_STACK(ui, "view", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .focus = MP_UI_FOCUSABLE) {
    const char *browse = p.browse ? p.browse : "Browse";
    if (*index > 0)
      mp_ui_handles(ui, MP_UI_ACT_LEFT, *hidden ? NULL : browse);
    if (*index + 1 < count)
      mp_ui_handles(ui, MP_UI_ACT_RIGHT, *hidden ? NULL : browse);
    mp_ui_handles(ui, toggle, *hidden ? (p.show ? p.show : "Show") : (p.hide ? p.hide : "Hide"));
    if (p.info && count)
      mp_ui_handles(ui, MP_UI_ACT_INFO, p.info_label ? p.info_label : "Info");
    mp_ui_handles(ui, MP_UI_ACT_BACK, p.back ? p.back : "Back");
    if (mp_ui_took(ui, MP_UI_ACT_LEFT) && *index > 0)
      --*index;
    if (mp_ui_took(ui, MP_UI_ACT_RIGHT) && *index + 1 < count)
      ++*index;
    if (mp_ui_took(ui, toggle))
      *hidden = !*hidden;
    if (p.info && count && mp_ui_took(ui, MP_UI_ACT_INFO))
      *info_open = true;
    if (mp_ui_took(ui, MP_UI_ACT_BACK)) {
      *open = false;
      *info_open = false;
    }
    if (p.actions && count)
      p.actions(ui, *index, p.actions_user);

    mp_ui_viewer_image shown = {.size = sizeof(shown)};
    if (image && count)
      image(ui, *index, &shown, user);
    const mp_ui_image *picture = shown.image ? shown.image : shown.failed ? NULL : shown.preview;
    if (picture) {
      mp_ui_image_element(ui, "picture", picture, MP_UI_FIT_CONTAIN, ST(.w = MP_UI_GROW(1), .h = MP_UI_GROW(1)));
    } else if (shown.failed) {
      MP_UI_COL(ui, "failed", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .align = MP_UI_ALIGN_CENTER,
                .justify = MP_UI_ALIGN_CENTER) {
        mp_ui_text(ui, "text", p.failed_text ? p.failed_text : "This picture cannot be opened.",
                   ST(.fg = MP_UI_C_FG_MUTED, .text_align = MP_UI_TEXT_CENTER));
      }
    } else {
      mp_ui_spacer(ui, "loading");
    }
    if (!*hidden) {
      MP_UI_COL(ui, "strips", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
        /* The tray bar's row stays free; the caption and the detail share the row under it. */
        MP_UI_COL(ui, "top", .w = MP_UI_GROW(1), .bg = MP_UI_C_SCRIM) {
          mp_ui_open(ui, "tray-room", 0, ST(.w = MP_UI_GROW(1), .h = MP_UI_FIXED(MP_UI_SZ_TRAY)));
          mp_ui_close(ui);
          MP_UI_ROW(ui, "names", .w = MP_UI_GROW(1), .px = MP_UI_SP_2_5, .pb = MP_UI_SP_2_5, .gap = MP_UI_SP_4,
                    .align = MP_UI_ALIGN_END, .shrink = 1) { /* 2.15.0: as wide as the screen, the texts shrink */
            mp_ui_text(ui, "caption", shown.caption ? shown.caption : "",
                       ST(.type = MP_UI_T_MD, .lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS, .w = MP_UI_GROW(1)));
            if (shown.detail)
              /* 2.15.0: a detail longer than the strip ends in dots (it ran off the screen) */
              mp_ui_text(ui, "detail", shown.detail,
                         ST(.fg = MP_UI_C_FG_MUTED, .lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
          }
        }
        mp_ui_spacer(ui, "middle");
        MP_UI_ROW(ui, "bottom", .w = MP_UI_GROW(1), .pl = MP_UI_SP_2_5, .py = MP_UI_SP_1, .align = MP_UI_ALIGN_CENTER,
                  .bg = MP_UI_C_SCRIM) {
          if (count) {
            char position[32];
            snprintf(position, sizeof position, "%u / %u", *index + 1, count);
            mp_ui_text(ui, "position", position, ST(.fg = MP_UI_C_FG_MUTED, .lines = 1));
          }
          mp_ui_spacer(ui, "between");
          if (!*info_open) /* the drawer shows its own legends */
            mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.size = sizeof(mp_ui_legend_props),
                                                                  .layout = MP_UI_LEGEND_INLINE});
        }
      }
    }
  }
  if (p.info) {
    mp_ui_drawer_props drawer = {.size = sizeof drawer, .toggle = MP_UI_ACT_INFO};
    if (mp_ui_drawer_begin(ui, "info", info_open, &drawer)) {
      if (count)
        p.info(ui, *index, p.info_user);
      mp_ui_drawer_end(ui);
    }
  }
  mp_ui_close(ui); /* layer */
  return *index != before;
}

/* ---- Drawer (2.0.0-pre.8) ---- */

typedef struct drawer_state {
  uint64_t since; /* when it last started to open or close */
  bool shown;     /* open, or sliding out */
  bool opening;
  bool plain; /* 2.17.0: the content held nothing that takes focus last frame: Up and Down scroll it */
} drawer_state;

/* Ease-out cubic of the slide, 0..1, over MP_UI_DUR_DRAWER (2.0.0-pre.9; it was MP_UI_DUR_BASE). */
static int drawer_width(mp_ui *ui, drawer_state *st, int full) {
  int64_t ms = mp_ui_theme_duration_ms(ui->theme, MP_UI_DUR_DRAWER);
  int64_t t = (int64_t)(ui->now_us - st->since);
  if (ui->reduced_motion || ms <= 0 || t >= ms * 1000)
    return st->opening ? full : 0;
  mp_ui__wake_at(ui, ui->now_us + 16000);
  double f = (double)t / (double)(ms * 1000), e = 1.0 - (1.0 - f) * (1.0 - f) * (1.0 - f);
  return (int)((st->opening ? e : 1.0 - e) * full + 0.5);
}

bool mp_ui_drawer_begin(mp_ui *ui, const char *key, bool *open, const mp_ui_drawer_props *props_in) {
  if (!ui || !open)
    return false;
  mp_ui_drawer_props p;
  COPY_PROPS(mp_ui_drawer_props, p, props_in);
  mp_ui_id id = mp_ui_id_of(ui, key, 0);
  drawer_state *st = mp_ui__state_get(ui, mp_ui__hash_bytes(id, "drawer", 6), sizeof(drawer_state), NULL);
  if (!st)
    return false;
  if (*open != st->opening) {
    st->opening = *open;
    st->since = ui->now_us;
    if (*open)
      st->shown = true;
  }
  int full = mp_ui_theme_size(ui->theme, p.width ? p.width : MP_UI_SZ_DRAWER);
  int width = drawer_width(ui, st, full);
  if (!*open && !width) {
    st->shown = false;
    return false;
  }
  /* While it slides out it no longer holds focus (a toast layer), so focus is back with the opener at once. */
  mp_ui_open(ui, key, 0,
             ST(.dir = MP_UI_DIR_ROW, .layer = *open ? MP_UI_LAYER_MODAL : MP_UI_LAYER_TOAST, .w = MP_UI_GROW(1),
                .h = MP_UI_GROW(1), .justify = MP_UI_ALIGN_END, .fg = MP_UI_C_FG, .type = MP_UI_T_SM));
  /* At least 1 px: a 0 px width is "fit the content", which showed the whole drawer on the first frame of the
   * slide (2.0.0-pre.9 fix). */
  mp_ui_open(ui, "room", 0, ST(.dir = MP_UI_DIR_COL, .w = MP_UI_PX(width > 0 ? width : 1), .h = MP_UI_GROW(1), .clip = 1));
  mp_ui_open(ui, "panel", 0, ST(.dir = MP_UI_DIR_ROW, .w = MP_UI_PX(full), .h = MP_UI_GROW(1)));
  mp_ui_open(ui, "edge", 0, ST(.w = MP_UI_PX(2), .h = MP_UI_GROW(1), .bg = MP_UI_C_BORDER_STRONG));
  mp_ui_close(ui);
  mp_ui_open(ui, "body", 0, ST(.dir = MP_UI_DIR_COL, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_SURFACE));
  /* 2.17.0: opaque surface (was the 80% glass, through which the page's text showed behind the facts; owner) */
  /* The tray bar stays over the drawer's top. */
  mp_ui_open(ui, "tray-room", 0, ST(.w = MP_UI_GROW(1), .h = MP_UI_FIXED(MP_UI_SZ_TRAY)));
  mp_ui_close(ui);
  /* Vertical clip (2.0.0-pre.9): content taller than the room never pushes the legend off the bottom. */
  mp_ui_open(ui, "content", 0,
             ST(.dir = MP_UI_DIR_COL, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .px = MP_UI_SP_5, .gap = MP_UI_SP_2_5,
                .focus = *open ? MP_UI_FOCUSABLE : 0, .scroll = MP_UI_SCROLL_Y));
  if (*open) {
    mp_ui_focus(ui, mp_ui_last_id(ui));
    mp_ui_handles(ui, MP_UI_ACT_BACK, p.close ? p.close : "Close");
    if (p.toggle && p.toggle < MP_UI_ACT_COUNT_ && p.toggle != MP_UI_ACT_BACK)
      mp_ui_handles(ui, (mp_ui_action)p.toggle, NULL);
    if (mp_ui_took(ui, MP_UI_ACT_BACK) ||
        (p.toggle && p.toggle < MP_UI_ACT_COUNT_ && mp_ui_took(ui, (mp_ui_action)p.toggle)))
      *open = false;
    /* 2.17.0: facts taller than the drawer scroll with Up and Down (no legend) two list rows at a time, when nothing
     * in it takes focus to scroll it into view; they were cut at the bottom with no way to read them. */
    mp_ui__scroll *sc = st->plain ? mp_ui__scroll_state(ui, mp_ui_last_id(ui)) : NULL;
    if (*open && sc && sc->max > 0) {
      mp_ui_handles(ui, MP_UI_ACT_UP, NULL);
      mp_ui_handles(ui, MP_UI_ACT_DOWN, NULL);
      int step = 2 * mp_ui_theme_size(ui->theme, MP_UI_SZ_ROW_LIST) * (ui->scale > 0 ? ui->scale : 1);
      int offset = sc->offset + (mp_ui_took(ui, MP_UI_ACT_DOWN) ? step : mp_ui_took(ui, MP_UI_ACT_UP) ? -step : 0);
      sc->offset = offset < 0 ? 0 : offset > sc->max ? sc->max : offset;
    }
  }
  return true;
}

void mp_ui_drawer_end(mp_ui *ui) {
  if (!ui)
    return;
  /* 2.17.0: whether the content holds anything that takes focus (descendants follow it), for Up and Down next frame */
  int32_t content = ui->open_depth ? ui->open_stack[ui->open_depth - 1] : -1, drawer = content;
  while (drawer >= 0 && !ui->nodes[drawer].style.layer)
    drawer = ui->nodes[drawer].parent;
  if (content >= 0 && drawer >= 0) {
    bool plain = true;
    for (int32_t i = content + 1; i < ui->node_count && plain; ++i) {
      int32_t a = ui->nodes[i].parent;
      while (a >= 0 && a != content)
        a = ui->nodes[a].parent;
      if (a != content)
        break;
      if (ui->nodes[i].style.focus & MP_UI_FOCUSABLE)
        plain = false;
    }
    drawer_state *st =
        mp_ui__state_get(ui, mp_ui__hash_bytes(ui->nodes[drawer].id, "drawer", 6), sizeof(drawer_state), NULL);
    if (st)
      st->plain = plain;
  }
  mp_ui_close(ui); /* content */
  /* 2.0.0-pre.9: while it slides out the drawer no longer handles actions, so a legend bar would show the screen's
   * own legends, whose width stretched the panel and rewrapped its text. It keeps the footer's height, empty. */
  int32_t layer = ui->open_depth ? ui->open_stack[ui->open_depth - 1] : -1;
  while (layer >= 0 && !ui->nodes[layer].style.layer)
    layer = ui->nodes[layer].parent;
  if (layer >= 0 && ui->nodes[layer].style.layer != MP_UI_LAYER_MODAL) {
    mp_ui_rect last = {0};
    int h = mp_ui_element_box(ui, mp_ui_id_of(ui, "footer", 0), &last) == 0 && ui->scale > 0 ? last.h / ui->scale : 0;
    mp_ui_open(ui, "footer", 0, ST(.w = MP_UI_GROW(1), .h = MP_UI_PX(h > 0 ? h : 1)));
    mp_ui_close(ui);
  } else {
    MP_UI_ROW(ui, "footer", .w = MP_UI_GROW(1), .py = MP_UI_SP_1, .align = MP_UI_ALIGN_CENTER)
      mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.size = sizeof(mp_ui_legend_props),
                                                            .layout = MP_UI_LEGEND_INLINE});
  }
  mp_ui_close(ui); /* body */
  mp_ui_close(ui); /* panel */
  mp_ui_close(ui); /* room */
  mp_ui_close(ui); /* layer */
}

/* ---- InfoSection and InfoField (2.0.0-pre.8) ---- */

void mp_ui_info_section(mp_ui *ui, const char *key, unsigned index, const char *title) {
  if (!ui)
    return;
  mp_ui_open(ui, key, index, ST(.dir = MP_UI_DIR_COL, .w = MP_UI_GROW(1), .pt = MP_UI_SP_2));
  mp_ui_text(ui, "title", title ? title : "", ST(.type = MP_UI_T_XS, .fg = MP_UI_C_ACCENT, .lines = 1));
  mp_ui_open(ui, "rule", 0, ST(.w = MP_UI_GROW(1), .h = MP_UI_PX(1), .bg = MP_UI_C_BORDER));
  mp_ui_close(ui);
  mp_ui_close(ui);
}

/* ---- InfoTitle and InfoFact (2.0.0-pre.9) ---- */

void mp_ui_info_title(mp_ui *ui, const char *key, unsigned index, const char *title) {
  if (!ui)
    return;
  mp_ui_open(ui, key, index, ST(.dir = MP_UI_DIR_COL, .w = MP_UI_GROW(1)));
  mp_ui_text(ui, "title", title ? title : "",
             ST(.type = MP_UI_T_SM, .fg = MP_UI_C_FG, .w = MP_UI_GROW(1), .lines = 2,
                .overflow = MP_UI_OVERFLOW_ELLIPSIS));
  mp_ui_close(ui);
}

void mp_ui_info_fact(mp_ui *ui, const char *key, unsigned index, const char *label, const char *value) {
  if (!ui)
    return;
  mp_ui_open(ui, key, index, ST(.dir = MP_UI_DIR_ROW, .w = MP_UI_GROW(1), .gap = MP_UI_SP_2));
  mp_ui_text(ui, "label", label ? label : "", ST(.type = MP_UI_T_XS, .fg = MP_UI_C_FG_MUTED, .lines = 1));
  mp_ui_text(ui, "value", value ? value : "",
             ST(.type = MP_UI_T_XS, .fg = MP_UI_C_FG, .w = MP_UI_GROW(1), .lines = 1,
                .overflow = MP_UI_OVERFLOW_ELLIPSIS));
  mp_ui_close(ui);
}

/* 2.15.0: text with a line break inside every word wider than width (logical pixels), after the last letter that
 * fits, so a path or a code without spaces wraps like the rest; text itself when no word needs one (or it is longer
 * than out holds). */
/* A piece's width as the layout counts it: whole advances (2.18.1; the ink width is a pixel per scale shorter, so a
 * piece that just fitted by ink wrapped again in the layout and left a blank line). */
static int piece_px(const mp_ui *ui, const char *piece, uint8_t type) {
  int px = mp_ui__text_px(ui, piece, type);
  return px && !mp_ui__face_of(ui) ? px + mp_ui_theme_type_scale(ui->theme, type) : px;
}

static const char *break_long_words(const mp_ui *ui, const char *text, int width, uint8_t type, char *out,
                                    size_t size) {
  size_t len = text ? strlen(text) : 0;
  if (width <= 0 || !len || 2 * len + 1 > size)
    return text;
  char piece[256];
  bool changed = false;
  size_t o = 0;
  for (const char *s = text; *s;) {
    if (*s == ' ' || *s == '\n') {
      out[o++] = *s++;
      continue;
    }
    size_t word = strcspn(s, " \n");
    bool wide = word >= sizeof piece;
    if (!wide) {
      memcpy(piece, s, word);
      piece[word] = '\0';
      wide = piece_px(ui, piece, type) > width;
    }
    for (size_t start = 0; start < word;) {
      size_t fit = word;
      if (wide) { /* the longest run of whole code points from start that fits (at least one) */
        fit = start;
        for (size_t next = start; next < word;) {
          size_t after = next + 1;
          while (after < word && ((unsigned char)s[after] & 0xc0) == 0x80)
            ++after;
          if (after - start >= sizeof piece)
            break;
          memcpy(piece, s + start, after - start);
          piece[after - start] = '\0';
          if (fit > start && piece_px(ui, piece, type) > width)
            break;
          fit = next = after;
        }
      }
      memcpy(out + o, s + start, fit - start);
      o += fit - start;
      start = fit;
      if (start < word) {
        out[o++] = '\n';
        changed = true;
      }
    }
    s += word;
  }
  out[o] = '\0';
  return changed ? out : text;
}

void mp_ui_info_field(mp_ui *ui, const char *key, unsigned index, const char *label, const char *value) {
  if (!ui)
    return;
  /* 2.15.0: a value word wider than the field (a path, a code) breaks between letters; the field takes its parent's
   * width (shrink) so the last layout's box is the room, and the first frame lays out once more to know it. It
   * stretched the field to the word's width. */
  const char *shown = value ? value : "";
  char broken[1024];
  mp_ui_rect box;
  if (mp_ui_element_box(ui, mp_ui_id_of(ui, key, index), &box) == 0)
    shown = break_long_words(ui, shown, box.w / (ui->scale > 0 ? ui->scale : 1), MP_UI_T_SM, broken, sizeof broken);
  else if (*shown)
    mp_ui__wake_at(ui, ui->now_us + 1);
  mp_ui_open(ui, key, index, ST(.dir = MP_UI_DIR_COL, .w = MP_UI_GROW(1), .shrink = 1));
  mp_ui_text(ui, "label", label ? label : "", ST(.type = MP_UI_T_XS, .fg = MP_UI_C_FG_MUTED, .lines = 1));
  mp_ui_text(ui, "value", shown, ST(.type = MP_UI_T_SM, .fg = MP_UI_C_FG, .w = MP_UI_GROW(1)));
  mp_ui_close(ui);
}
