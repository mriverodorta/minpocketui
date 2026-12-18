/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Layout check (2.11.0, MP_UI_FEATURE_LAYOUT_CHECK): elements the last layout put outside a parent that neither clips
 * nor scrolls, or whose visible part leaves the output. A screen that grows past its frame (a body pushing the footer
 * down) shows up here before anyone sees it on a device. */
#include "internal.h"
#include "core/canvas.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint8_t mp_ui__layout_check_mode(const char *value) {
  if (!value || !*value || !strcmp(value, "0"))
    return 0;
  return !strcmp(value, "abort") ? 2 : !strcmp(value, "dump") ? 3 : 1;
}

static bool inside_rect(mp_ui_rect in, mp_ui_rect out) {
  return in.x >= out.x && in.y >= out.y && in.x + in.w <= out.x + out.w && in.y + in.h <= out.y + out.h;
}

static mp_ui_rect intersect(mp_ui_rect a, mp_ui_rect b) {
  int x0 = a.x > b.x ? a.x : b.x, y0 = a.y > b.y ? a.y : b.y;
  int x1 = a.x + a.w < b.x + b.w ? a.x + a.w : b.x + b.w, y1 = a.y + a.h < b.y + b.h ? a.y + a.h : b.y + b.h;
  return (mp_ui_rect){x0, y0, x1 > x0 ? x1 - x0 : 0, y1 > y0 ? y1 - y0 : 0};
}

const char *mp_ui__layout_issue_name(uint8_t kind) {
  return kind == MP_UI_LAYOUT_OUTSIDE_PARENT ? "outside-parent"
         : kind == MP_UI_LAYOUT_OUTSIDE_SCREEN ? "outside-screen"
         : kind == MP_UI_LAYOUT_ICON_TEXT      ? "icon-text"
         : kind == MP_UI_LAYOUT_TEXT_CUT       ? "text-cut"
                                               : "overlap";
}

static bool clips(const mp_ui__node *n) { return n->style.clip || n->style.scroll; }

/* "root/page/body#2/r5": the keys from the root, cut at the front with "..." when long. */
static void path_of(const mp_ui *ui, int32_t i, char *out, size_t size) {
  char parts[24][28];
  int count = 0;
  for (int32_t k = i; k >= 0 && count < 24; k = ui->nodes[k].parent, ++count) {
    const mp_ui__node *n = &ui->nodes[k];
    char number[12] = "";
    if (n->index)
      snprintf(number, sizeof number, "#%u", (unsigned)(n->index % 1000000u));
    size_t len = strnlen(n->key, sizeof n->key - 1);
    if (!len)
      memcpy(parts[count], "?", 2);
    else {
      memcpy(parts[count], n->key, len);
      parts[count][len] = '\0';
    }
    strncat(parts[count], number, sizeof parts[count] - strlen(parts[count]) - 1);
  }
  size_t used = 0;
  out[0] = '\0';
  int first = count - 1;
  /* drop leading parts until the rest fits */
  for (;;) {
    size_t need = first < count - 1 ? 4 : 0;
    for (int p = first; p >= 0; --p)
      need += strlen(parts[p]) + (p ? 1 : 0);
    if (need < size || first == 0)
      break;
    --first;
  }
  if (first < count - 1)
    used += (size_t)snprintf(out, size, ".../");
  for (int p = first; p >= 0 && used < size; --p)
    used += (size_t)snprintf(out + used, size - used, "%s%s", parts[p], p ? "/" : "");
}

static mp_ui_rect unite(mp_ui_rect a, mp_ui_rect b) {
  if (a.w <= 0 || a.h <= 0)
    return b;
  if (b.w <= 0 || b.h <= 0)
    return a;
  int x0 = a.x < b.x ? a.x : b.x, y0 = a.y < b.y ? a.y : b.y;
  int x1 = a.x + a.w > b.x + b.w ? a.x + a.w : b.x + b.w, y1 = a.y + a.h > b.y + b.h ? a.y + a.h : b.y + b.h;
  return (mp_ui_rect){x0, y0, x1 - x0, y1 - y0};
}

/* Whether the element paints its own box (a fill, a border, a picture, an icon or a canvas): then its box is what is
 * seen; otherwise what is seen is its text's letters or its children. */
static bool paints(const mp_ui__node *n) {
  return n->style.bg || (n->style.bg_argb >> 24) || n->style.border || n->kind == MP_UI__NODE_IMAGE ||
         n->kind == MP_UI__NODE_ICON || n->kind == MP_UI__NODE_CANVAS;
}

/* The letters of a text box: a Monogram line is 12 rows of which the capitals and x-height take rows 3 to 9 and
 * descenders reach row 10, so the rows above 3 and below 11 are line spacing, not ink. */
static mp_ui_rect letters(const mp_ui *ui, const mp_ui__node *n, mp_ui_rect box) {
  int s = mp_ui__type_scale(ui, n->type);
  int rows = n->line_rows ? n->line_rows : 12;
  if (s <= 0 || box.h < rows * s)
    return box;
  int top = 3 * s, bottom = rows > 11 ? (rows - 11) * s : 0;
  return (mp_ui_rect){box.x, box.y + top, box.w, box.h - top - bottom};
}

/* 2.13.0: the icon an element shows, when it is an icon (MP_UI_ICON_*) or a box holding only one; -1 otherwise. */
static int32_t icon_of(const mp_ui *ui, int32_t i) {
  const mp_ui__node *n = &ui->nodes[i];
  if (n->kind == MP_UI__NODE_ICON)
    return n->icon && n->icon < MP_UI_GLYPH_A ? i : -1;
  if (n->kind == MP_UI__NODE_BOX && n->first >= 0 && ui->nodes[n->first].next < 0 && !paints(n))
    return icon_of(ui, n->first);
  return -1;
}

/* 2.13.0: the capitals of a one-line text box (empty when the text is not one line in the standard line). */
static mp_ui_rect capitals(const mp_ui *ui, const mp_ui__node *n, mp_ui_rect box) {
  if (n->kind != MP_UI__NODE_TEXT || n->text_len <= 0 || (n->line_rows && n->line_rows != 12))
    return (mp_ui_rect){0, 0, 0, 0};
  int s = mp_ui__type_scale(ui, n->type), baseline = 0;
  const mp_ui_text_face *face = mp_ui__has_face(&ui->face) && !n->builtin_glyphs ? &ui->face : NULL;
  int cell = mp_ui__face_cell(face, s, &baseline), cap = MP_UI__CAP_ROWS * s;
  if (box.h > cell + ui->scale)
    return (mp_ui_rect){0, 0, 0, 0};
  return (mp_ui_rect){box.x, box.y + baseline - cap, box.w, cap};
}

/* 2.13.0: whether an icon breaks the icon-beside-text rule against the text next to it in a row; *room = the capitals. */
static bool icon_text_off(const mp_ui *ui, int32_t i, const mp_ui_rect *box, const bool *found, mp_ui_rect *room) {
  const mp_ui__node *n = &ui->nodes[i];
  int32_t p = n->parent;
  if (p < 0 || ui->nodes[p].style.dir != MP_UI_DIR_ROW || ui->nodes[p].kind == MP_UI__NODE_STACK ||
      n->style.position != MP_UI_POS_FLOW)
    return false;
  int32_t icon = icon_of(ui, i);
  if (icon < 0 || !found[icon] || box[icon].h <= 0)
    return false;
  int32_t prev = -1;
  for (int32_t k = ui->nodes[p].first; k >= 0 && k != i; k = ui->nodes[k].next)
    prev = k;
  const int32_t sides[2] = {n->next, prev};
  for (int side = 0; side < 2; ++side) {
    int32_t t = sides[side];
    if (t < 0 || !found[t] || ui->nodes[t].style.position != MP_UI_POS_FLOW)
      continue;
    mp_ui_rect caps = capitals(ui, &ui->nodes[t], box[t]);
    if (caps.h <= 0)
      continue;
    int edge = (caps.h * 6 + 2) / 5, tolerance = ui->scale > 0 ? ui->scale : 1;
    int middle2 = 2 * box[icon].y + box[icon].h, caps2 = 2 * caps.y + caps.h;
    int dh = box[icon].h - edge, dm = middle2 - caps2;
    if (dh < -tolerance || dh > tolerance || dm < -2 * tolerance || dm > 2 * tolerance) {
      *room = caps;
      return true;
    }
    return false;
  }
  return false;
}

/* 2.15.0: the width a one-line text without an ellipsis draws, as the layout measures its letters, when that is more
 * than its box (the layout narrowed the box, the letters still run on); 0 otherwise. A text that asks to be clipped
 * (.shrink or .clip) is left alone. */
static int run_on(const mp_ui *ui, const mp_ui__node *n, mp_ui_rect box) {
  if (n->kind != MP_UI__NODE_TEXT || n->text_len <= 0 || !n->text || n->style.lines != 1 ||
      n->style.overflow != MP_UI_OVERFLOW_CLIP || n->style.shrink || n->style.clip)
    return 0;
  int s = mp_ui__type_scale(ui, n->type);
  const mp_ui_text_face *face = mp_ui__node_face(ui, n);
  int width = 0;
  if (face)
    width = mp_ui__face_width(face, n->text, n->text_len, s);
  else
    for (int32_t k = 0; k < n->text_len; ++k)
      width += ((unsigned char)n->text[k] & 0xc0) != 0x80 ? MP_UI__GLYPH_ADVANCE * s : 0;
  width -= s; /* the last letter's blank column */
  return width > box.w ? width : 0;
}

int mp_ui_layout_issues(const mp_ui *ui, mp_ui_layout_issue *out, int max) {
  if (!ui || ui->node_count <= 0)
    return 0;
  if (!out)
    max = 0;
  int32_t count = ui->node_count;
  mp_ui_rect *box = malloc(sizeof(mp_ui_rect) * (size_t)count * 3);
  bool *found = calloc((size_t)count, 2);
  if (!box || !found) {
    free(box);
    free(found);
    return 0;
  }
  mp_ui_rect *view = box + count; /* where the element's children can be seen: its ancestors' clips */
  mp_ui_rect *seen = box + 2 * count; /* what the element shows: its box, its letters, or its children's */
  bool *off = found + count;          /* the element was reported outside the output */
  const mp_ui_rect screen = {0, 0, ui->width * ui->scale, ui->height * ui->scale};
  const mp_ui_rect all = {-1000000, -1000000, 2000000, 2000000};
  for (int32_t i = 0; i < count; ++i) {
    found[i] = mp_layout__element_box(ui->layout, ui->nodes[i].id, &box[i]) == 0;
    seen[i] = (mp_ui_rect){0, 0, 0, 0};
  }
  /* Children come after their parent: walk back to gather what each element shows. A clipping element shows at most
   * its box; floating children (positioned, or in a stack, or a layer) are not part of their parent's look. */
  for (int32_t i = count - 1; i >= 0; --i) {
    const mp_ui__node *n = &ui->nodes[i];
    if (!found[i] || box[i].w <= 0 || box[i].h <= 0 || n->kind == MP_UI__NODE_SPACER) {
      seen[i] = (mp_ui_rect){0, 0, 0, 0};
      continue;
    }
    if (paints(n))
      seen[i] = box[i];
    else if (n->kind == MP_UI__NODE_TEXT) {
      seen[i] = n->text_len > 0 ? letters(ui, n, box[i]) : (mp_ui_rect){0, 0, 0, 0};
      int wide = seen[i].w > 0 ? run_on(ui, n, box[i]) : 0;
      if (wide) /* 2.15.0: the letters as drawn, past the narrowed box */
        seen[i].w = wide;
    }
    if (clips(n) && seen[i].w > 0)
      seen[i] = intersect(seen[i], box[i]);
    int32_t p = n->parent;
    if (p >= 0 && seen[i].w > 0 && n->style.position == MP_UI_POS_FLOW && !n->style.layer &&
        ui->nodes[p].kind != MP_UI__NODE_STACK && !paints(&ui->nodes[p]))
      seen[p] = unite(seen[p], clips(&ui->nodes[p]) ? intersect(seen[i], box[p]) : seen[i]);
  }
  int issues = 0;
  for (int32_t i = 0; i < count; ++i) { /* parents come before their children */
    const mp_ui__node *n = &ui->nodes[i];
    int32_t p = n->parent;
    mp_ui_rect seen_in = p >= 0 ? view[p] : all;
    view[i] = found[i] && clips(n) ? intersect(seen_in, box[i]) : seen_in;
    if (seen[i].w <= 0 || seen[i].h <= 0)
      continue;
    mp_ui_rect visible = intersect(seen[i], seen_in);
    if (visible.w <= 0 || visible.h <= 0)
      continue; /* scrolled or clipped out of sight */
    uint8_t kind = 0;
    mp_ui_rect room = screen;
    bool floats = n->style.position != MP_UI_POS_FLOW || n->style.layer || (p >= 0 && ui->nodes[p].kind == MP_UI__NODE_STACK);
    if (p >= 0 && found[p] && !floats && paints(&ui->nodes[p]) && !clips(&ui->nodes[p]) &&
        !ui->nodes[p].style.shrink && !inside_rect(seen[i], box[p])) {
      kind = MP_UI_LAYOUT_OUTSIDE_PARENT;
      room = box[p];
    } else if (!inside_rect(visible, screen) && !(p >= 0 && off[p])) {
      kind = MP_UI_LAYOUT_OUTSIDE_SCREEN;
    }
    if (!kind && !floats && p >= 0) { /* an earlier sibling in the flow that this one covers */
      for (int32_t k = ui->nodes[p].first; k >= 0 && k != i; k = ui->nodes[k].next) {
        const mp_ui__node *o = &ui->nodes[k];
        if (o->style.position != MP_UI_POS_FLOW || o->style.layer || ui->nodes[p].kind == MP_UI__NODE_STACK ||
            seen[k].w <= 0 || seen[k].h <= 0)
          continue;
        mp_ui_rect both = intersect(intersect(seen[i], seen[k]), seen_in);
        if (both.w > 0 && both.h > 0) {
          kind = MP_UI_LAYOUT_OVERLAP;
          room = seen[k];
          break;
        }
      }
    }
    if (!kind && icon_text_off(ui, i, box, found, &room))
      kind = MP_UI_LAYOUT_ICON_TEXT;
    /* 2.15.0: letters that run on past their box and a clipping ancestor cuts them at the side: cut mid-letter */
    int tolerance = 2 * (ui->scale > 0 ? ui->scale : 1);
    if (!kind && n->kind == MP_UI__NODE_TEXT && seen[i].w > box[i].w &&
        (visible.x > seen[i].x + tolerance || visible.x + visible.w + tolerance < seen[i].x + seen[i].w)) {
      kind = MP_UI_LAYOUT_TEXT_CUT;
      room = visible;
    }
    /* 2.17.0: a text limited to style.lines lines without an ellipsis whose words went past its last line (one that
     * asks to be clipped, .shrink or .clip, is left alone) */
    if (!kind && n->kind == MP_UI__NODE_TEXT && n->lines_cut && !n->style.shrink && !n->style.clip) {
      kind = MP_UI_LAYOUT_TEXT_CUT;
      room = box[i];
    }
    if (!inside_rect(visible, screen))
      off[i] = true;
    if (!kind)
      continue;
    if (issues < max) {
      mp_ui_layout_issue *o = &out[issues];
      memset(o, 0, sizeof(*o));
      o->size = sizeof(*o);
      o->kind = kind;
      o->id = n->id;
      o->box = seen[i];
      o->room = room;
      path_of(ui, i, o->path, sizeof o->path);
    }
    issues++;
  }
  free(box);
  free(found);
  return issues;
}

/* MP_UI_LAYOUT_CHECK=dump: every element with its box and size rules, indented by depth. */
static void dump(const mp_ui *ui) {
  for (int32_t i = 0; i < ui->node_count; ++i) {
    const mp_ui__node *n = &ui->nodes[i];
    int depth = 0;
    for (int32_t k = n->parent; k >= 0; k = ui->nodes[k].parent)
      ++depth;
    mp_ui_rect b = {0, 0, 0, 0};
    mp_layout__element_box(ui->layout, n->id, &b);
    fprintf(stderr, "mp-ui dump: %*s%s#%u k%u %d,%d %dx%d%s%s\n", depth * 2, "", n->key, (unsigned)n->index,
            (unsigned)n->kind, b.x, b.y, b.w, b.h, clips(n) ? " clip" : "", n->style.position ? " pos" : "");
  }
}

void mp_ui__layout_check_after(mp_ui *ui) {
  mp_ui_layout_issue list[16];
  int n = mp_ui_layout_issues(ui, list, 16);
  uint32_t hash = 2166136261u ^ (uint32_t)n;
  for (int i = 0; i < n && i < 16; ++i)
    hash = (hash ^ (uint32_t)list[i].id ^ (uint32_t)list[i].kind << 24 ^ (uint32_t)list[i].box.y << 8) * 16777619u;
  if (hash == ui->layout_check_hash)
    return;
  ui->layout_check_hash = hash;
  if (ui->layout_check == 3)
    dump(ui);
  if (!n) {
    fprintf(stderr, "mp-ui layout: ok\n");
    return;
  }
  fprintf(stderr, "mp-ui layout: %d issue%s\n", n, n == 1 ? "" : "s");
  for (int i = 0; i < n && i < 16; ++i) {
    const mp_ui_layout_issue *o = &list[i];
    fprintf(stderr, "mp-ui layout:   %s %s box %d,%d %dx%d in %d,%d %dx%d\n",
            mp_ui__layout_issue_name(o->kind), o->path, o->box.x, o->box.y,
            o->box.w, o->box.h, o->room.x, o->room.y, o->room.w, o->room.h);
  }
  if (ui->layout_check == 2)
    abort();
}
