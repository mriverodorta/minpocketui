/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Collections: List (virtualised), ListItem, EmptyState, Progress, Spinner, Pane and Screen. */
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

static unsigned rows_that_fit(const mp_ui *ui, mp_ui_id rows_id, int row_px, int gap_px) {
  mp_ui_rect box;
  if (mp_ui_element_box(ui, rows_id, &box) != 0 || box.h <= 0)
    return 0;
  int h = box.h / (ui->scale > 0 ? ui->scale : 1);
  int n = (h + gap_px) / (row_px + gap_px);
  return n > 0 ? (unsigned)n : 1;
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

  /* Rows that fit, from the last layout. The rows are not clipped (a clipped box would not fit them to its width), so
   * before the list has been laid out once it declares none and asks to be declared again right away: the first
   * frame shows the list empty for one step. */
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
  unsigned before = *focused;
  bool lit = mp_ui_has_focus(ui, id, true);
  bool accepted = false;

  mp_ui_open(ui, key, 0, ST(.dir = MP_UI_DIR_ROW, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .focus = MP_UI_FOCUSABLE));
  if (count) {
    if (p.wrap || *focused > 0)
      mp_ui_handles(ui, MP_UI_ACT_UP, NULL);
    if (p.wrap || *focused + 1 < count)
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
    if (mp_ui_took(ui, MP_UI_ACT_UP))
      *focused = *focused > 0 ? *focused - 1 : count - 1;
    if (mp_ui_took(ui, MP_UI_ACT_DOWN))
      *focused = *focused + 1 < count ? *focused + 1 : 0;
    if (p.pages && mp_ui_took(ui, page_prev))
      *focused = *focused > fit ? *focused - fit : 0;
    if (p.pages && mp_ui_took(ui, page_next))
      *focused = *focused + fit < count ? *focused + fit : count - 1;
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

  mp_ui_open(ui, "rows", 0, ST(.dir = MP_UI_DIR_COL, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .gap = p.gap));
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
    mp_ui_icon(ui, "check", MP_UI_ICON_CHECK, ST(.fg = MP_UI_C_SUCCESS));
  else if (p.image)
    mp_ui_image_element(ui, "image", p.image, MP_UI_FIT_CONTAIN,
                        ST(.w = MP_UI_FIXED(MP_UI_SZ_ICON_SM), .h = MP_UI_FIXED(MP_UI_SZ_ICON_SM)));
  else if (p.icon)
    mp_ui_icon(ui, "icon", p.icon, ST(.fg = icon_ink));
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
  mp_ui_open(ui, key, 0,
             ST(.dir = MP_UI_DIR_COL, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .p = MP_UI_SP_2_5, .gap = MP_UI_SP_2,
                .bg = MP_UI_C_BG, .fg = MP_UI_C_FG, .type = MP_UI_T_SM));
  mp_ui_text(ui, "title", p.title ? p.title : "",
             ST(.type = MP_UI_T_LG, .fg = MP_UI_C_ACCENT, .lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
  mp_ui_open(ui, "content", 0, ST(.dir = MP_UI_DIR_ROW, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .gap = MP_UI_SP_2_5));
}

void mp_ui_screen_end(mp_ui *ui, const char *status) {
  if (!ui)
    return;
  mp_ui_close(ui); /* content */
  mp_ui_text(ui, "status", status ? status : "",
             ST(.type = MP_UI_T_SM, .fg = MP_UI_C_FG_MUTED, .lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
  mp_ui_legend_bar(ui, "legend", NULL);
  mp_ui_close(ui); /* screen */
}
