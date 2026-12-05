/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#ifndef MINPOCKET_UI_STYLE_H
#define MINPOCKET_UI_STYLE_H

#include <stdint.h>

#include <minpocket/ui/export.h>
#include <minpocket/ui/tokens.h>

MP_UI_BEGIN_DECLS

/* A length along one axis. Zero is FIT (size to content). */
typedef enum mp_ui_len_kind {
  MP_UI_LEN_FIT = 0,
  MP_UI_LEN_GROW,  /* take the free space (value: weight; 2.0.0-pre.2 treats all weights as equal) */
  MP_UI_LEN_FIXED, /* token: an mp_ui_size */
  MP_UI_LEN_PCT,   /* value: percent of the parent's content box, 1..100 */
} mp_ui_len_kind;

typedef struct mp_ui_len {
  uint8_t kind;   /* mp_ui_len_kind */
  uint8_t token;  /* mp_ui_size for FIXED */
  uint16_t value; /* weight for GROW, percent for PCT */
} mp_ui_len;

#define MP_UI_FIT ((mp_ui_len){MP_UI_LEN_FIT, 0, 0})
#define MP_UI_GROW(weight) ((mp_ui_len){MP_UI_LEN_GROW, 0, (uint16_t)(weight)})
#define MP_UI_FIXED(size_token) ((mp_ui_len){MP_UI_LEN_FIXED, (uint8_t)(size_token), 0})
#define MP_UI_PCT(percent) ((mp_ui_len){MP_UI_LEN_PCT, 0, (uint16_t)(percent)})

typedef enum mp_ui_dir { MP_UI_DIR_COL = 0, MP_UI_DIR_ROW } mp_ui_dir;
/* Cross-axis alignment of children, and main-axis justification. */
typedef enum mp_ui_align { MP_UI_ALIGN_START = 0, MP_UI_ALIGN_CENTER, MP_UI_ALIGN_END } mp_ui_align;
typedef enum mp_ui_overflow { MP_UI_OVERFLOW_CLIP = 0, MP_UI_OVERFLOW_ELLIPSIS } mp_ui_overflow;
typedef enum mp_ui_text_align { MP_UI_TEXT_START = 0, MP_UI_TEXT_CENTER, MP_UI_TEXT_END } mp_ui_text_align;

/* Style props, all tokens. Zero means unset. Fields are only appended. */
typedef struct mp_ui_style {
  /* sizeof(mp_ui_style) as the caller compiled it. 0 (a plain literal) means
   * the fields of the 2.0.0 layout; fields appended later are read only when
   * size covers them. The MP_UI_BOX/ROW/COL/STACK macros set it. */
  uint32_t size;
  /* layout */
  uint8_t dir;     /* mp_ui_dir */
  uint8_t align;   /* mp_ui_align, cross axis */
  uint8_t justify; /* mp_ui_align, main axis */
  uint8_t clip;    /* 1 = clip children to this box */
  uint8_t gap, p, px, py, pt, pr, pb, pl; /* mp_ui_space */
  mp_ui_len w, h;
  uint8_t min_w, min_h, max_w, max_h; /* mp_ui_size */
  /* look */
  uint8_t bg, fg, border_color; /* mp_ui_color; fg is inherited by text */
  uint8_t border;               /* mp_ui_border */
  uint8_t radius;               /* mp_ui_radius */
  /* text */
  uint8_t type;       /* mp_ui_type, inherited */
  uint8_t lines;      /* 0 = wrap freely, 1 = single line, n = at most n lines */
  uint8_t overflow;   /* mp_ui_overflow, for single-line text */
  uint8_t text_align; /* mp_ui_text_align */
} mp_ui_style;

/* State flags for recipes. */
enum {
  MP_UI_STATE_FOCUSED = 1u << 0,
  MP_UI_STATE_PRESSED = 1u << 1,
  MP_UI_STATE_DISABLED = 1u << 2,
  MP_UI_STATE_SELECTED = 1u << 3,
};

/* A component look: base, one variant, one size, then state overlays, each
 * applied over the previous where its fields are set (non-zero). */
typedef struct mp_ui_recipe {
  uint32_t size; /* sizeof(mp_ui_recipe); 0 is accepted for literals */
  mp_ui_style base;
  const mp_ui_style *variants;
  uint8_t variant_count;
  const mp_ui_style *sizes;
  uint8_t size_count;
  mp_ui_style focused, pressed, disabled, selected;
} mp_ui_recipe;

/* Writes base + variant + size + state overlays to *out. Out-of-range
 * variant or size indices are ignored. */
MP_UI_API void mp_ui_recipe_resolve(const mp_ui_recipe *recipe, unsigned variant, unsigned size_index,
                                    unsigned state_flags, mp_ui_style *out);
/* Applies the set (non-zero) fields of overlay onto *style. */
MP_UI_API void mp_ui_style_merge(mp_ui_style *style, const mp_ui_style *overlay);

MP_UI_END_DECLS

#endif
