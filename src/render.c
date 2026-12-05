/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Render list, damage tracking, painting and the frame step. */
#include "internal.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "core/canvas.h"

/* ---- Rectangles ---- */

static bool rect_empty(mp_ui_rect r) { return r.w <= 0 || r.h <= 0; }

mp_ui_rect mp_ui__rect_intersect(mp_ui_rect a, mp_ui_rect b) {
  int x0 = a.x > b.x ? a.x : b.x, y0 = a.y > b.y ? a.y : b.y;
  int x1 = a.x + a.w < b.x + b.w ? a.x + a.w : b.x + b.w;
  int y1 = a.y + a.h < b.y + b.h ? a.y + a.h : b.y + b.h;
  if (x1 <= x0 || y1 <= y0)
    return (mp_ui_rect){0, 0, 0, 0};
  return (mp_ui_rect){x0, y0, x1 - x0, y1 - y0};
}

mp_ui_rect mp_ui__rect_union(mp_ui_rect a, mp_ui_rect b) {
  if (rect_empty(a))
    return b;
  if (rect_empty(b))
    return a;
  int x0 = a.x < b.x ? a.x : b.x, y0 = a.y < b.y ? a.y : b.y;
  int x1 = a.x + a.w > b.x + b.w ? a.x + a.w : b.x + b.w;
  int y1 = a.y + a.h > b.y + b.h ? a.y + a.h : b.y + b.h;
  return (mp_ui_rect){x0, y0, x1 - x0, y1 - y0};
}

static int64_t area(mp_ui_rect r) { return rect_empty(r) ? 0 : (int64_t)r.w * r.h; }

/* Rectangles that overlap or touch are merged so that damage stays few and simple. */
static bool touches(mp_ui_rect a, mp_ui_rect b) {
  return a.x <= b.x + b.w && b.x <= a.x + a.w && a.y <= b.y + b.h && b.y <= a.y + a.h;
}

/* ---- Render list ---- */

void mp_ui__list_reset(mp_ui__list *list) {
  list->count = 0;
  list->text_used = 0;
}

mp_ui__cmd *mp_ui__list_push(mp_ui *ui, mp_ui__list *list) {
  if (list->count >= list->capacity) {
    ui->error = ENOSPC;
    return NULL;
  }
  mp_ui__cmd *cmd = &list->cmds[list->count++];
  memset(cmd, 0, sizeof(*cmd));
  return cmd;
}

const char *mp_ui__list_text(mp_ui *ui, mp_ui__list *list, const char *text, int32_t len) {
  if (len < 0 || list->text_used + (size_t)len + 1 > list->text_capacity) {
    ui->error = ENOSPC;
    return NULL;
  }
  char *dst = list->text + list->text_used;
  memcpy(dst, text, (size_t)len);
  dst[len] = 0;
  list->text_used += (size_t)len + 1;
  return dst;
}

#define HASH_FIELD(h, f) h = mp_ui__hash_bytes(h, &(f), sizeof(f))

void mp_ui__cmd_finish(mp_ui__cmd *cmd) {
  uint32_t h = 2166136261u;
  HASH_FIELD(h, cmd->type);
  HASH_FIELD(h, cmd->fit);
  HASH_FIELD(h, cmd->border);
  HASH_FIELD(h, cmd->box);
  HASH_FIELD(h, cmd->clip);
  HASH_FIELD(h, cmd->color);
  HASH_FIELD(h, cmd->scale);
  if (cmd->text)
    h = mp_ui__hash_bytes(h, cmd->text, (size_t)cmd->text_len);
  HASH_FIELD(h, cmd->image.pixels);
  HASH_FIELD(h, cmd->image.width);
  HASH_FIELD(h, cmd->image.height);
  HASH_FIELD(h, cmd->image.stride);
  HASH_FIELD(h, cmd->image.generation);
  HASH_FIELD(h, cmd->icon);
  cmd->hash = h;
}

/* ---- Damage ---- */

static void damage_full(mp_ui__damage *damage, int out_w, int out_h) {
  damage->full = true;
  damage->count = 1;
  damage->rects[0] = (mp_ui_rect){0, 0, out_w, out_h};
}

void mp_ui__damage_add(mp_ui__damage *damage, mp_ui_rect rect, int out_w, int out_h) {
  rect = mp_ui__rect_intersect(rect, (mp_ui_rect){0, 0, out_w, out_h});
  if (damage->full || rect_empty(rect))
    return;
  /* Absorb every rectangle the new one touches, repeatedly. */
  for (bool merged = true; merged;) {
    merged = false;
    for (int i = 0; i < damage->count; ++i) {
      if (touches(damage->rects[i], rect)) {
        rect = mp_ui__rect_union(rect, damage->rects[i]);
        damage->rects[i] = damage->rects[--damage->count];
        merged = true;
        break;
      }
    }
  }
  if (damage->count == MP_UI_MAX_DAMAGE_RECTS) {
    /* Full: merge with the rectangle that grows the least. */
    int best = 0;
    int64_t best_cost = INT64_MAX;
    for (int i = 0; i < damage->count; ++i) {
      mp_ui_rect u = mp_ui__rect_union(rect, damage->rects[i]);
      int64_t cost = area(u) - area(rect) - area(damage->rects[i]);
      if (cost < best_cost) {
        best_cost = cost;
        best = i;
      }
    }
    mp_ui_rect u = mp_ui__rect_union(rect, damage->rects[best]);
    damage->rects[best] = damage->rects[--damage->count];
    mp_ui__damage_add(damage, u, out_w, out_h);
    return;
  }
  damage->rects[damage->count++] = rect;
  int64_t total = 0;
  for (int i = 0; i < damage->count; ++i)
    total += area(damage->rects[i]);
  if (total * 2 > (int64_t)out_w * out_h)
    damage_full(damage, out_w, out_h);
}

/* Small open-addressing table from command key to index in the previous list. */
enum { KEY_TABLE_BITS = 13, KEY_TABLE_SIZE = 1 << KEY_TABLE_BITS };

void mp_ui__diff(const mp_ui__list *previous, const mp_ui__list *current, int out_w, int out_h,
                 mp_ui__damage *damage) {
  static _Thread_local int32_t table[KEY_TABLE_SIZE];
  static _Thread_local uint8_t matched[KEY_TABLE_SIZE];
  memset(damage, 0, sizeof(*damage));
  if (previous->count > KEY_TABLE_SIZE / 2 || current->count > KEY_TABLE_SIZE / 2) {
    damage_full(damage, out_w, out_h);
    return;
  }
  memset(table, 0xff, sizeof(table));
  memset(matched, 0, (size_t)previous->count);
  for (int i = 0; i < previous->count; ++i) {
    uint32_t slot = previous->cmds[i].key & (KEY_TABLE_SIZE - 1);
    while (table[slot] >= 0)
      slot = (slot + 1) & (KEY_TABLE_SIZE - 1);
    table[slot] = i;
  }
  for (int i = 0; i < current->count && !damage->full; ++i) {
    const mp_ui__cmd *cmd = &current->cmds[i];
    int32_t found = -1;
    for (uint32_t slot = cmd->key & (KEY_TABLE_SIZE - 1); table[slot] >= 0; slot = (slot + 1) & (KEY_TABLE_SIZE - 1)) {
      int32_t j = table[slot];
      if (previous->cmds[j].key == cmd->key && !matched[j]) {
        found = j;
        break;
      }
    }
    if (found < 0) {
      mp_ui__damage_add(damage, cmd->clip, out_w, out_h);
      continue;
    }
    matched[found] = 1;
    if (previous->cmds[found].hash != cmd->hash) {
      mp_ui__damage_add(damage, previous->cmds[found].clip, out_w, out_h);
      mp_ui__damage_add(damage, cmd->clip, out_w, out_h);
    }
  }
  for (int j = 0; j < previous->count && !damage->full; ++j)
    if (!matched[j])
      mp_ui__damage_add(damage, previous->cmds[j].clip, out_w, out_h);
}

/* ---- Painting ---- */

static void paint_cmd(mp_ui__canvas *canvas, const mp_ui__cmd *cmd) {
  const mp_ui_rect b = cmd->box;
  switch (cmd->type) {
  case MP_UI__CMD_FILL:
    mp_ui__fill_rect(canvas, b.x, b.y, b.w, b.h, cmd->color);
    break;
  case MP_UI__CMD_BORDER: {
    int l = cmd->border[0], r = cmd->border[1], t = cmd->border[2], bo = cmd->border[3];
    mp_ui__fill_rect(canvas, b.x, b.y, b.w, t, cmd->color);
    mp_ui__fill_rect(canvas, b.x, b.y + b.h - bo, b.w, bo, cmd->color);
    mp_ui__fill_rect(canvas, b.x, b.y + t, l, b.h - t - bo, cmd->color);
    mp_ui__fill_rect(canvas, b.x + b.w - r, b.y + t, r, b.h - t - bo, cmd->color);
    break;
  }
  case MP_UI__CMD_TEXT:
    if (cmd->text)
      mp_ui__draw_text(canvas, b.x, b.y, cmd->text, cmd->scale, cmd->color);
    break;
  case MP_UI__CMD_ICON: {
    int iw = 0, ih = 0, s = cmd->scale > 0 ? cmd->scale : 1;
    const uint32_t *rows = mp_ui__icon_mask(cmd->icon, &iw, &ih);
    for (int row = 0; rows && row < ih; ++row) {
      uint32_t bits = rows[row];
      for (int x = 0; x < iw;) {
        if (!(bits >> x & 1u)) {
          ++x;
          continue;
        }
        int run = x;
        while (run < iw && (bits >> run & 1u))
          ++run;
        mp_ui__fill_rect(canvas, b.x + x * s, b.y + row * s, (run - x) * s, s, cmd->color);
        x = run;
      }
    }
    break;
  }
  case MP_UI__CMD_IMAGE:
    mp_ui__blit_image(canvas, b.x, b.y, b.w, b.h, cmd->image.pixels, cmd->image.width, cmd->image.height,
                      cmd->image.stride, cmd->fit);
    break;
  default:
    break;
  }
}

/* ---- Oriented targets ---- */

static mp_ui_target read_target(const mp_ui_target *target) {
  mp_ui_target t;
  size_t n = target->size ? (target->size < sizeof(t) ? target->size : sizeof(t)) : sizeof(t);
  memset(&t, 0, sizeof(t));
  memcpy(&t, target, n);
  return t;
}

static bool turned(uint32_t orientation) { return orientation == MP_UI_ORIENT_90 || orientation == MP_UI_ORIENT_270; }

/* r in the UI's coordinates (w x h output) -> the buffer's. */
static mp_ui_rect orient_rect(uint32_t o, int w, int h, mp_ui_rect r) {
  switch (o) {
  case MP_UI_ORIENT_90:
    return (mp_ui_rect){h - r.y - r.h, r.x, r.h, r.w};
  case MP_UI_ORIENT_180:
    return (mp_ui_rect){w - r.x - r.w, h - r.y - r.h, r.w, r.h};
  case MP_UI_ORIENT_270:
    return (mp_ui_rect){r.y, w - r.x - r.w, r.h, r.w};
  default:
    return r;
  }
}

mp_ui_rect mp_ui_target_rect(const mp_ui_target *target, mp_ui_rect rect) {
  if (!target)
    return (mp_ui_rect){0, 0, 0, 0};
  mp_ui_target t = read_target(target);
  if (t.orientation > MP_UI_ORIENT_270 || t.width <= 0 || t.height <= 0)
    return (mp_ui_rect){0, 0, 0, 0};
  int w = turned(t.orientation) ? t.height : t.width, h = turned(t.orientation) ? t.width : t.height;
  return orient_rect(t.orientation, w, h, rect);
}

/* Copies rect r of the upright image (w x h, stride w) into the rotated buffer. The
 * reads walk rows; the writes stay within a 16-pixel band of buffer rows at a time. */
static void copy_oriented(const uint32_t *up, int w, int h, uint32_t *dst, int stride, uint32_t o, mp_ui_rect r) {
  if (o == MP_UI_ORIENT_180) {
    for (int y = r.y; y < r.y + r.h; ++y) {
      const uint32_t *s = up + (size_t)y * (size_t)w;
      uint32_t *d = dst + (size_t)(h - 1 - y) * (size_t)stride;
      for (int x = r.x; x < r.x + r.w; ++x)
        d[w - 1 - x] = s[x];
    }
    return;
  }
  enum { BAND = 16 };
  for (int x0 = r.x; x0 < r.x + r.w; x0 += BAND) {
    int x1 = x0 + BAND < r.x + r.w ? x0 + BAND : r.x + r.w;
    for (int y = r.y; y < r.y + r.h; ++y) {
      const uint32_t *s = up + (size_t)y * (size_t)w;
      if (o == MP_UI_ORIENT_90) /* (x, y) -> (h - 1 - y, x) */
        for (int x = x0; x < x1; ++x)
          dst[(size_t)x * (size_t)stride + (size_t)(h - 1 - y)] = s[x];
      else /* 270: (x, y) -> (y, w - 1 - x) */
        for (int x = x0; x < x1; ++x)
          dst[(size_t)(w - 1 - x) * (size_t)stride + (size_t)y] = s[x];
    }
  }
}

int mp_ui_render(mp_ui *ui, const mp_ui_target *target, mp_ui_rect *out, int max_rects) {
  if (!ui || !target)
    return -1;
  mp_ui_target t = read_target(target);
  int out_w = ui->width * ui->scale, out_h = ui->height * ui->scale;
  int stride = t.stride ? t.stride : t.width;
  bool turn = turned(t.orientation);
  if (!t.pixels || t.orientation > MP_UI_ORIENT_270 || t.width != (turn ? out_h : out_w) ||
      t.height != (turn ? out_w : out_h) || stride < t.width)
    return -1;
  if (ui->frame == 0)
    return 0;
  uint64_t started = mp_ui__now_us();

  /* Union of the damage of the frames this buffer has missed. */
  mp_ui__damage region;
  memset(&region, 0, sizeof(region));
  if (t.age == 0 || t.age > MP_UI__HISTORY || t.age > ui->frame) {
    damage_full(&region, out_w, out_h);
  } else {
    for (unsigned k = 0; k < t.age && !region.full; ++k) {
      const mp_ui__damage *d = &ui->history[(ui->frame - 1 - k) % MP_UI__HISTORY];
      if (d->full)
        damage_full(&region, out_w, out_h);
      for (int i = 0; i < d->count && !region.full; ++i)
        mp_ui__damage_add(&region, d->rects[i], out_w, out_h);
    }
  }

  const mp_ui__list *list = &ui->lists[ui->current];
  mp_ui__canvas canvas;
  if (t.orientation != MP_UI_ORIENT_0) {
    size_t px = (size_t)out_w * (size_t)out_h;
    if (ui->upright_px != px) {
      uint32_t *grown = realloc(ui->upright, px * sizeof(uint32_t));
      if (!grown)
        return -1;
      ui->upright = grown;
      ui->upright_px = px;
    }
    mp_ui__canvas_wrap(&canvas, ui->upright, out_w, out_h, out_w);
  } else {
    mp_ui__canvas_wrap(&canvas, t.pixels, t.width, t.height, stride);
  }
  uint32_t background = mp_ui__color(ui, MP_UI_C_BG);
  for (int r = 0; r < region.count; ++r) {
    mp_ui_rect rect = region.rects[r];
    mp_ui__canvas_clip(&canvas, rect.x, rect.y, rect.w, rect.h);
    mp_ui__fill_rect(&canvas, rect.x, rect.y, rect.w, rect.h, background | 0xff000000u);
    for (int i = 0; i < list->count; ++i) {
      mp_ui_rect visible = mp_ui__rect_intersect(list->cmds[i].clip, rect);
      if (rect_empty(visible))
        continue;
      mp_ui__canvas_clip(&canvas, visible.x, visible.y, visible.w, visible.h);
      paint_cmd(&canvas, &list->cmds[i]);
    }
    if (ui->hud) {
      mp_ui_rect visible = mp_ui__rect_intersect(mp_ui__hud_rect(ui), rect);
      if (!rect_empty(visible)) {
        mp_ui__canvas_clip(&canvas, visible.x, visible.y, visible.w, visible.h);
        mp_ui__hud_paint(ui, &canvas);
      }
    }
  }
  if (t.orientation != MP_UI_ORIENT_0)
    for (int r = 0; r < region.count; ++r)
      copy_oriented(ui->upright, out_w, out_h, t.pixels, stride, t.orientation, region.rects[r]);
  uint64_t painted = 0;
  for (int r = 0; r < region.count; ++r)
    painted += (uint64_t)region.rects[r].w * (uint64_t)region.rects[r].h;
  ui->stats.painted_px = (uint32_t)painted;
  ui->stats.render_us = (uint32_t)(mp_ui__now_us() - started);
  int written = 0;
  for (int r = 0; r < region.count && out && written < max_rects; ++r)
    out[written++] = region.rects[r];
  return out ? written : region.count;
}

/* ---- Scrolling ---- */

mp_ui__scroll *mp_ui__scroll_state(mp_ui *ui, mp_ui_id id) {
  return mp_ui__state_get(ui, mp_ui__hash_bytes(id, "scroll", 6), sizeof(mp_ui__scroll), NULL);
}

static bool descends(const mp_ui *ui, int32_t node, int32_t ancestor) {
  for (int32_t i = ui->nodes[node].parent; i >= 0; i = ui->nodes[i].parent)
    if (i == ancestor)
      return true;
  return false;
}

/* After a layout: measures each scroll container's content and keeps the
 * focused element inside its viewport. True when an offset or extent changed
 * (lay out again). */
static bool scroll_fixup(mp_ui *ui) {
  bool changed = false;
  int32_t focused = mp_ui__find_node(ui, ui->focus_id);
  for (int32_t i = 0; i < ui->node_count; ++i) {
    const mp_ui__node *n = &ui->nodes[i];
    if (n->style.scroll != MP_UI_SCROLL_Y)
      continue;
    mp_ui__scroll *st = mp_ui__scroll_state(ui, n->id);
    mp_ui_rect box, child;
    if (!st || mp_layout__element_box(ui->layout, n->id, &box) != 0)
      continue;
    int pad[4];
    mp_ui__padding_px(ui, &n->style, pad);
    int top = box.y + pad[2], bottom = box.y + box.h - pad[3];
    int content = top;
    for (int32_t c = n->first; c >= 0; c = ui->nodes[c].next)
      if (mp_layout__element_box(ui->layout, ui->nodes[c].id, &child) == 0 && child.y + child.h + st->offset > content)
        content = child.y + child.h + st->offset;
    int max = content - bottom;
    if (max < 0)
      max = 0;
    int offset = st->offset;
    if (focused >= 0 && descends(ui, focused, i) &&
        mp_layout__element_box(ui->layout, ui->focus_id, &child) == 0) {
      if (child.y < top)
        offset -= top - child.y;
      else if (child.y + child.h > bottom)
        offset += child.y + child.h - bottom;
    }
    if (offset > max)
      offset = max;
    if (offset < 0)
      offset = 0;
    if (offset != st->offset || max != st->max) {
      st->offset = offset;
      st->max = max;
      changed = true;
    }
  }
  return changed;
}

/* ---- Frame step ---- */

static void run_declare(mp_ui *ui, mp_ui_declare_fn declare, void *user) {
  for (int pass = 0; pass < 3; ++pass) {
    ui->node_count = 0;
    ui->frame_text_used = 0;
    ui->handler_count = 0;
    ui->open_depth = 0;
    ui->overflow_depth = 0;
    ui->error = 0;
    ui->last_id = 0;
    ui->last_node = -1;
    ui->declare_changed = false;
    ui->animating_declare = false;
    ui->declaring = true;
    declare(ui, user);
    ui->declaring = false;
    if (ui->open_depth != 0 || ui->overflow_depth != 0)
      ui->error = EINVAL; /* unbalanced open/close; render what was declared */
    ui->declares++;
    bool focus_moved = mp_ui__focus_fixup(ui);
    ui->deliver_action = 0; /* an action is delivered on the first pass only */
    /* Something changed while declaring (an action was taken, focus moved):
     * declare again so every element sees the same state. */
    if (!ui->declare_changed && !focus_moved)
      break;
  }
  mp_ui__state_sweep(ui);
  ui->invalidated = false;
}

static void layout_and_diff(mp_ui *ui, mp_ui__damage *damage, uint64_t *layout_us, uint64_t *diff_us) {
  int out_w = ui->width * ui->scale, out_h = ui->height * ui->scale;
  uint64_t t0 = mp_ui__now_us();
  int next = 1 - ui->current;
  for (int k = 0; k < 3; ++k) {
    mp_ui__list_reset(&ui->lists[next]);
    ui->animating_paint = false;
    mp_layout__run(ui->layout, ui, &ui->lists[next]);
    if (!scroll_fixup(ui))
      break;
  }
  mp_ui__presence_exits(ui, &ui->lists[ui->current], &ui->lists[next]);
  mp_ui__snapshot(ui);
  uint64_t t1 = mp_ui__now_us();
  if (ui->force_full) {
    damage_full(damage, out_w, out_h);
  } else {
    mp_ui__damage d;
    mp_ui__diff(&ui->lists[ui->current], &ui->lists[next], out_w, out_h, &d);
    if (d.full)
      damage_full(damage, out_w, out_h);
    for (int i = 0; i < d.count && !damage->full; ++i)
      mp_ui__damage_add(damage, d.rects[i], out_w, out_h);
  }
  ui->current = next;
  ui->force_full = false;
  *layout_us += t1 - t0;
  *diff_us += mp_ui__now_us() - t1;
  ui->stats.commands = (uint32_t)ui->lists[next].count;
}

int64_t mp_ui_step(mp_ui *ui, mp_ui_declare_fn declare, void *user, uint64_t now_us) {
  if (!ui)
    return MP_UI_IDLE;
  ui->now_us = now_us;
  int out_w = ui->width * ui->scale, out_h = ui->height * ui->scale;
  int64_t next_due = MP_UI_IDLE;
  mp_ui__repeat(ui, now_us, &next_due);
  mp_ui__damage *damage = &ui->history[ui->frame % MP_UI__HISTORY];
  memset(damage, 0, sizeof(*damage));
  bool declared = false, laid_out = false;
  uint64_t declare_us = 0, layout_us = 0, diff_us = 0;
  /* One round per queued action: each is routed against the tree that the
   * previous one produced. Without input, one round. */
  for (int round = 0; round <= (int)sizeof(ui->queue); ++round) {
    uint8_t action = 0;
    if (ui->queue_len > 0) {
      action = ui->queue[0];
      memmove(ui->queue, ui->queue + 1, (size_t)--ui->queue_len);
    } else if (round > 0) {
      break;
    }
    if (action)
      mp_ui__route(ui, action);
    bool need_declare = declare && (ui->invalidated || ui->animating_declare || action);
    if (need_declare) {
      uint64_t t0 = mp_ui__now_us();
      run_declare(ui, declare, user);
      declare_us += mp_ui__now_us() - t0;
      declared = true;
    }
    if ((need_declare || ui->animating_paint) && ui->declares > 0) {
      layout_and_diff(ui, damage, &layout_us, &diff_us);
      laid_out = true;
    }
  }
  if (declared) {
    ui->stats.declare_us = (uint32_t)declare_us;
    ui->stats.declares = ui->declares;
    ui->stats.elements = (uint32_t)ui->node_count;
  }
  if (laid_out) {
    ui->stats.layout_us = (uint32_t)layout_us;
    ui->stats.diff_us = (uint32_t)diff_us;
  }
  if (!declared && !laid_out)
    ui->stats.idle_steps++;
  /* The HUD repaints its corner only when it has new numbers to show (a step
   * that declared) or was just shown or hidden; idle steps stay without damage. */
  if ((ui->hud && declared) || ui->hud_dirty)
    mp_ui__damage_add(damage, mp_ui__hud_rect(ui), out_w, out_h);
  ui->hud_dirty = false;
  uint64_t px = 0;
  if (damage->full)
    px = (uint64_t)out_w * (uint64_t)out_h;
  else
    for (int i = 0; i < damage->count; ++i)
      px += (uint64_t)damage->rects[i].w * (uint64_t)damage->rects[i].h;
  ui->stats.damage_rects = damage->full ? 1u : (uint32_t)damage->count;
  ui->stats.damage_px = (uint32_t)px;
  ui->frame++;
  ui->stats.frames = ui->frame;
  if (ui->animating_paint || ui->animating_declare) {
    const int64_t frame_us = 33333; /* 30 fps while something moves */
    if (frame_us < next_due)
      next_due = frame_us;
  }
  return next_due;
}
