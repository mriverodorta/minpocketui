/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#include "internal.h"
#include "core/canvas.h"

#include <errno.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

/* The 2.0.0 base layout of each config struct: what size == 0 means. */
/* What a style with size 0 covers: the fields up to 2.0.0-pre.4 (fields appended later read as unset). */
#define STYLE_BASE_SIZE offsetof(mp_ui_style, opacity)
#define CONFIG_BASE_SIZE sizeof(mp_ui_config)
#define IMAGE_BASE_SIZE sizeof(mp_ui_image)

static void copy_sized(void *dst, size_t dst_size, const void *src, uint32_t src_size, size_t base) {
  size_t n = src_size ? (src_size < dst_size ? src_size : dst_size) : base;
  memset(dst, 0, dst_size);
  if (src)
    memcpy(dst, src, n);
}

uint32_t mp_ui__hash_bytes(uint32_t seed, const void *data, size_t len) {
  const unsigned char *p = data;
  uint32_t h = seed ? seed : 2166136261u;
  for (size_t i = 0; i < len; ++i) {
    h ^= p[i];
    h *= 16777619u;
  }
  return h;
}

mp_ui_id mp_ui__make_id(mp_ui_id parent, const char *key, unsigned index) {
  uint32_t h = mp_ui__hash_bytes(2166136261u, &parent, sizeof(parent));
  if (key)
    h = mp_ui__hash_bytes(h, key, strlen(key));
  h = mp_ui__hash_bytes(h, &index, sizeof(index));
  return h ? h : 1; /* 0 is reserved for "no element" */
}

mp_ui *mp_ui_create(const mp_ui_config *config) {
  mp_ui_config c;
  copy_sized(&c, sizeof(c), config, config ? config->size : 0, CONFIG_BASE_SIZE);
  if (!config || c.width <= 0 || c.height <= 0 || c.scale < 0 || c.scale > 8 || c.max_elements < 0)
    return NULL;
  int scale = c.scale ? c.scale : 1;
  if ((long)c.width * scale > 8192 || (long)c.height * scale > 8192)
    return NULL;
  int max_elements = c.max_elements ? c.max_elements : 1024;
  size_t text_bytes = c.text_bytes ? c.text_bytes : 64 * 1024;

  mp_ui *ui = calloc(1, sizeof(*ui));
  if (!ui)
    return NULL;
  ui->width = c.width;
  ui->height = c.height;
  ui->scale = scale;
  ui->theme = c.theme ? c.theme : mp_ui_theme_default();
  ui->ambient_idle_ms = 60000;
  ui->layout_check = mp_ui__layout_check_mode(getenv("MP_UI_LAYOUT_CHECK"));
  ui->node_capacity = max_elements;
  ui->nodes = calloc((size_t)max_elements, sizeof(*ui->nodes));
  ui->frame_text_capacity = text_bytes;
  ui->frame_text = malloc(text_bytes);
  for (int i = 0; i < 2; ++i) {
    ui->lists[i].capacity = max_elements * 4 + 64;
    ui->lists[i].cmds = calloc((size_t)ui->lists[i].capacity, sizeof(mp_ui__cmd));
    ui->lists[i].text_capacity = text_bytes;
    ui->lists[i].text = malloc(text_bytes);
  }
  ui->layout = mp_layout__create(ui, max_elements);
  ui->handler_capacity = max_elements;
  ui->handlers = calloc((size_t)max_elements, sizeof(*ui->handlers));
  ui->prev = calloc((size_t)max_elements, sizeof(*ui->prev));
  ui->prev_handlers = calloc((size_t)max_elements, sizeof(*ui->prev_handlers));
  ui->prev_text_capacity = 16 * 1024;
  ui->prev_text = malloc(ui->prev_text_capacity);
  ui->last_node = -1;
  if (!ui->nodes || !ui->frame_text || !ui->lists[0].cmds || !ui->lists[1].cmds || !ui->lists[0].text ||
      !ui->lists[1].text || !ui->layout || !ui->handlers || !ui->prev || !ui->prev_handlers || !ui->prev_text) {
    mp_ui_destroy(ui);
    return NULL;
  }
  ui->invalidated = true;
  ui->force_full = true;
  ui->stats.size = (uint32_t)sizeof(ui->stats);
  return ui;
}

void mp_ui_destroy(mp_ui *ui) {
  if (!ui)
    return;
  mp_layout__destroy(ui->layout);
  for (int i = 0; i < 2; ++i) {
    free(ui->lists[i].cmds);
    free(ui->lists[i].text);
  }
  mp_ui__layers_free(ui);
  mp_ui__toasts_free(ui);
  mp_ui__backdrops_free(ui);
  mp_ui__keyboard_free(ui);
  free(ui->frame_text);
  free(ui->nodes);
  free(ui->handlers);
  free(ui->prev);
  free(ui->prev_handlers);
  free(ui->prev_text);
  free(ui);
}

void mp_ui_invalidate(mp_ui *ui) {
  if (ui)
    ui->invalidated = true;
}

void mp_ui_resize(mp_ui *ui, int width, int height) {
  if (!ui || width <= 0 || height <= 0 || (long)width * ui->scale > 8192 || (long)height * ui->scale > 8192)
    return;
  if (width != ui->width || height != ui->height) {
    ui->width = width;
    ui->height = height;
    ui->invalidated = true;
    ui->force_full = true;
  }
}

void mp_ui_output_size(const mp_ui *ui, int *width, int *height) {
  if (width)
    *width = ui ? ui->width * ui->scale : 0;
  if (height)
    *height = ui ? ui->height * ui->scale : 0;
}

int mp_ui_last_error(const mp_ui *ui) { return ui ? ui->error : EINVAL; }

/* ---- Declaration ---- */

static mp_ui_id current_parent_id(const mp_ui *ui) {
  int32_t top = ui->open_depth ? ui->open_stack[ui->open_depth - 1] : -1;
  return top >= 0 ? ui->nodes[top].id : 0;
}

mp_ui_id mp_ui_id_of(const mp_ui *ui, const char *key, unsigned index) {
  return ui ? mp_ui__make_id(current_parent_id(ui), key, index) : 0;
}

mp_ui_id mp_ui_id_child(mp_ui_id parent, const char *key, unsigned index) {
  return mp_ui__make_id(parent, key, index);
}

mp_ui_id mp_ui_last_id(const mp_ui *ui) { return ui ? ui->last_id : 0; }

static mp_ui__node *add_node(mp_ui *ui, uint8_t kind, const char *key, unsigned index, const mp_ui_style *style) {
  if (!ui || !ui->declaring) {
    if (ui)
      ui->error = EINVAL;
    return NULL;
  }
  if (ui->node_count >= ui->node_capacity) {
    ui->error = ENOSPC;
    return NULL;
  }
  if (ui->overflow_depth > 0 || (ui->open_depth > 0 && ui->open_stack[ui->open_depth - 1] < 0)) {
    ui->error = ui->error ? ui->error : EINVAL; /* inside an element that failed */
    return NULL;
  }
  int32_t parent = ui->open_depth ? ui->open_stack[ui->open_depth - 1] : -1;
  mp_ui_id id = mp_ui__make_id(parent >= 0 ? ui->nodes[parent].id : 0, key, index);
  /* Siblings must have distinct keys. */
  if (parent >= 0) {
    for (int32_t s = ui->nodes[parent].first; s >= 0; s = ui->nodes[s].next) {
      if (ui->nodes[s].id == id) {
        ui->error = EINVAL;
        return NULL;
      }
    }
  } else if (ui->node_count > 0) {
    ui->error = EINVAL; /* only one root */
    return NULL;
  }
  int32_t index_new = ui->node_count++;
  mp_ui__node *n = &ui->nodes[index_new];
  memset(n, 0, sizeof(*n));
  n->id = id;
  n->parent = parent;
  n->first = n->last = n->next = -1;
  if (key) {
    size_t k = strlen(key);
    if (k >= sizeof(n->key))
      k = sizeof(n->key) - 1;
    memcpy(n->key, key, k);
  }
  n->index = index;
  n->kind = kind;
  copy_sized(&n->style, sizeof(n->style), style, style ? style->size : 0, STYLE_BASE_SIZE);
  if (n->style.bg == MP_UI_C_FOCUS_BG && !(n->style.bg_argb >> 24))
    n->selection = MP_UI__SEL_FILL; /* 2.21.0: the focus fill is the selected item's highlight */
  /* Inherited text props. */
  const mp_ui__node *p = parent >= 0 ? &ui->nodes[parent] : NULL;
  n->fg = n->style.fg ? n->style.fg : (p ? p->fg : MP_UI_C_FG);
  n->fg_argb = n->style.fg_argb >> 24 ? n->style.fg_argb : n->style.fg ? 0 : (p ? p->fg_argb : 0);
  n->type = n->style.type ? n->style.type : (p ? p->type : MP_UI_T_MD);
  n->line_rows = n->style.line_rows ? (n->style.line_rows > MP_UI__GLYPH_HEIGHT ? MP_UI__GLYPH_HEIGHT : n->style.line_rows)
                                    : (p ? p->line_rows : MP_UI__GLYPH_HEIGHT);
  n->builtin_glyphs = ui->builtin_glyphs > 0 || (p && p->builtin_glyphs);
  if (p) {
    mp_ui__node *pm = &ui->nodes[parent];
    if (pm->last >= 0)
      ui->nodes[pm->last].next = index_new;
    else
      pm->first = index_new;
    pm->last = index_new;
  }
  ui->last_id = id;
  ui->last_node = index_new;
  return n;
}

static void open_node(mp_ui *ui, uint8_t kind, const char *key, unsigned index, const mp_ui_style *style) {
  mp_ui__node *n = add_node(ui, kind, key, index, style);
  if (!ui)
    return;
  if (ui->open_depth >= (int)(sizeof(ui->open_stack) / sizeof(ui->open_stack[0]))) {
    ui->error = ENOSPC;
    ui->overflow_depth++; /* keep close() balanced */
    return;
  }
  /* A failed node still takes a slot (-1) so that close() stays balanced. */
  ui->open_stack[ui->open_depth++] = n ? (int32_t)(n - ui->nodes) : -1;
}

void mp_ui_open(mp_ui *ui, const char *key, unsigned index, const mp_ui_style *style) {
  open_node(ui, MP_UI__NODE_BOX, key, index, style);
}

void mp_ui_open_stack(mp_ui *ui, const char *key, unsigned index, const mp_ui_style *style) {
  open_node(ui, MP_UI__NODE_STACK, key, index, style);
}

void mp_ui_close(mp_ui *ui) {
  if (!ui)
    return;
  if (ui->overflow_depth > 0) {
    ui->overflow_depth--;
    return;
  }
  if (!ui->declaring || ui->open_depth == 0) {
    ui->error = EINVAL;
    return;
  }
  ui->open_depth--;
}

void mp_ui_text(mp_ui *ui, const char *key, const char *utf8, const mp_ui_style *style) {
  mp_ui__node *n = add_node(ui, MP_UI__NODE_TEXT, key, 0, style);
  if (!n)
    return;
  size_t len = utf8 ? strlen(utf8) : 0;
  if (len > INT32_MAX || ui->frame_text_used + len + 1 > ui->frame_text_capacity) {
    ui->error = ENOSPC;
    len = 0;
  }
  char *dst = ui->frame_text + ui->frame_text_used;
  if (len)
    memcpy(dst, utf8, len);
  dst[len] = 0;
  ui->frame_text_used += len + 1;
  n->text = dst;
  n->text_len = (int32_t)len;
}

static mp_ui__node *image_node(mp_ui *ui, const char *key, const mp_ui_image *image, mp_ui_fit fit,
                               const mp_ui_style *style) {
  mp_ui__node *n = add_node(ui, MP_UI__NODE_IMAGE, key, 0, style);
  if (!n)
    return NULL;
  copy_sized(&n->image, sizeof(n->image), image, image ? image->size : 0, IMAGE_BASE_SIZE);
  if (!n->image.stride)
    n->image.stride = n->image.width;
  if (!n->image.pixels || n->image.width <= 0 || n->image.height <= 0 || n->image.stride < n->image.width)
    memset(&n->image, 0, sizeof(n->image));
  n->fit = (uint8_t)fit;
  return n;
}

void mp_ui_image_element(mp_ui *ui, const char *key, const mp_ui_image *image, mp_ui_fit fit,
                         const mp_ui_style *style) {
  image_node(ui, key, image, fit, style);
}

void mp_ui_picture(mp_ui *ui, const char *key, const mp_ui_picture_props *props, const mp_ui_style *style) {
  mp_ui_picture_props p;
  copy_sized(&p, sizeof(p), props, props ? props->size : 0, sizeof(p));
  mp_ui__node *n = image_node(ui, key, p.image, (mp_ui_fit)p.fit, style);
  if (!n)
    return;
  n->picture.on = 1;
  n->picture.handle = p.handle;
  for (int i = 0; i < 4; ++i)
    n->picture.fade[i] = p.fade[i] > 100 ? 100 : p.fade[i];
  n->picture.mask = p.mask == MP_UI_MASK_CURVE ? MP_UI_MASK_CURVE : MP_UI_MASK_NONE;
  n->picture.mask_left = p.mask_left > 99 ? 99 : p.mask_left;
  n->picture.mask_inset = p.mask_inset > 49 ? 49 : p.mask_inset;
  if (p.motion == MP_UI_MOTION_LOOP) {
    bool created;
    uint64_t *start = mp_ui__state_get(ui, mp_ui__hash_bytes(n->id, "motion", 6), sizeof(uint64_t), &created);
    bool moving = !ui->reduced_motion && ui->animations != MP_UI_ANIMATIONS_OFF;
    if (start && (created || !*start || !moving))
      *start = moving ? (ui->now_us ? ui->now_us : 1) : 0;
    n->picture.motion = MP_UI_MOTION_LOOP;
    n->picture.motion_start_us = start ? *start : 0;
    if (moving && start) {
      if (!ui->ambient && !ui->ambient_pictures && ui->ambient_next_us <= ui->now_us)
        ui->ambient_next_us = ui->now_us + (uint64_t)mp_ui__ambient_frame_us(ui);
      ui->ambient_pictures = true;
    }
  }
}

int mp_ui_picture_motion(const mp_ui *ui, mp_ui_id id, uint32_t *time_ms) {
  if (time_ms)
    *time_ms = 0;
  if (!ui)
    return -1;
  int32_t i = mp_ui__find_node(ui, id);
  if (i < 0)
    return -1;
  const mp_ui__picture *p = &ui->nodes[i].picture;
  if (p->motion != MP_UI_MOTION_LOOP || !p->motion_start_us || ui->reduced_motion ||
      ui->animations == MP_UI_ANIMATIONS_OFF)
    return 0;
  if (time_ms)
    *time_ms = ui->now_us > p->motion_start_us ? (uint32_t)((ui->now_us - p->motion_start_us) / 1000u) : 0;
  return 1;
}

bool mp_ui_motion_pictures(const mp_ui *ui) { return ui && ui->ambient_pictures; }

void mp_ui_set_external_pictures(mp_ui *ui, bool external) {
  if (ui)
    ui->external = external ? MP_UI_EXTERNAL_PICTURES : 0;
}

void mp_ui_set_external(mp_ui *ui, uint32_t flags) {
  if (ui)
    ui->external = flags & (MP_UI_EXTERNAL_PICTURES | MP_UI_EXTERNAL_IMAGES | MP_UI_EXTERNAL_LEVELS);
}

void mp_ui_set_placement(mp_ui *ui, mp_ui_placement placement) {
  if (!ui || !ui->declaring || ui->last_node < 0 || ui->last_node >= ui->node_count)
    return;
  mp_ui__node *n = &ui->nodes[ui->last_node];
  if (n->kind == MP_UI__NODE_IMAGE)
    n->placement = placement == MP_UI_PLACE_CPU ? MP_UI_PLACE_CPU : MP_UI_PLACE_AUTO;
}

int mp_ui_levels(const mp_ui *ui) {
  if (!ui)
    return -1;
  int n = ui->lists[ui->current].level_count;
  return n > 0 ? n : 1;
}

static void place_picture(const mp_ui__cmd *cmd, mp_ui_placed_picture *o) {
  memset(o, 0, sizeof(*o));
  o->size = sizeof(*o);
  o->handle = cmd->picture.handle;
  o->id = cmd->node;
  o->image = cmd->image;
  o->box = cmd->box;
  o->clip = cmd->clip;
  o->alpha = (uint8_t)(((cmd->color >> 24) * (255u - cmd->fade) + 127) / 255);
  o->fit = cmd->fit;
  o->mask = cmd->picture.mask;
  o->mask_left = cmd->picture.mask_left;
  o->mask_inset = cmd->picture.mask_inset;
  memcpy(o->fade, cmd->picture.fade, sizeof(o->fade));
}

int mp_ui_level_pictures(const mp_ui *ui, int level, mp_ui_placed_picture *out, int max) {
  if (!ui || max < 0 || (max > 0 && !out) || level < 0 || level >= mp_ui_levels(ui))
    return -1;
  const mp_ui__list *list = &ui->lists[ui->current];
  int n = 0;
  for (int i = 0; i < list->count; ++i) {
    const mp_ui__cmd *cmd = &list->cmds[i];
    if ((cmd->type != MP_UI__CMD_IMAGE && cmd->type != MP_UI__CMD_FILL) || !cmd->picture.external ||
        cmd->level != level)
      continue;
    if (n < max) {
      place_picture(cmd, &out[n]);
      if (cmd->type == MP_UI__CMD_FILL) { /* a fill: a 1x1 image of its colour, stretched over its box */
        out[n].image = (mp_ui_image){.size = sizeof(mp_ui_image), .pixels = &cmd->solid, .width = 1, .height = 1,
                                     .stride = 1, .generation = cmd->solid, .opaque = 1};
        out[n].fit = MP_UI_FIT_STRETCH;
      }
    }
    ++n;
  }
  return n;
}

int mp_ui_pictures(const mp_ui *ui, mp_ui_placed_picture *out, int max) {
  if (!ui || max < 0 || (max > 0 && !out))
    return -1;
  const mp_ui__list *list = &ui->lists[ui->current];
  int n = 0;
  for (int i = 0; i < list->count; ++i) {
    const mp_ui__cmd *cmd = &list->cmds[i];
    /* pictures as before 2.8.0, and images the host composes */
    if (cmd->type != MP_UI__CMD_IMAGE || !(cmd->picture.on || cmd->picture.external))
      continue;
    if (n < max)
      place_picture(cmd, &out[n]);
    ++n;
  }
  return n;
}

void mp_ui_canvas(mp_ui *ui, const char *key, const mp_ui_canvas_props *props, const mp_ui_style *style) {
  mp_ui__node *n = add_node(ui, MP_UI__NODE_CANVAS, key, 0, style);
  if (!n)
    return;
  copy_sized(&n->canvas, sizeof(n->canvas), props, props ? props->size : 0, sizeof(mp_ui_canvas_props));
}

void mp_ui_spacer(mp_ui *ui, const char *key) {
  mp_ui__node *n = add_node(ui, MP_UI__NODE_SPACER, key, 0, NULL);
  if (n)
    n->style.w = n->style.h = MP_UI_GROW(1); /* the layout keeps only the main axis */
}

void mp_ui_icon(mp_ui *ui, const char *key, uint16_t icon, const mp_ui_style *style) {
  mp_ui__node *n = add_node(ui, MP_UI__NODE_ICON, key, 0, style);
  if (n)
    n->icon = mp_ui__icon_mask(icon, NULL, NULL) ? icon : 0;
}

int mp_ui_icon_size(uint16_t icon, int *width, int *height) {
  int w = 0, h = 0;
  if (!mp_ui__icon_mask(icon, &w, &h))
    return -1;
  if (width)
    *width = w;
  if (height)
    *height = h;
  return 0;
}

int mp_ui_element_box(const mp_ui *ui, mp_ui_id id, mp_ui_rect *out) {
  if (!ui || !out || !id)
    return -1;
  return mp_layout__element_box(ui->layout, id, out);
}

/* ---- State store ---- */

void *mp_ui__state_get(mp_ui *ui, mp_ui_id id, size_t bytes, bool *created) {
  if (created)
    *created = false;
  if (!ui || !id || bytes > sizeof(ui->state[0].data))
    return NULL;
  uint32_t start = id % MP_UI__STATE_SLOTS;
  mp_ui__state_slot *free_slot = NULL;
  for (uint32_t i = 0; i < MP_UI__STATE_SLOTS; ++i) {
    mp_ui__state_slot *s = &ui->state[(start + i) % MP_UI__STATE_SLOTS];
    if (s->id == id) {
      s->last_seen = ui->declares;
      return s->data;
    }
    if (!s->id && !free_slot)
      free_slot = s;
  }
  if (!free_slot)
    return NULL;
  memset(free_slot, 0, sizeof(*free_slot));
  free_slot->id = id;
  free_slot->bytes = (uint16_t)bytes;
  free_slot->last_seen = ui->declares;
  if (created)
    *created = true;
  return free_slot->data;
}

void mp_ui__state_drop(mp_ui *ui, mp_ui_id id) {
  if (!id)
    return;
  uint32_t start = id % MP_UI__STATE_SLOTS;
  for (uint32_t i = 0; i < MP_UI__STATE_SLOTS; ++i) {
    mp_ui__state_slot *s = &ui->state[(start + i) % MP_UI__STATE_SLOTS];
    if (s->id == id) {
      memset(s, 0, sizeof(*s));
      return;
    }
  }
}

void mp_ui__state_sweep(mp_ui *ui) {
  for (int i = 0; i < MP_UI__STATE_SLOTS; ++i) {
    mp_ui__state_slot *s = &ui->state[i];
    if (s->id && ui->declares - s->last_seen > 2)
      memset(s, 0, sizeof(*s));
  }
}

/* 2.1.0: glyph sources (glyphs.h). A struct shorter than ours (an older caller) is copied as far as it goes. */

static void glyphs_changed(mp_ui *ui) {
  ui->glyph_serial++;
  ui->invalidated = true;
  ui->force_full = true;
}

int mp_ui_set_text_face(mp_ui *ui, const mp_ui_text_face *face) {
  if (!ui)
    return -1;
  mp_ui_text_face copy = {0};
  if (face) {
    copy_sized(&copy, sizeof(copy), face, face->size, sizeof(copy));
    if (!copy.glyph || !copy.metrics)
      return -1;
  }
  ui->face = copy;
  /* Clay's measure cache is keyed by fontId: a new face never reuses an old width (0 stays built-in Monogram). */
  ui->font_id = face ? (uint16_t)(ui->glyph_serial % 65535u + 1u) : 0;
  glyphs_changed(ui);
  return 0;
}

int mp_ui_set_icon_source(mp_ui *ui, const mp_ui_icon_source *source) {
  if (!ui)
    return -1;
  mp_ui_icon_source copy = {0};
  if (source) {
    copy_sized(&copy, sizeof(copy), source, source->size, sizeof(copy));
    if (!copy.icon)
      return -1;
  }
  ui->icons = copy;
  glyphs_changed(ui);
  return 0;
}
