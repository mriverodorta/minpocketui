/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Step page (2.10.0, MP_UI_FEATURE_STEP_PAGE): a full-screen page of a short sequence: header, a centred column, the
 * screen's body, and a footer with the step dots and the legend bar (proposal 0017).
 * 2.13.0: picture_icon, a UI 2 icon drawn large as the picture.
 * 2.11.0: a fixed frame. The header stays at the top and the footer at the bottom; the column and the body share the
 * space between them and can never push either (the middle clips), and the body is a scrolling region that keeps the
 * focused row in view. 2.10.0 let a long body grow the page past the screen, taking the footer with it. */
#include "components-internal.h"

#include <string.h>

#define MAX_LINES 8

typedef struct page_state {
  bool body_focus; /* the body held something focusable on the last declaration */
  bool refocus;    /* focus the page itself on the next declaration (its body lost what it could focus) */
} page_state;

/* The page being declared (begin to end); pages do not nest. */
typedef struct page_frame {
  mp_ui *ui;
  mp_ui_id page, body;
  page_state *st;
  uint8_t steps, step;
  bool region; /* the body is its own scrolling region (props.body) */
} page_frame;
static page_frame current;

static uint8_t line_type(uint8_t type) {
  return type == MP_UI_T_SM || type == MP_UI_T_LG || type == MP_UI_T_XL || type == MP_UI_T_2XL ? type : MP_UI_T_MD;
}

mp_ui_step_event mp_ui_step_page_begin(mp_ui *ui, const char *key, const mp_ui_step_page_props *props_in) {
  if (!ui || !key)
    return MP_UI_STEP_NONE;
  mp_ui_step_page_props p = {0};
  if (props_in)
    memcpy(&p, props_in, props_in->size && props_in->size < sizeof(p) ? props_in->size : sizeof(p));
  mp_ui_id page = mp_ui_id_of(ui, key, 0);
  bool created = false;
  page_state *st = mp_ui__state_get(ui, mp_ui__hash_bytes(page, "step-page", 9), sizeof(page_state), &created);
  static page_state spare;
  if (!st) {
    spare = (page_state){0};
    st = &spare;
  }
  bool header = p.icon || p.icon_image;
  mp_ui_step_event event = MP_UI_STEP_NONE;

  /* The page holds focus only while its body has nothing focusable (a wrapping page must not land on itself). */
  mp_ui_open(ui, key, 0,
             ST(.dir = MP_UI_DIR_COL, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
                .type = MP_UI_T_MD,
                .focus = MP_UI_FOCUS_GROUP | MP_UI_FOCUS_WRAP | (st->body_focus ? 0 : MP_UI_FOCUSABLE)));
  if (p.back)
    mp_ui_handles(ui, MP_UI_ACT_BACK, p.back);
  if (p.info)
    mp_ui_handles(ui, MP_UI_ACT_INFO, p.info);
  if (p.accept)
    mp_ui_handles(ui, MP_UI_ACT_ACCEPT, p.accept);
  if (p.back && mp_ui_took(ui, MP_UI_ACT_BACK))
    event = MP_UI_STEP_BACK;
  if (p.info && mp_ui_took(ui, MP_UI_ACT_INFO))
    event = MP_UI_STEP_INFO;
  if (p.accept && mp_ui_took(ui, MP_UI_ACT_ACCEPT))
    event = MP_UI_STEP_ACCEPT;
  if (created || (st->refocus && !st->body_focus)) {
    st->refocus = false;
    mp_ui_focus(ui, page);
  }

  if (header) {
    MP_UI_ROW(ui, "header", .w = MP_UI_GROW(1), .px = MP_UI_SP_12, .pt = MP_UI_SP_10, .align = MP_UI_ALIGN_CENTER,
              .gap = MP_UI_SP_3) {
      if (p.icon_image)
        mp_ui_image_element(ui, "icon", p.icon_image, MP_UI_FIT_CONTAIN, NULL);
      else /* 2.13.0: as tall as the title's capitals and centred on them */
        mp_ui__icon_beside(ui, "icon", p.icon, MP_UI_T_LG, MP_UI_C_INFO);
      if (p.title && *p.title)
        mp_ui_text(ui, "title", p.title,
                   ST(.type = MP_UI_T_LG, .fg = MP_UI_C_INFO, .lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
    }
  }
  /* The middle: everything between the header and the footer. It takes the space left and clips, so nothing in it
   * can push the footer (or the page) off the screen. */
  mp_ui_open(ui, "middle", 0,
             ST(.dir = MP_UI_DIR_COL, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .px = header ? MP_UI_SP_12 : MP_UI_SP_0,
                .pt = header ? MP_UI_SP_3 : MP_UI_SP_0, .gap = MP_UI_SP_3, .clip = 1));
  mp_ui_id body = mp_ui_last_id(ui);
  /* The column: logo, title (no header), busy dots, picture, lines, status. */
  MP_UI_COL(ui, "column", .w = MP_UI_GROW(1), .h = p.body ? MP_UI_FIT : MP_UI_GROW(1), .align = MP_UI_ALIGN_CENTER,
            .justify = MP_UI_ALIGN_CENTER, .gap = MP_UI_SP_4, .py = p.body ? MP_UI_SP_4 : MP_UI_SP_0) {
    if (p.logo && !p.body)
      mp_ui_image_element(ui, "logo", p.logo, MP_UI_FIT_CONTAIN, NULL);
    if (p.title && *p.title && !header)
      mp_ui_text(ui, "title", p.title, ST(.type = MP_UI_T_LG, .text_align = MP_UI_TEXT_CENTER));
    if (p.busy)
      mp_ui_step_dots(ui, "busy", &(mp_ui_step_dots_props){.size = sizeof(mp_ui_step_dots_props),
                                                          .mode = MP_UI_STEP_DOTS_BUSY});
    if (p.picture_icon) /* 2.13.0: 8 times the 24 px icon grid, whole pixels at every UI scale */
      mp_ui_icon(ui, "picture", p.picture_icon,
                 ST(.w = MP_UI_PX(192), .h = MP_UI_PX(192), .fg = p.picture_tone ? p.picture_tone : MP_UI_C_FG,
                    .icon_fit = 1));
    else if (p.picture)
      mp_ui_image_element(ui, "picture", p.picture, MP_UI_FIT_CONTAIN, NULL);
    unsigned lines = p.lines ? (p.line_count < MAX_LINES ? p.line_count : MAX_LINES) : 0;
    unsigned beside = p.lines_beside > 1 ? (p.lines_beside < lines ? p.lines_beside : lines) : 0;
    if (beside) /* side by side on the last row of their letters: the row is aligned at the end */
      mp_ui_open(ui, "beside", 0,
                 ST(.dir = MP_UI_DIR_ROW, .w = MP_UI_FIT, .gap = MP_UI_SP_6, .align = MP_UI_ALIGN_END));
    for (unsigned i = 0; i < lines; ++i) {
      const mp_ui_step_line *l = &p.lines[i];
      if (beside && i == beside)
        mp_ui_close(ui); /* beside */
      if (!l->text || !*l->text)
        continue;
      mp_ui_open(ui, "line", i, ST(.w = MP_UI_FIT));
      mp_ui_text(ui, "text", l->text,
                 ST(.type = line_type(l->type), .fg = l->tone ? l->tone : MP_UI_C_FG, .text_align = MP_UI_TEXT_CENTER));
      mp_ui_close(ui);
    }
    if (beside && beside == lines)
      mp_ui_close(ui); /* beside */
    if (p.status && *p.status)
      mp_ui_text(ui, "status", p.status, ST(.type = MP_UI_T_SM, .fg = MP_UI_C_FG_SUBTLE));
  }
  /* The body: one scrolling region under the column, as tall as the space left; the rows, list or cards the screen
   * declares go in it and scroll to keep focus in view. */
  if (p.body) {
    mp_ui_open(ui, "body", 0,
               ST(.dir = MP_UI_DIR_COL, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .gap = MP_UI_SP_3,
                  .scroll = MP_UI_SCROLL_Y));
    body = mp_ui_last_id(ui);
  }
  current = (page_frame){ui, page, body, st, p.steps, p.step, p.body};
  return event;
}

/* Whether a node under the body (in the page's layer) can hold focus. */
static bool body_focusable(mp_ui *ui, mp_ui_id body) {
  int32_t b = mp_ui__find_node(ui, body);
  if (b < 0)
    return false;
  for (int32_t i = b + 1; i < ui->node_count; ++i) { /* descendants follow their ancestor */
    int32_t a = ui->nodes[i].parent;
    while (a >= 0 && a != b)
      a = ui->nodes[a].parent;
    if (a != b)
      break;
    if ((ui->nodes[i].style.focus & MP_UI_FOCUSABLE) && !mp_ui__in_layer(ui, i))
      return true;
  }
  return false;
}

void mp_ui_step_page_end(mp_ui *ui) {
  if (!ui || current.ui != ui)
    return;
  page_frame f = current;
  current.ui = NULL;
  bool focus_body = body_focusable(ui, f.body);
  if (f.region)
    mp_ui_close(ui); /* body */
  mp_ui_close(ui); /* middle */
  /* 2.15.0: the legend bar holds its whole line (40 px, was 32 with 8 below it): 8 less padding under the footer,
   * and the dots keep their place, centred on the bar's first 32 pixels. */
  MP_UI_ROW(ui, "footer", .w = MP_UI_GROW(1), .px = MP_UI_SP_12, .pb = MP_UI_SP_6,
            .align = MP_UI_ALIGN_START) {
    if (f.steps)
      MP_UI_ROW(ui, "dots", .h = MP_UI_PX(32), .align = MP_UI_ALIGN_CENTER) {
        mp_ui_step_dots(ui, "steps", &(mp_ui_step_dots_props){.size = sizeof(mp_ui_step_dots_props),
                                                             .mode = MP_UI_STEP_DOTS_STEPS, .count = f.steps,
                                                             .current = f.step});
      }
    mp_ui_spacer(ui, "space");
    mp_ui_legend_bar(ui, "legend", NULL);
  }
  mp_ui_close(ui); /* page */
  /* Focus on the page itself moves into a body that now has something to focus (a list that appears after a scan);
   * a body that lost it hands focus back to the page. */
  if (focus_body && mp_ui_focused(ui) == f.page)
    mp_ui_focus(ui, f.body);
  if (focus_body != f.st->body_focus) {
    f.st->body_focus = focus_body;
    f.st->refocus = !focus_body;
    ui->declare_changed = true; /* declare again: the page's own focusability changes */
  }
}
