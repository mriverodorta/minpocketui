/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Task switcher: the open applications as a row of icons, as the MinPocket task manager. */
#include "components-internal.h"

#include <stdio.h>
#include <string.h>

/* The v1 sizes: 80 cells 12 apart, 56 icons, a 3 pixel focus frame; 600 wide, 760 with task-manager actions. */
enum { CELL = 80, CELL_GAP = 12, ICON = 56, FRAME = 3, WIDTH = 600, MANAGER_WIDTH = 760, PAGE_MAX = 32 };

static mp_ui_task task_at(const mp_ui_task *tasks, unsigned i) {
  mp_ui_task t = {0};
  memcpy(&t, &tasks[i], tasks[i].size && tasks[i].size < sizeof(t) ? tasks[i].size : sizeof(t));
  return t;
}

static const char *accept_label(const mp_ui_task_switcher_props *p, const mp_ui_task *t) {
  const char *label = t->accept ? t->accept : p->accept;
  return label && label[0] ? label : NULL;
}

/* Visible bounds of an icon with alpha, so artwork with transparent padding matches artwork without it. */
static bool ink_bounds(const mp_ui_image *image, int *x, int *y, int *w, int *h) {
  int stride = image->stride ? image->stride : image->width, left = image->width, top = image->height, right = 0,
      bottom = 0;
  for (int row = 0; row < image->height; ++row)
    for (int col = 0; col < image->width; ++col)
      if (image->pixels[(size_t)row * (size_t)stride + (size_t)col] >> 24) {
        left = col < left ? col : left, right = col + 1 > right ? col + 1 : right;
        top = row < top ? row : top, bottom = row + 1 > bottom ? row + 1 : bottom;
      }
  if (right <= left)
    return false;
  *x = left, *y = top, *w = right - left, *h = bottom - top;
  return true;
}

static void cell_icon(mp_ui *ui, const mp_ui_task *t) {
  const mp_ui_image *image = t->icon;
  int x, y, w, h;
  if (image && image->pixels && image->width > 0 && image->height > 0 && image->width <= 1024 &&
      image->height <= 1024 && ink_bounds(image, &x, &y, &w, &h)) {
    int stride = image->stride ? image->stride : image->width;
    mp_ui_image cropped = *image;
    cropped.size = sizeof(cropped);
    cropped.pixels = image->pixels + (size_t)y * (size_t)stride + (size_t)x;
    cropped.width = w, cropped.height = h, cropped.stride = stride;
    int dw, dh;
    if (w <= ICON && h <= ICON) { /* whole multiples keep pixel art crisp */
      int f = ICON / w < ICON / h ? ICON / w : ICON / h;
      dw = w * f, dh = h * f;
    } else if (w >= h) {
      dw = ICON, dh = h * ICON / w > 0 ? h * ICON / w : 1;
    } else {
      dh = ICON, dw = w * ICON / h > 0 ? w * ICON / h : 1;
    }
    mp_ui_image_element(ui, "icon", &cropped, MP_UI_FIT_STRETCH, ST(.w = MP_UI_PX(dw), .h = MP_UI_PX(dh)));
    return;
  }
  char initial[2] = {t->title && t->title[0] ? t->title[0] : '?', 0};
  mp_ui_text(ui, "initial", initial, ST(.type = MP_UI_T_XL, .lines = 1));
}

int mp_ui_task_switcher(mp_ui *ui, const char *key, bool *open, unsigned *selected, const mp_ui_task *tasks,
                        unsigned count, const mp_ui_task_switcher_props *props) {
  if (!ui || !open || !*open || !selected || !tasks || !count)
    return MP_UI_TASK_NONE;
  mp_ui_task_switcher_props p = {0};
  if (props)
    memcpy(&p, props, props->size && props->size < sizeof(p) ? props->size : sizeof(p));
  if (*selected >= count)
    *selected = 0;
  mp_ui_task t = task_at(tasks, *selected);
  int result = MP_UI_TASK_NONE;
  bool manager = p.stop || p.force;
  int pad = mp_ui_theme_space(ui->theme, MP_UI_SP_6);
  int width = ui->width - 2 * pad;
  if (width > (manager ? MANAGER_WIDTH : WIDTH))
    width = manager ? MANAGER_WIDTH : WIDTH;
  unsigned visible = (unsigned)(width - 2 * pad + CELL_GAP) / (CELL + CELL_GAP);
  visible = visible < 1 ? 1 : visible > PAGE_MAX ? PAGE_MAX : visible;

  mp_ui__overlay_open(ui, key, p.backdrop);
  MP_UI_COL(ui, "panel", .w = MP_UI_PX(width), .p = MP_UI_SP_6, .gap = MP_UI_SP_5, .align = MP_UI_ALIGN_CENTER,
            .bg = MP_UI_C_SURFACE, .border = MP_UI_B_1, .border_color = MP_UI_C_BORDER, .focus = MP_UI_FOCUSABLE) {
    static const uint8_t moves[4] = {MP_UI_ACT_LEFT, MP_UI_ACT_UP, MP_UI_ACT_RIGHT, MP_UI_ACT_DOWN};
    for (unsigned i = 0; i < 4; ++i) {
      mp_ui_handles(ui, (mp_ui_action)moves[i], NULL);
      if (mp_ui_took(ui, (mp_ui_action)moves[i]) && count > 1) {
        *selected = i < 2 ? (*selected + count - 1) % count : (*selected + 1) % count;
        mp_ui_invalidate(ui);
      }
    }
    const char *accept = accept_label(&p, &t);
    bool close = p.close && (t.flags & MP_UI_TASK_CLOSABLE), stop = p.stop && (t.flags & MP_UI_TASK_STOPPABLE),
         force = p.force && (t.flags & MP_UI_TASK_FORCEABLE);
    mp_ui_handles(ui, MP_UI_ACT_ACCEPT, NULL);
    mp_ui_handles(ui, MP_UI_ACT_SECONDARY, NULL);
    mp_ui_handles(ui, MP_UI_ACT_INFO, NULL);
    mp_ui_handles(ui, MP_UI_ACT_BACK, NULL);
    if (mp_ui_took(ui, MP_UI_ACT_ACCEPT) && accept)
      result = MP_UI_TASK_SWITCH;
    if (mp_ui_took(ui, MP_UI_ACT_SECONDARY))
      result = p.select_held ? (force ? MP_UI_TASK_FORCE : MP_UI_TASK_NONE) : (close ? MP_UI_TASK_CLOSE : MP_UI_TASK_NONE);
    if (mp_ui_took(ui, MP_UI_ACT_INFO) && stop)
      result = MP_UI_TASK_STOP;
    if (mp_ui_took(ui, MP_UI_ACT_BACK) && p.back) {
      result = MP_UI_TASK_BACK;
      *open = false;
    }

    /* The selected task's name, with its state in parentheses. */
    const char *name = t.title && t.title[0] ? t.title : p.title ? p.title : "";
    char titled[192];
    if (t.status && t.status[0]) {
      snprintf(titled, sizeof titled, "%s (%s)", name, t.status);
      name = titled;
    }
    mp_ui_text(ui, "name", name, ST(.lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS));

    /* One page of whole cells: the page holding the selection, with a bar on a side that has more. */
    unsigned first = *selected / visible * visible;
    if (count > visible && first + visible > count)
      first = count - visible; /* 2.15.0: the last page is full, ending at the last task (it showed only that one) */
    unsigned shown = count - first < visible ? count - first : visible;
    MP_UI_ROW(ui, "row", .w = MP_UI_GROW(1), .h = MP_UI_PX(CELL), .justify = MP_UI_ALIGN_CENTER,
              .align = MP_UI_ALIGN_CENTER) {
      MP_UI_BOX(ui, "before", .w = MP_UI_PX(4), .h = MP_UI_PX(24), .bg = first ? MP_UI_C_FG_MUTED : 0) {}
      mp_ui_spacer(ui, "left");
      MP_UI_ROW(ui, "cells", .gap = MP_UI_SP_3 /* CELL_GAP */, .align = MP_UI_ALIGN_CENTER) {
        for (unsigned i = 0; i < shown; ++i) {
          mp_ui_task cell = task_at(tasks, first + i);
          bool lit = first + i == *selected;
          mp_ui_open(ui, "cell", first + i,
                     ST(.w = MP_UI_PX(CELL), .h = MP_UI_PX(CELL), .align = MP_UI_ALIGN_CENTER,
                        .justify = MP_UI_ALIGN_CENTER, .bg = lit ? MP_UI_C_SELECTION : 0,
                        .border = lit ? MP_UI_B_3 : 0, .border_color = MP_UI_C_FOCUS,
                        .transition = MP_UI__FOCUS_SPRING));
          cell_icon(ui, &cell);
          mp_ui_close(ui);
        }
      }
      mp_ui_spacer(ui, "right");
      MP_UI_BOX(ui, "after", .w = MP_UI_PX(4), .h = MP_UI_PX(24),
                .bg = first + shown < count ? MP_UI_C_FG_MUTED : 0) {}
    }

    MP_UI_ROW(ui, "legends", .w = MP_UI_GROW(1), .gap = MP_UI_SP_6, .justify = MP_UI_ALIGN_END,
              .align = MP_UI_ALIGN_CENTER) {
      if (accept)
        mp_ui__legend(ui, "legend", 0, mp_ui_action_glyph(ui, MP_UI_ACT_ACCEPT), 0, accept);
      if (close)
        mp_ui__legend(ui, "legend", 1, mp_ui_action_glyph(ui, MP_UI_ACT_SECONDARY), 0, p.close);
      if (stop)
        mp_ui__legend(ui, "legend", 2, mp_ui_action_glyph(ui, MP_UI_ACT_INFO), 0, p.stop);
      if (force)
        mp_ui__legend(ui, "legend", 3, MP_UI_GLYPH_SELECT, mp_ui_action_glyph(ui, MP_UI_ACT_SECONDARY), p.force);
      if (p.back)
        mp_ui__legend(ui, "legend", 4, mp_ui_action_glyph(ui, MP_UI_ACT_BACK), 0, p.back);
    }
  }
  mp_ui__overlay_close(ui, p.backdrop);
  return result;
}
