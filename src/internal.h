/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Engine internals shared by the engine, layout and render units. Not public. */
#ifndef MP_UI_INTERNAL_H
#define MP_UI_INTERNAL_H

#include <minpocket/ui/ui.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "default-tokens.h"

struct mp_ui_theme {
  uint32_t color[MP_UI__COLOR_COUNT];
  uint16_t space[MP_UI__SPACE_COUNT];
  uint16_t radius[MP_UI__RADIUS_COUNT];
  uint8_t type_scale[MP_UI__TYPE_COUNT];
  uint8_t border[MP_UI__BORDER_COUNT];
  uint16_t duration_ms[MP_UI__DURATION_COUNT];
  uint16_t size[MP_UI__SIZE_COUNT];
  bool is_default;
};

/* ---- Declared tree (rebuilt on each declare) ---- */

enum { MP_UI__NODE_BOX, MP_UI__NODE_STACK, MP_UI__NODE_TEXT, MP_UI__NODE_IMAGE, MP_UI__NODE_SPACER };

typedef struct mp_ui__node {
  mp_ui_id id;
  int32_t parent, first, last, next; /* indices, -1 = none */
  uint8_t kind;
  uint8_t fit; /* image */
  mp_ui_style style;
  uint8_t fg, type; /* inherited, resolved tokens */
  const char *text; /* in the frame text pool */
  int32_t text_len;
  mp_ui_image image;
} mp_ui__node;

/* ---- Render list ---- */

enum { MP_UI__CMD_FILL, MP_UI__CMD_BORDER, MP_UI__CMD_TEXT, MP_UI__CMD_IMAGE };

typedef struct mp_ui__cmd {
  uint32_t key;  /* hash(node id, sub index): identity across frames */
  uint32_t hash; /* content hash: equal hash = identical pixels */
  uint8_t type;
  uint8_t fit;
  uint16_t border[4]; /* left, right, top, bottom */
  mp_ui_rect box;
  mp_ui_rect clip; /* already intersected with the output */
  uint32_t color;
  int scale;        /* text pixel scale */
  const char *text; /* in the list's own text pool */
  int32_t text_len;
  mp_ui_image image;
} mp_ui__cmd;

typedef struct mp_ui__list {
  mp_ui__cmd *cmds;
  int count, capacity;
  char *text;
  size_t text_used, text_capacity;
} mp_ui__list;

/* ---- Damage history ---- */

enum { MP_UI__HISTORY = 4 };

typedef struct mp_ui__damage {
  mp_ui_rect rects[MP_UI_MAX_DAMAGE_RECTS];
  int count;
  bool full;
} mp_ui__damage;

/* ---- State store: small per-element records that survive frames ---- */

typedef struct mp_ui__state_slot {
  mp_ui_id id; /* 0 = free */
  uint32_t last_seen;
  uint16_t bytes;
  _Alignas(8) unsigned char data[48];
} mp_ui__state_slot;

enum { MP_UI__STATE_SLOTS = 256 };

typedef struct mp_layout mp_layout;

struct mp_ui {
  int width, height, scale; /* logical size and scale */
  const mp_ui_theme *theme;
  int error;

  /* declaration */
  mp_ui__node *nodes;
  int node_count, node_capacity;
  int32_t open_stack[64];
  int open_depth;
  int overflow_depth;
  uint32_t declares; /* completed declarations */
  char *frame_text;
  size_t frame_text_used, frame_text_capacity;
  bool declaring;
  bool invalidated;
  bool force_full; /* first frame or resize */
  mp_ui_id last_id;

  mp_layout *layout;

  /* render lists: previous and current */
  mp_ui__list lists[2];
  int current; /* index of the newest list */
  uint32_t frame; /* number of completed steps */
  mp_ui__damage history[MP_UI__HISTORY]; /* history[frame % HISTORY] = damage of that frame */

  mp_ui__state_slot state[MP_UI__STATE_SLOTS];

  /* perf HUD */
  mp_ui_stats stats;
  bool hud, hud_dirty; /* hud_dirty: its rectangle needs a repaint next step */
};

/* Monotonic clock in microseconds. */
uint64_t mp_ui__now_us(void);
/* The HUD's rectangle in output pixels (clipped to the output). */
mp_ui_rect mp_ui__hud_rect(const mp_ui *ui);
struct mp_ui__canvas;
/* Paints the HUD; the caller sets the canvas clip. */
void mp_ui__hud_paint(const mp_ui *ui, struct mp_ui__canvas *canvas);

/* Token resolution at the engine's scale. */
int mp_ui__space_px(const mp_ui *ui, uint8_t token);
int mp_ui__size_px(const mp_ui *ui, uint8_t token);
int mp_ui__border_px(const mp_ui *ui, uint8_t token);
int mp_ui__radius_px(const mp_ui *ui, uint8_t token);
int mp_ui__type_scale(const mp_ui *ui, uint8_t token); /* includes the UI scale */
uint32_t mp_ui__color(const mp_ui *ui, uint8_t token);

/* FNV-1a based ID hashing. */
uint32_t mp_ui__hash_bytes(uint32_t seed, const void *data, size_t len);
mp_ui_id mp_ui__make_id(mp_ui_id parent, const char *key, unsigned index);

/* State store: returns zeroed storage the first time an ID asks for it
 * (*created = true), the same storage afterwards; NULL when the store is
 * full or bytes is too large. Entries not touched for 2 declarations are
 * evicted by mp_ui__state_sweep(). */
void *mp_ui__state_get(mp_ui *ui, mp_ui_id id, size_t bytes, bool *created);
void mp_ui__state_sweep(mp_ui *ui);

/* Layout: solver behind an internal interface (Clay today). */
mp_layout *mp_layout__create(mp_ui *ui, int max_elements);
void mp_layout__destroy(mp_layout *layout);
/* Lays out ui->nodes for the output size and appends commands to list. */
int mp_layout__run(mp_layout *layout, mp_ui *ui, mp_ui__list *list);
int mp_layout__element_box(const mp_layout *layout, mp_ui_id id, mp_ui_rect *out);

/* Render list helpers. */
void mp_ui__list_reset(mp_ui__list *list);
mp_ui__cmd *mp_ui__list_push(mp_ui *ui, mp_ui__list *list);
const char *mp_ui__list_text(mp_ui *ui, mp_ui__list *list, const char *text, int32_t len);
void mp_ui__cmd_finish(mp_ui__cmd *cmd); /* computes cmd->hash */

/* Damage between two lists, merged to at most MP_UI_MAX_DAMAGE_RECTS. */
void mp_ui__diff(const mp_ui__list *previous, const mp_ui__list *current, int out_w, int out_h,
                 mp_ui__damage *damage);
void mp_ui__damage_add(mp_ui__damage *damage, mp_ui_rect rect, int out_w, int out_h);

mp_ui_rect mp_ui__rect_intersect(mp_ui_rect a, mp_ui_rect b);
mp_ui_rect mp_ui__rect_union(mp_ui_rect a, mp_ui_rect b);

#endif
