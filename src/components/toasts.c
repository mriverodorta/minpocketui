/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Toasts: queued messages in a layer above everything that never take focus. */
#include "components-internal.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

enum { STACKS = 4, ICON_PX = MP_UI_TOAST_ICON_SIZE * MP_UI_TOAST_ICON_SIZE };

typedef struct toast {
  uint32_t seq; /* element index: identity while it moves up */
  uint8_t type;
  bool has_icon;
  uint32_t duration_ms;
  uint64_t expires_us; /* 0 while queued; set when it is first shown */
  char message[MP_UI_TOAST_TEXT_MAX + 1];
  uint8_t mask[ICON_PX];
  uint32_t icon[ICON_PX]; /* the mask in the accent colour, for the image element */
  uint32_t icon_generation;
} toast;

typedef struct stack {
  uint32_t key; /* hash of the stack's name */
  uint32_t next_seq;
  unsigned count;
  toast entries[MP_UI_TOAST_QUEUE];
} stack;

struct mp_ui__toasts {
  stack *stacks[STACKS];
};

static uint32_t key_hash(const char *key) {
  key = key ? key : "";
  return mp_ui__hash_bytes(0x70a57u, key, strlen(key)) | 1u;
}

static stack *find(const mp_ui *ui, const char *key) {
  if (!ui || !ui->toasts)
    return NULL;
  uint32_t k = key_hash(key);
  for (int i = 0; i < STACKS; ++i)
    if (ui->toasts->stacks[i] && ui->toasts->stacks[i]->key == k)
      return ui->toasts->stacks[i];
  return NULL;
}

static stack *find_or_add(mp_ui *ui, const char *key) {
  stack *s = find(ui, key);
  if (s)
    return s;
  if (!ui->toasts && !(ui->toasts = calloc(1, sizeof(*ui->toasts))))
    return NULL;
  for (int i = 0; i < STACKS; ++i) {
    if (ui->toasts->stacks[i])
      continue;
    if (!(s = calloc(1, sizeof(*s))))
      return NULL;
    s->key = key_hash(key);
    s->next_seq = 1;
    return ui->toasts->stacks[i] = s;
  }
  return NULL;
}

void mp_ui__toasts_free(mp_ui *ui) {
  if (!ui->toasts)
    return;
  for (int i = 0; i < STACKS; ++i)
    free(ui->toasts->stacks[i]);
  free(ui->toasts);
  ui->toasts = NULL;
}

/* The accent of each type: the bar at the left edge, the glyph and the icon. */
static uint8_t accent(uint8_t type) {
  static const uint8_t colors[] = {MP_UI_C_FG_MUTED, MP_UI_C_ACCENT, MP_UI_C_INFO, MP_UI_C_WARNING, MP_UI_C_DANGER};
  return colors[type];
}

static uint32_t default_duration(const char *message) {
  unsigned characters = 0;
  for (const unsigned char *c = (const unsigned char *)message; *c; ++c)
    characters += (*c & 0xc0) != 0x80;
  if (characters <= 16)
    return 2000;
  if (characters >= 136)
    return 5000;
  return 2000 + (characters - 16) * 25;
}

bool mp_ui_toast_post(mp_ui *ui, const char *key, const mp_ui_toast *t) {
  if (!ui || !t || !t->message || t->type > MP_UI_TOAST_ERROR)
    return false;
  const char *message = t->message;
  while (*message == ' ' || *message == '\t' || *message == '\n' || *message == '\r')
    ++message;
  size_t length = strlen(message);
  if (!length || length > MP_UI_TOAST_TEXT_MAX)
    return false;
  stack *s = find_or_add(ui, key);
  if (!s || s->count >= MP_UI_TOAST_QUEUE)
    return false;
  for (unsigned i = 0; i < s->count; ++i) {
    const toast *e = &s->entries[i];
    if (e->type == t->type && e->has_icon == (t->icon != NULL) && !strcmp(e->message, message) &&
        (!t->icon || !memcmp(e->mask, t->icon, ICON_PX)))
      return false;
  }
  toast *e = &s->entries[s->count++];
  memset(e, 0, sizeof(*e));
  e->seq = s->next_seq++;
  e->type = t->type;
  e->duration_ms = t->duration_ms ? t->duration_ms : default_duration(message);
  memcpy(e->message, message, length + 1);
  if (t->icon) {
    e->has_icon = true;
    memcpy(e->mask, t->icon, ICON_PX);
    uint32_t rgb = mp_ui__color(ui, accent(t->type)) & 0x00ffffffu;
    for (int i = 0; i < ICON_PX; ++i)
      e->icon[i] = (uint32_t)e->mask[i] << 24 | rgb;
    e->icon_generation = e->seq;
  }
  ui->invalidated = true;
  return true;
}

unsigned mp_ui_toast_count(const mp_ui *ui, const char *key) {
  const stack *s = find(ui, key);
  return s ? s->count : 0;
}

void mp_ui_toast_clear(mp_ui *ui, const char *key) {
  stack *s = find((const mp_ui *)ui, key);
  if (s && s->count) {
    s->count = 0;
    ui->invalidated = true;
  }
}

/* Drops toasts whose time is up and starts the clock of those that become visible. */
static void advance(mp_ui *ui, stack *s) {
  unsigned write = 0;
  for (unsigned read = 0; read < s->count; ++read) {
    toast *e = &s->entries[read];
    if (e->expires_us && e->expires_us <= ui->now_us)
      continue;
    if (!e->expires_us && write < MP_UI_TOAST_VISIBLE)
      e->expires_us = ui->now_us + (uint64_t)e->duration_ms * 1000u;
    if (write != read)
      s->entries[write] = *e;
    ++write;
  }
  s->count = write;
  for (unsigned i = 0; i < s->count && i < MP_UI_TOAST_VISIBLE; ++i)
    mp_ui__wake_at(ui, s->entries[i].expires_us);
}

static void declare_toast(mp_ui *ui, const toast *e) {
  /* Logical sizes, as the v1 toast: 12 padding, a 32 icon cell and 10 gap, at most 3/5 of the width. */
  int pad = mp_ui_theme_space(ui->theme, MP_UI_SP_3), gap = mp_ui_theme_space(ui->theme, MP_UI_SP_2_5);
  int bar = mp_ui__border_px(ui, MP_UI_B_3) / ui->scale, edge = mp_ui__border_px(ui, MP_UI_B_1) / ui->scale;
  static const char *const glyphs[] = {NULL, "i", "!", "!", "X"};
  const char *glyph = e->has_icon ? NULL : glyphs[e->type];
  int icon_space = e->has_icon || glyph ? MP_UI_TOAST_ICON_SIZE + gap : 0;
  int chrome = bar + 2 * pad + icon_space + edge;
  int width = chrome + mp_ui__text_px(ui, e->message, MP_UI_T_XS), max = ui->width * 3 / 5;
  if (width > max)
    width = max;
  uint8_t color = accent(e->type);
  mp_ui_open(ui, "toast", e->seq,
             ST(.dir = MP_UI_DIR_ROW, .w = MP_UI_PX(width), .bg = MP_UI_C_SURFACE, .border = MP_UI_B_1,
                .border_color = MP_UI_C_BORDER, .presence = MP_UI_PRESENCE_FADE));
  MP_UI_BOX(ui, "accent", .w = MP_UI_PX(bar), .h = MP_UI_GROW(1), .bg = color) {}
  MP_UI_ROW(ui, "body", .w = MP_UI_GROW(1), .p = MP_UI_SP_3, .pl = MP_UI_SP_2_5, .gap = MP_UI_SP_2_5,
            .align = MP_UI_ALIGN_CENTER) {
    if (e->has_icon) {
      mp_ui_image image = {.size = sizeof(image), .pixels = e->icon, .width = MP_UI_TOAST_ICON_SIZE,
                           .height = MP_UI_TOAST_ICON_SIZE, .generation = e->icon_generation};
      mp_ui_image_element(ui, "icon", &image, MP_UI_FIT_CONTAIN, NULL);
    } else if (glyph) {
      MP_UI_BOX(ui, "glyph", .w = MP_UI_PX(MP_UI_TOAST_ICON_SIZE), .h = MP_UI_PX(MP_UI_TOAST_ICON_SIZE),
                .align = MP_UI_ALIGN_CENTER, .justify = MP_UI_ALIGN_CENTER) {
        mp_ui_text(ui, "text", glyph, ST(.type = MP_UI_T_SM, .fg = color, .lines = 1));
      }
    }
    mp_ui_text(ui, "text", e->message, ST(.w = MP_UI_GROW(1), .type = MP_UI_T_XS, .fg = MP_UI_C_FG, .lines = 6, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
  }
  mp_ui_close(ui);
}

void mp_ui_toast_stack(mp_ui *ui, const char *key, const mp_ui_toast_stack_props *props) {
  if (!ui || !ui->declaring)
    return;
  int top = props && (!props->size || props->size >= offsetof(mp_ui_toast_stack_props, top) + sizeof(int)) ? props->top : 0;
  stack *s = find(ui, key);
  if (s)
    advance(ui, s);
  mp_ui_open(ui, key, 0,
             ST(.layer = MP_UI_LAYER_TOAST, .dir = MP_UI_DIR_COL, .align = MP_UI_ALIGN_END, .gap = MP_UI_SP_2,
                .pr = MP_UI_SP_4, .pt = top > 0 ? 0 : MP_UI_SP_4));
  if (top > 0)
    MP_UI_BOX(ui, "inset", .w = MP_UI_PX(1), .h = MP_UI_PX(top)) {}
  for (unsigned i = 0; s && i < s->count && i < MP_UI_TOAST_VISIBLE; ++i)
    declare_toast(ui, &s->entries[i]);
  mp_ui_close(ui);
}
