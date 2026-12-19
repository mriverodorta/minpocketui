/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Input queue, hold-to-repeat, action routing, focus and focus scopes. */
#include "internal.h"

#include <string.h>

enum { REPEAT_DELAY_MS = 400, REPEAT_INTERVAL_MS = 80 };

static bool is_direction(uint8_t a) {
  return a == MP_UI_ACT_UP || a == MP_UI_ACT_DOWN || a == MP_UI_ACT_LEFT || a == MP_UI_ACT_RIGHT;
}

/* ---- Policy and queue ---- */

void mp_ui_set_controls(mp_ui *ui, const mp_ui_controls *controls) {
  if (!ui)
    return;
  mp_ui_controls c;
  memset(&c, 0, sizeof(c));
  if (controls) {
    size_t n = controls->size ? (controls->size < sizeof(c) ? controls->size : sizeof(c)) : sizeof(c);
    memcpy(&c, controls, n);
  }
  c.size = sizeof(c);
  bool swapped = c.confirm_b != ui->controls.confirm_b;
  ui->controls = c;
  if (swapped)
    ui->invalidated = true; /* legends show other glyphs */
}

static uint64_t repeat_delay_us(const mp_ui *ui) {
  return (uint64_t)(ui->controls.repeat_delay_ms ? ui->controls.repeat_delay_ms : REPEAT_DELAY_MS) * 1000u;
}

static uint64_t repeat_interval_us(const mp_ui *ui) {
  return (uint64_t)(ui->controls.repeat_interval_ms ? ui->controls.repeat_interval_ms : REPEAT_INTERVAL_MS) * 1000u;
}

static int enqueue(mp_ui *ui, uint8_t action) {
  if (ui->queue_len >= (int)sizeof(ui->queue))
    return -1;
  ui->queue[ui->queue_len++] = action;
  return 0;
}

int mp_ui_input(mp_ui *ui, mp_ui_action action, bool pressed, uint64_t now_us) {
  if (!ui || action <= MP_UI_ACT_NONE || action >= MP_UI_ACT_COUNT_)
    return -1;
  if (!pressed) {
    if (ui->held[action].down && ui->release_watch & (1u << action)) {
      ui->release_watch &= (uint16_t)~(1u << action);
      ui->invalidated = true; /* a hold gesture ends */
    }
    ui->held[action].down = false;
    return 0;
  }
  ui->last_input_us = now_us; /* ambient motion back to full rate */
  if (ui->held[action].down && is_direction((uint8_t)action))
    return 0; /* the host's own key repeat: the engine repeats directions itself */
  ui->held[action].down = true;
  ui->held[action].since_us = now_us;
  ui->held[action].next_us = now_us + repeat_delay_us(ui);
  return enqueue(ui, (uint8_t)action);
}

void mp_ui__repeat(mp_ui *ui, uint64_t now_us, int64_t *next_due_us) {
  for (uint8_t a = MP_UI_ACT_UP; a <= MP_UI_ACT_RIGHT; ++a) {
    if (!ui->held[a].down)
      continue;
    if (ui->held[a].next_us <= now_us) {
      if (enqueue(ui, a) == 0) {
        ui->held[a].next_us += repeat_interval_us(ui);
        if (ui->held[a].next_us <= now_us)
          ui->held[a].next_us = now_us + repeat_interval_us(ui);
      }
    }
    int64_t due = (int64_t)(ui->held[a].next_us > now_us ? ui->held[a].next_us - now_us : 0);
    if (due < *next_due_us)
      *next_due_us = due;
  }
}

mp_ui_action mp_ui_action_from_evdev(const mp_ui *ui, uint16_t code) {
  bool confirm_b = ui && ui->controls.confirm_b;
  switch (code) {
  case 1:  /* KEY_ESC */
  case 14: /* KEY_BACKSPACE */
    return MP_UI_ACT_BACK;
  case 28: /* KEY_ENTER */
    return MP_UI_ACT_ACCEPT;
  case 103: /* KEY_UP */
  case 0x220: /* BTN_DPAD_UP */
    return MP_UI_ACT_UP;
  case 108: /* KEY_DOWN */
  case 0x221:
    return MP_UI_ACT_DOWN;
  case 105: /* KEY_LEFT */
  case 0x222:
    return MP_UI_ACT_LEFT;
  case 106: /* KEY_RIGHT */
  case 0x223:
    return MP_UI_ACT_RIGHT;
  case 0x131: /* BTN_EAST: A */
    return confirm_b ? MP_UI_ACT_BACK : MP_UI_ACT_ACCEPT;
  case 0x130: /* BTN_SOUTH: B */
    return confirm_b ? MP_UI_ACT_ACCEPT : MP_UI_ACT_BACK;
  case 0x133: /* BTN_NORTH: X */
    return MP_UI_ACT_SECONDARY;
  case 0x134: /* BTN_WEST: Y */
    return MP_UI_ACT_INFO;
  case 0x136: /* BTN_TL */
    return MP_UI_ACT_PAGE_PREV;
  case 0x137: /* BTN_TR */
    return MP_UI_ACT_PAGE_NEXT;
  case 0x13b: /* BTN_START */
    return MP_UI_ACT_MENU;
  case 0x13a: /* BTN_SELECT */
    return MP_UI_ACT_SELECT;
  case 0x138: /* BTN_TL2 */
    return MP_UI_ACT_L2;
  case 0x139: /* BTN_TR2 */
    return MP_UI_ACT_R2;
  default:
    return MP_UI_ACT_NONE;
  }
}

uint16_t mp_ui_action_glyph(const mp_ui *ui, mp_ui_action action) {
  bool confirm_b = ui && ui->controls.confirm_b;
  switch (action) {
  case MP_UI_ACT_ACCEPT:
    return confirm_b ? MP_UI_GLYPH_B : MP_UI_GLYPH_A;
  case MP_UI_ACT_BACK:
    return confirm_b ? MP_UI_GLYPH_A : MP_UI_GLYPH_B;
  case MP_UI_ACT_INFO:
    return MP_UI_GLYPH_Y;
  case MP_UI_ACT_SECONDARY:
    return MP_UI_GLYPH_X;
  case MP_UI_ACT_MENU:
    return MP_UI_GLYPH_START;
  case MP_UI_ACT_PAGE_PREV:
    return MP_UI_GLYPH_L;
  case MP_UI_ACT_PAGE_NEXT:
    return MP_UI_GLYPH_R;
  case MP_UI_ACT_SELECT:
    return MP_UI_GLYPH_SELECT;
  case MP_UI_ACT_L2:
    return MP_UI_GLYPH_L2;
  case MP_UI_ACT_R2:
    return MP_UI_GLYPH_R2;
  case MP_UI_ACT_LEFT:
    return MP_UI_GLYPH_LEFT;
  case MP_UI_ACT_RIGHT:
    return MP_UI_GLYPH_RIGHT;
  default:
    return 0;
  }
}

bool mp_ui_action_down(mp_ui *ui, mp_ui_action action, uint64_t *since_us) {
  if (!ui || action <= MP_UI_ACT_NONE || action >= MP_UI_ACT_COUNT_ || !ui->held[action].down)
    return false;
  if (since_us)
    *since_us = ui->held[action].since_us;
  if (ui->declaring)
    ui->release_watch |= (uint16_t)(1u << action);
  return true;
}

/* ---- Declaration side ---- */

static const mp_ui__node *last_node(const mp_ui *ui) {
  return ui && ui->declaring && ui->last_node >= 0 && ui->last_node < ui->node_count ? &ui->nodes[ui->last_node] : NULL;
}

void mp_ui_handles(mp_ui *ui, mp_ui_action action, const char *legend) {
  if (!last_node(ui) || action <= MP_UI_ACT_NONE || action >= MP_UI_ACT_COUNT_)
    return;
  ui->nodes[ui->last_node].handles |= (uint16_t)(1u << action);
  if (!legend || !*legend || ui->handler_count >= ui->handler_capacity)
    return;
  size_t len = strlen(legend);
  if (ui->frame_text_used + len + 1 > ui->frame_text_capacity)
    return;
  char *copy = ui->frame_text + ui->frame_text_used;
  memcpy(copy, legend, len + 1);
  ui->frame_text_used += len + 1;
  ui->handlers[ui->handler_count++] = (mp_ui__handler){ui->last_node, (uint8_t)action, copy};
}

bool mp_ui_took(mp_ui *ui, mp_ui_action action) {
  const mp_ui__node *n = last_node(ui);
  if (!n || !ui->deliver_action || ui->deliver_action != (uint8_t)action || ui->deliver_to != n->id)
    return false;
  ui->deliver_action = 0;
  ui->declare_changed = true;
  return true;
}

bool mp_ui_is_focused(const mp_ui *ui) {
  const mp_ui__node *n = last_node(ui);
  return n && ui->focus_id && n->id == ui->focus_id;
}

int32_t mp_ui__find_node(const mp_ui *ui, mp_ui_id id) {
  if (!id)
    return -1;
  for (int32_t i = 0; i < ui->node_count; ++i)
    if (ui->nodes[i].id == id)
      return i;
  return -1;
}

static int32_t find_prev(const mp_ui *ui, mp_ui_id id) {
  if (!id)
    return -1;
  for (int32_t i = 0; i < ui->prev_count; ++i)
    if (ui->prev[i].id == id)
      return i;
  return -1;
}

bool mp_ui_has_focus(const mp_ui *ui, mp_ui_id id, bool within) {
  if (!ui || !id || !ui->focus_id)
    return false;
  if (id == ui->focus_id)
    return true;
  if (!within)
    return false;
  int32_t f = ui->declaring ? mp_ui__find_node(ui, ui->focus_id) : -1;
  if (f >= 0) {
    for (int32_t i = ui->nodes[f].parent; i >= 0; i = ui->nodes[i].parent)
      if (ui->nodes[i].id == id)
        return true;
    return false;
  }
  /* Not declared yet in this pass: the previous pass, then the last layout, knows the path. */
  if (ui->focus_path_of == ui->focus_id) {
    for (int i = 0; i < ui->focus_path_len; ++i)
      if (ui->focus_path[i] == id)
        return true;
    return false;
  }
  for (int32_t i = find_prev(ui, ui->focus_id); i >= 0; i = ui->prev[i].parent)
    if (ui->prev[i].id == id)
      return true;
  return false;
}

void mp_ui_focus(mp_ui *ui, mp_ui_id id) {
  if (!ui || !id)
    return;
  ui->focus_request = id;
  if (ui->declaring)
    ui->declare_changed = true;
  else
    ui->invalidated = true;
}

mp_ui_id mp_ui_focused(const mp_ui *ui) { return ui ? ui->focus_id : 0; }

bool mp_ui__in_layer(const mp_ui *ui, int32_t node) {
  for (int32_t i = node; i >= 0; i = ui->nodes[i].parent)
    if (ui->nodes[i].style.layer == MP_UI_LAYER_MODAL)
      return true;
  return false;
}

mp_ui_id mp_ui__legend_focus(const mp_ui *ui, bool caller_in_layer) {
  if (!caller_in_layer && ui->scope_depth > 0)
    return ui->scopes[0].opener;
  return ui->focus_id;
}

/* ---- Group memory: the last focused descendant of each focus group ---- */

static mp_ui_id memory_key(mp_ui_id group) { return mp_ui__hash_bytes(group, "group-focus", 11); }

static mp_ui_id group_memory(mp_ui *ui, mp_ui_id group) {
  mp_ui_id *m = mp_ui__state_get(ui, memory_key(group), sizeof(mp_ui_id), NULL);
  return m ? *m : 0;
}

static void remember(mp_ui *ui, int32_t focused) {
  for (int32_t i = ui->nodes[focused].parent; i >= 0; i = ui->nodes[i].parent) {
    if (ui->nodes[i].style.focus & MP_UI_FOCUS_GROUP) {
      mp_ui_id *m = mp_ui__state_get(ui, memory_key(ui->nodes[i].id), sizeof(mp_ui_id), NULL);
      if (m)
        *m = ui->nodes[focused].id;
    }
  }
}

/* ---- Routing against the last laid-out tree ---- */

static int32_t prev_layer_of(const mp_ui *ui, int32_t i) {
  for (; i >= 0; i = ui->prev[i].parent)
    if (ui->prev[i].layer == MP_UI_LAYER_MODAL)
      return i;
  return -1;
}

static bool prev_inside(const mp_ui *ui, int32_t node, int32_t ancestor) {
  for (int32_t i = node; i >= 0; i = ui->prev[i].parent)
    if (i == ancestor)
      return true;
  return false;
}

/* Lower is better; -1 when c is not on that side of f. */
static int64_t direction_score(mp_ui_rect f, mp_ui_rect c, uint8_t action) {
  int64_t fcx = f.x * 2 + f.w, fcy = f.y * 2 + f.h, ccx = c.x * 2 + c.w, ccy = c.y * 2 + c.h; /* doubled centres */
  int64_t primary, cross;
  bool overlap;
  switch (action) {
  case MP_UI_ACT_DOWN:
    if (ccy <= fcy || c.y * 2 < fcy)
      return -1;
    primary = c.y - (f.y + f.h);
    overlap = c.x < f.x + f.w && f.x < c.x + c.w;
    cross = ccx > fcx ? ccx - fcx : fcx - ccx;
    break;
  case MP_UI_ACT_UP:
    if (ccy >= fcy || (c.y + c.h) * 2 > fcy)
      return -1;
    primary = f.y - (c.y + c.h);
    overlap = c.x < f.x + f.w && f.x < c.x + c.w;
    cross = ccx > fcx ? ccx - fcx : fcx - ccx;
    break;
  case MP_UI_ACT_RIGHT:
    if (ccx <= fcx || c.x * 2 < fcx)
      return -1;
    primary = c.x - (f.x + f.w);
    overlap = c.y < f.y + f.h && f.y < c.y + c.h;
    cross = ccy > fcy ? ccy - fcy : fcy - ccy;
    break;
  case MP_UI_ACT_LEFT:
    if (ccx >= fcx || (c.x + c.w) * 2 > fcx)
      return -1;
    primary = f.x - (c.x + c.w);
    overlap = c.y < f.y + f.h && f.y < c.y + c.h;
    cross = ccy > fcy ? ccy - fcy : fcy - ccy;
    break;
  default:
    return -1;
  }
  if (primary < 0)
    primary = 0;
  return overlap ? primary * 4 + cross : 1000000 + primary * 4 + cross * 2;
}

/* 2.6.0: the nearest MP_UI_FOCUS_WRAP ancestor of f inside its layer, for Up/Down; -1 when none. */
static int32_t prev_wrap_of(const mp_ui *ui, int32_t f, uint8_t action) {
  if (action != MP_UI_ACT_UP && action != MP_UI_ACT_DOWN)
    return -1;
  for (int32_t g = ui->prev[f].parent; g >= 0; g = ui->prev[g].parent) {
    if (ui->prev[g].focus & MP_UI_FOCUS_WRAP)
      return g;
    if (ui->prev[g].layer == MP_UI_LAYER_MODAL)
      break; /* a wrap outside a dialog does not hold the dialog's rows */
  }
  return -1;
}

/* 2.6.0: wrapping past an end lands on the far end: Down on the topmost candidate, Up on the bottommost, the one
 * nearest f's column first. Lower is better. */
static int64_t wrap_score(mp_ui_rect f, mp_ui_rect c, uint8_t action) {
  int64_t fcx = f.x * 2 + f.w, ccx = c.x * 2 + c.w;
  int64_t cross = ccx > fcx ? ccx - fcx : fcx - ccx;
  int64_t primary = action == MP_UI_ACT_DOWN ? (int64_t)c.y : -(int64_t)(c.y + c.h);
  return (primary + 0x40000000LL) * 0x100000LL + cross;
}

static void move_focus(mp_ui *ui, uint8_t action) {
  int32_t f = find_prev(ui, ui->focus_id);
  if (f < 0)
    return;
  int32_t scope = prev_layer_of(ui, f);
  int32_t wrap = prev_wrap_of(ui, f, action);
  int32_t best = -1;
  int64_t best_score = INT64_MAX;
  for (int32_t i = 0; i < ui->prev_count; ++i) {
    if (i == f || !(ui->prev[i].focus & MP_UI_FOCUSABLE) || prev_layer_of(ui, i) != scope)
      continue;
    if (wrap >= 0 && !prev_inside(ui, i, wrap))
      continue;
    int64_t score = direction_score(ui->prev[f].box, ui->prev[i].box, action);
    if (score >= 0 && score < best_score) {
      best_score = score;
      best = i;
    }
  }
  if (best < 0 && wrap >= 0) {
    for (int32_t i = 0; i < ui->prev_count; ++i) {
      if (i == f || !(ui->prev[i].focus & MP_UI_FOCUSABLE) || prev_layer_of(ui, i) != scope ||
          !prev_inside(ui, i, wrap))
        continue;
      int64_t score = wrap_score(ui->prev[f].box, ui->prev[i].box, action);
      if (score < best_score) {
        best_score = score;
        best = i;
      }
    }
  }
  if (best < 0)
    return;
  /* Entering a focus group lands on its remembered element. */
  mp_ui_id target = ui->prev[best].id;
  for (int32_t g = ui->prev[best].parent; g >= 0; g = ui->prev[g].parent) {
    if ((ui->prev[g].focus & MP_UI_FOCUS_GROUP) && !prev_inside(ui, f, g)) {
      mp_ui_id remembered = group_memory(ui, ui->prev[g].id);
      int32_t r = find_prev(ui, remembered);
      if (r >= 0 && (ui->prev[r].focus & MP_UI_FOCUSABLE) && prev_inside(ui, r, g))
        target = remembered;
    }
  }
  ui->focus_id = target;
}

void mp_ui__route(mp_ui *ui, uint8_t action) {
  ui->deliver_action = 0;
  ui->deliver_to = 0;
  uint16_t bit = (uint16_t)(1u << action);
  for (int32_t i = find_prev(ui, ui->focus_id); i >= 0; i = ui->prev[i].parent) {
    if (ui->prev[i].handles & bit) {
      ui->deliver_action = action;
      ui->deliver_to = ui->prev[i].id;
      return;
    }
    if (ui->prev[i].layer == MP_UI_LAYER_MODAL)
      break; /* a modal layer keeps its actions */
  }
  if (is_direction(action))
    move_focus(ui, action);
}

/* ---- After each declaration ---- */

static bool focusable(const mp_ui *ui, int32_t i) { return i >= 0 && (ui->nodes[i].style.focus & MP_UI_FOCUSABLE); }

static bool inside(const mp_ui *ui, int32_t node, int32_t ancestor) {
  if (ancestor < 0)
    return true;
  for (int32_t i = node; i >= 0; i = ui->nodes[i].parent)
    if (i == ancestor)
      return true;
  return false;
}

static int32_t layer_of(const mp_ui *ui, int32_t i) {
  for (; i >= 0; i = ui->nodes[i].parent)
    if (ui->nodes[i].style.layer == MP_UI_LAYER_MODAL)
      return i;
  return -1;
}

/* Focusable node i found under n: a group between them may hold a
 * remembered element to land on instead. */
static int32_t group_landing(mp_ui *ui, int32_t i, int32_t n) {
  int32_t land = i;
  for (int32_t g = ui->nodes[i].parent; g >= 0 && g != n; g = ui->nodes[g].parent) {
    if (ui->nodes[g].style.focus & MP_UI_FOCUS_GROUP) {
      int32_t r = mp_ui__find_node(ui, group_memory(ui, ui->nodes[g].id));
      if (focusable(ui, r) && inside(ui, r, g))
        land = r;
    }
  }
  return land;
}

/* A focusable element for a request on node n: n itself, a group's
 * remembered element, or the first focusable descendant in its layer. */
static int32_t resolve(mp_ui *ui, int32_t n) {
  if (n < 0)
    return -1;
  if (focusable(ui, n))
    return n;
  if (ui->nodes[n].style.focus & MP_UI_FOCUS_GROUP) {
    int32_t r = mp_ui__find_node(ui, group_memory(ui, ui->nodes[n].id));
    if (focusable(ui, r) && inside(ui, r, n))
      return r;
  }
  int32_t layer = layer_of(ui, n);
  for (int32_t i = n + 1; i < ui->node_count; ++i) { /* descendants follow their ancestor */
    if (!inside(ui, i, n))
      break;
    if (focusable(ui, i) && layer_of(ui, i) == layer)
      return group_landing(ui, i, n);
  }
  return -1;
}

/* 2.10.0: the focused element f is still declared but no longer focusable (it became disabled): the nearest
 * focusable element in its layer, inside its innermost focus group when that group holds one. Elements after it
 * (below, or right on the same row) come first, nearest first; then those before it. Boxes are the last layout's. */
static int32_t nearest_enabled(mp_ui *ui, int32_t f) {
  mp_ui_rect fb;
  if (mp_layout__element_box(ui->layout, ui->nodes[f].id, &fb) != 0)
    return -1;
  int32_t layer = layer_of(ui, f);
  int32_t group = -1;
  for (int32_t g = ui->nodes[f].parent; g >= 0 && group < 0; g = ui->nodes[g].parent)
    if (ui->nodes[g].style.focus & MP_UI_FOCUS_GROUP)
      group = g;
  for (int pass = 0; pass < 2; ++pass) {
    int32_t best = -1;
    int64_t best_score = INT64_MAX;
    for (int32_t i = 0; i < ui->node_count; ++i) {
      if (i == f || !focusable(ui, i) || layer_of(ui, i) != layer || (pass == 0 && group >= 0 && !inside(ui, i, group)))
        continue;
      mp_ui_rect c;
      if (mp_layout__element_box(ui->layout, ui->nodes[i].id, &c) != 0)
        continue;
      int64_t dy = (int64_t)c.y - fb.y, dx = (int64_t)c.x - fb.x;
      bool after = dy > 0 || (dy == 0 && dx > 0);
      int64_t score = (after ? 0 : (int64_t)1 << 60) + (dy < 0 ? -dy : dy) * 0x10000 + (dx < 0 ? -dx : dx);
      if (score < best_score) {
        best_score = score;
        best = i;
      }
    }
    if (best >= 0)
      return best;
  }
  return -1;
}

bool mp_ui__focus_fixup(mp_ui *ui) {
  mp_ui_id before = ui->focus_id;
  /* A declared group keeps its memory while focus is elsewhere: state not touched for a few frames is dropped. */
  for (int32_t i = 0; i < ui->node_count; ++i)
    if (ui->nodes[i].style.focus & MP_UI_FOCUS_GROUP)
      (void)group_memory(ui, ui->nodes[i].id);
  if (ui->focus_request) {
    int32_t r = resolve(ui, mp_ui__find_node(ui, ui->focus_request));
    if (r >= 0)
      ui->focus_id = ui->nodes[r].id;
    ui->focus_request = 0;
  }
  /* Modal layers: the topmost (declared last) holds focus. */
  int32_t top = -1;
  for (int32_t i = ui->node_count - 1; i >= 0; --i) {
    if (ui->nodes[i].style.layer == MP_UI_LAYER_MODAL) {
      top = i;
      break;
    }
  }
  while (ui->scope_depth > 0) {
    int32_t s = mp_ui__find_node(ui, ui->scopes[ui->scope_depth - 1].scope);
    if (s >= 0 && s == top)
      break;
    if (s >= 0 && top >= 0 && inside(ui, top, s))
      break; /* a nested layer opened inside it */
    ui->scope_depth--;
    int32_t f = mp_ui__find_node(ui, ui->focus_id);
    if (f < 0 || !focusable(ui, f) || layer_of(ui, f) == s || s < 0)
      ui->focus_id = ui->scopes[ui->scope_depth].opener;
  }
  if (top >= 0 && (ui->scope_depth == 0 || ui->scopes[ui->scope_depth - 1].scope != ui->nodes[top].id) &&
      ui->scope_depth < (int)(sizeof(ui->scopes) / sizeof(ui->scopes[0]))) {
    ui->scopes[ui->scope_depth].scope = ui->nodes[top].id;
    ui->scopes[ui->scope_depth].opener = before;
    ui->scope_depth++;
  }
  int32_t f = mp_ui__find_node(ui, ui->focus_id);
  if (f >= 0 && !focusable(ui, f) && layer_of(ui, f) == top) {
    int32_t near = nearest_enabled(ui, f);
    if (near >= 0) {
      ui->focus_id = ui->nodes[near].id;
      f = near;
    }
  }
  if (!focusable(ui, f) || layer_of(ui, f) != top) {
    int32_t r = resolve(ui, top >= 0 ? top : (ui->node_count > 0 ? 0 : -1));
    ui->focus_id = r >= 0 ? ui->nodes[r].id : 0;
    f = r;
  }
  if (f >= 0)
    remember(ui, f);
  /* Later passes ask "focus within?" before the focused element is declared again. */
  ui->focus_path_len = 0;
  ui->focus_path_of = f >= 0 ? ui->focus_id : 0;
  for (int32_t i = f >= 0 ? ui->nodes[f].parent : -1;
       i >= 0 && ui->focus_path_len < (int)(sizeof(ui->focus_path) / sizeof(ui->focus_path[0]));
       i = ui->nodes[i].parent)
    ui->focus_path[ui->focus_path_len++] = ui->nodes[i].id;
  return ui->focus_id != before;
}

/* ---- After each layout ---- */

void mp_ui__snapshot(mp_ui *ui) {
  ui->prev_count = ui->node_count;
  for (int32_t i = 0; i < ui->node_count; ++i) {
    const mp_ui__node *n = &ui->nodes[i];
    mp_ui__pnode *p = &ui->prev[i];
    p->id = n->id;
    p->parent = n->parent;
    p->focus = n->style.focus;
    p->layer = n->style.layer;
    p->handles = n->handles;
    p->box = (mp_ui_rect){0, 0, 0, 0};
    if (n->style.focus & MP_UI_FOCUSABLE)
      mp_layout__element_box(ui->layout, n->id, &p->box);
  }
  ui->prev_handler_count = 0;
  ui->prev_text_used = 0;
  for (int i = 0; i < ui->handler_count; ++i) {
    const mp_ui__handler *h = &ui->handlers[i];
    size_t len = strlen(h->legend);
    if (ui->prev_text_used + len + 1 > ui->prev_text_capacity)
      break;
    char *copy = ui->prev_text + ui->prev_text_used;
    memcpy(copy, h->legend, len + 1);
    ui->prev_text_used += len + 1;
    ui->prev_handlers[ui->prev_handler_count++] = (mp_ui__handler){h->node, h->action, copy};
  }
}
