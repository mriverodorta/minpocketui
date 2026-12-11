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
  MP_UI_LEN_PX,    /* 2.0.0-pre.3, value: logical pixels. For measured or animated sizes; prefer tokens */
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
#define MP_UI_PX(pixels) ((mp_ui_len){MP_UI_LEN_PX, 0, (uint16_t)(pixels)})

typedef enum mp_ui_dir { MP_UI_DIR_COL = 0, MP_UI_DIR_ROW } mp_ui_dir;
/* Cross-axis alignment of children, and main-axis justification. */
typedef enum mp_ui_align { MP_UI_ALIGN_START = 0, MP_UI_ALIGN_CENTER, MP_UI_ALIGN_END } mp_ui_align;
typedef enum mp_ui_overflow {
  MP_UI_OVERFLOW_CLIP = 0,
  MP_UI_OVERFLOW_ELLIPSIS,
  /* 2.0.0-pre.18 (MP_UI_FEATURE_MARKUP_OPTIONS): text cut at style.lines ends its last line at the last sentence end
   * in it (. ! ? and closing quotes or brackets; not after abbreviations such as "Dr." or single capitals), with no
   * "..."; a last line without one ends with "..." as ELLIPSIS. One-line text ellipsizes. */
  MP_UI_OVERFLOW_SENTENCE,
} mp_ui_overflow;
typedef enum mp_ui_text_align { MP_UI_TEXT_START = 0, MP_UI_TEXT_CENTER, MP_UI_TEXT_END } mp_ui_text_align;

/* 2.0.0-pre.3: focus flags (style.focus). */
enum {
  MP_UI_FOCUSABLE = 1u << 0,  /* the element can hold focus */
  MP_UI_FOCUS_GROUP = 1u << 1, /* remembers its last focused descendant; moving or focusing into the group lands there */
  /* 2.6.0 (MP_UI_FEATURE_FOCUS_WRAP): Up/Down from a descendant stay inside the element; past the last row Down goes
   * to the first and past the first Up goes to the last. Left/Right are not affected. */
  MP_UI_FOCUS_WRAP = 1u << 2,
};
/* 2.0.0-pre.3: style.scroll. */
typedef enum mp_ui_scroll {
  MP_UI_SCROLL_NONE = 0,
  MP_UI_SCROLL_Y,
  /* 2.0.0-pre.18 (MP_UI_FEATURE_MARKUP_OPTIONS): as Y, but the child holding focus is scrolled to the top of the
   * viewport (also past the end of the content), easing there over the base duration; no scrollbar. */
  MP_UI_SCROLL_Y_START,
} mp_ui_scroll;
/* 2.0.0-pre.3: style.presence. */
typedef enum mp_ui_presence { MP_UI_PRESENCE_NONE = 0, MP_UI_PRESENCE_FADE } mp_ui_presence;
/* 2.0.0-pre.3: style.layer. */
typedef enum mp_ui_layer {
  MP_UI_LAYER_FLOW = 0,
  MP_UI_LAYER_MODAL,
  /* 2.0.0-pre.5 (MP_UI_FEATURE_OVERLAYS): above modal layers, fills the output, never holds focus or actions; the
   * page and dialogs below keep working. For toasts and system feedback. */
  MP_UI_LAYER_TOAST,
} mp_ui_layer;
/* 2.0.0-pre.4: style.cache (MP_UI_FEATURE_LAYER_CACHE). */
typedef enum mp_ui_cache {
  MP_UI_CACHE_NONE = 0,
  /* A repaint boundary: once the element's content has been unchanged for a few frames, mp_ui_render() keeps it in
   * an offscreen layer and composes that instead of painting its commands again. Moving the element, or fading it
   * with style.presence, then costs a copy or a blend of its pixels. The layer's opacity applies to the element as
   * a whole (group opacity). The pixels are the same as painting it directly whenever the layer is opaque. */
  MP_UI_CACHE_AUTO,
} mp_ui_cache;

/* 2.0.0-pre.16 (MP_UI_FEATURE_MARKUP): style.exact, which exact pixel values are given. Themes written in pixels (theme
 * markup, docs/MARKUP.md) use them; C code should keep to tokens. A value given here replaces the token prop. */
enum {
  MP_UI_PX_GAP = 1u << 0,    /* gap_px */
  MP_UI_PX_PAD = 1u << 1,    /* pad_px: left, right, top, bottom */
  MP_UI_PX_RADIUS = 1u << 2, /* radius_px */
  MP_UI_PX_BORDER = 1u << 3, /* border_px */
  MP_UI_PX_MIN_H = 1u << 4,  /* min_h_px (2.0.0-pre.18) */
};
/* 2.0.0-pre.16: style.position. */
typedef enum mp_ui_position {
  MP_UI_POS_FLOW = 0, /* in the parent's flow (a stack's later children float over it at x, y) */
  MP_UI_POS_PARENT,   /* out of flow, over the parent box at x, y from its top left */
  MP_UI_POS_SCREEN,   /* out of flow, at x, y from the top left of the output */
} mp_ui_position;
/* 2.0.0-pre.16: style.anchor, the corner x and y are measured to. */
typedef enum mp_ui_anchor { MP_UI_ANCHOR_TOP_LEFT = 0, MP_UI_ANCHOR_BOTTOM_LEFT } mp_ui_anchor;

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
  /* ---- 2.0.0-pre.3 ---- */
  uint8_t focus;      /* MP_UI_FOCUSABLE | MP_UI_FOCUS_GROUP */
  uint8_t scroll;     /* mp_ui_scroll: clips its children, scrolls to keep focus visible, draws a scrollbar */
  uint8_t transition; /* mp_ui_spring: colours of this element ease to new values instead of jumping */
  uint8_t presence;   /* mp_ui_presence: the element and its children fade in, and fade out after it is gone */
  uint8_t layer;      /* mp_ui_layer: MODAL lifts the element above the page, fills the output and holds focus; TOAST
                       * lifts it above modal layers without focus */
  /* ---- 2.0.0-pre.4 ---- */
  uint8_t cache; /* mp_ui_cache: repaint boundary kept in an offscreen layer */
  /* ---- 2.0.0-pre.15 ---- */
  uint8_t opacity; /* the element and its children drawn at this opacity: 0 = unset (opaque), 1-255 */
  /* ---- 2.0.0-pre.16: exact pixel values and literal colours, for theme markup; prefer tokens ---- */
  uint8_t exact;     /* MP_UI_PX_*: which exact pixel values below are given */
  uint8_t position;  /* mp_ui_position */
  uint8_t anchor;    /* mp_ui_anchor */
  uint8_t radius_px; /* logical pixels, with MP_UI_PX_RADIUS */
  uint8_t border_px; /* logical pixels, with MP_UI_PX_BORDER */
  uint16_t gap_px;   /* logical pixels, with MP_UI_PX_GAP */
  uint16_t pad_px[4]; /* left, right, top, bottom in logical pixels, with MP_UI_PX_PAD */
  int16_t x, y;      /* offset in logical pixels: for MP_UI_POS_PARENT and _SCREEN, and for a stack's children */
  /* Literal colours, 0xAARRGGBB, used instead of bg, fg and border_color when their alpha byte is non-zero. fg_argb is
   * inherited by text like fg. */
  uint32_t bg_argb, fg_argb, border_argb;
  /* 1 = the box takes the size its w and h give even when its children need more; they overflow it, unclipped.
   * Without it a grow or percent box never shrinks below what its children need. */
  uint8_t shrink;
  /* ---- 2.0.0-pre.17 ---- */
  /* Line height in font rows, 1-12, inherited by text: 0 = 12, the whole Monogram cell. Lines are this far apart and a
   * line of text is this tall; the glyphs are drawn from its top, so with fewer than 12 rows their descenders reach
   * into the space below. Theme markup uses 10, the v1 Home line height. */
  uint8_t line_rows;
  /* ---- 2.0.0-pre.18 (MP_UI_FEATURE_MARKUP_OPTIONS) ---- */
  /* Drawing order of a floating element (MP_UI_POS_PARENT or _SCREEN, or a stack's child), 0-99: higher draws over
   * lower and over the page, and floating descendants take it unless they set their own. A stack's first child with
   * a z floats too (the stack keeps the size its w and h give). Modal and toast layers stay above every z. */
  uint8_t z;
  /* 1 = the element is laid out but neither it nor its children are drawn. */
  uint8_t hidden;
  /* Logical pixels, with MP_UI_PX_MIN_H: the element is at least this tall. */
  uint16_t min_h_px;
  /* ---- 2.0.0-pre.20 (MP_UI_FEATURE_ICON_FIT) ---- */
  /* 1 = an icon fills its box (keeping its shape, centred) instead of drawing at its own size times the UI scale; edge
   * pixels the scaled grid only partly covers are drawn with that coverage as alpha, as v1 draws its icon font. */
  uint8_t icon_fit;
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
