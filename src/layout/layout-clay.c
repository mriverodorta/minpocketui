/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* mp_layout_* on top of Clay 0.14. This is the only file that sees Clay
 * types; everything else talks to mp_layout__run() and the render list. */
#include "../internal.h"
#include "../core/canvas.h"

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "clay.h"

struct mp_layout {
  mp_ui *ui;
  Clay_Context *ctx;
  void *memory;
  /* per node, filled before each run: presence group, opacity, inherited spring; for nodes inside a cached element
   * (style.cache) also that element (cache) and its opacity (outer), while alpha then counts only presences inside
   * it. cache and outer share the allocations of group and alpha. */
  uint32_t *group, *cache;
  uint8_t *alpha, *outer;
  uint8_t *spring;
  int capacity;
};

enum { GLYPH_ADVANCE = 6, GLYPH_HEIGHT = 12 }; /* Monogram cell */

static void on_clay_error(Clay_ErrorData error) {
  mp_ui *ui = error.userData;
  if (!ui || ui->error)
    return;
  switch (error.errorType) {
  case CLAY_ERROR_TYPE_ARENA_CAPACITY_EXCEEDED:
  case CLAY_ERROR_TYPE_ELEMENTS_CAPACITY_EXCEEDED:
  case CLAY_ERROR_TYPE_TEXT_MEASUREMENT_CAPACITY_EXCEEDED:
    ui->error = ENOSPC;
    break;
  default:
    ui->error = EINVAL;
    break;
  }
}

static int count_codepoints(const char *s, int32_t len) {
  int n = 0;
  for (int32_t i = 0; i < len; ++i)
    n += ((unsigned char)s[i] & 0xc0) != 0x80;
  return n;
}

/* Monogram is monospaced, so measuring it is a code point count; a host face (2.1.0) is measured glyph by glyph.
 * Clay caches the result per word, keyed by a hash of the text contents (strings are never marked static here), the
 * font size and fontId, which is the face's id (0 = Monogram), so a new face never reuses an old width. */
static Clay_Dimensions measure_text(Clay_StringSlice text, Clay_TextElementConfig *config, void *user) {
  const mp_ui *ui = user;
  int scale = config->fontSize ? config->fontSize : 1;
  const mp_ui_text_face *face = ui && config->fontId ? mp_ui__face_of(ui) : NULL; /* fontId 0: built-in */
  if (!face)
    return (Clay_Dimensions){(float)(count_codepoints(text.chars, text.length) * GLYPH_ADVANCE) * (float)scale,
                             (float)GLYPH_HEIGHT * (float)scale};
  return (Clay_Dimensions){(float)mp_ui__face_width(face, text.chars, text.length, scale),
                           (float)mp_ui__face_cell(face, scale, NULL)};
}

mp_layout *mp_layout__create(mp_ui *ui, int max_elements) {
  mp_layout *layout = calloc(1, sizeof(*layout));
  if (!layout)
    return NULL;
  layout->ui = ui;
  layout->capacity = max_elements;
  layout->group = calloc((size_t)max_elements * 2, sizeof(*layout->group));
  layout->alpha = calloc((size_t)max_elements * 2, sizeof(*layout->alpha));
  layout->spring = calloc((size_t)max_elements, sizeof(*layout->spring));
  if (layout->group && layout->alpha) {
    layout->cache = layout->group + max_elements;
    layout->outer = layout->alpha + max_elements;
  }
  if (!layout->group || !layout->alpha || !layout->spring) {
    free(layout->group);
    free(layout->alpha);
    free(layout->spring);
    free(layout);
    return NULL;
  }
  Clay_Context *previous = Clay_GetCurrentContext();
  Clay_SetCurrentContext(NULL);
  /* Text nodes become a wrapper plus a text element; keep headroom. */
  Clay_SetMaxElementCount(max_elements * 2 + 16);
  uint32_t bytes = Clay_MinMemorySize();
  layout->memory = malloc(bytes);
  if (!layout->memory) {
    Clay_SetCurrentContext(previous);
    free(layout->group);
    free(layout->alpha);
    free(layout->spring);
    free(layout);
    return NULL;
  }
  Clay_Arena arena = Clay_CreateArenaWithCapacityAndMemory(bytes, layout->memory);
  layout->ctx = Clay_Initialize(arena, (Clay_Dimensions){(float)(ui->width * ui->scale), (float)(ui->height * ui->scale)},
                                (Clay_ErrorHandler){on_clay_error, ui});
  if (layout->ctx) {
    Clay_SetMeasureTextFunction(measure_text, ui);
    Clay_SetCullingEnabled(false); /* the damage diff needs every command */
  }
  Clay_SetCurrentContext(previous);
  if (!layout->ctx) {
    free(layout->memory);
    free(layout->group);
    free(layout->alpha);
    free(layout->spring);
    free(layout);
    return NULL;
  }
  return layout;
}

void mp_layout__destroy(mp_layout *layout) {
  if (!layout)
    return;
  if (Clay_GetCurrentContext() == layout->ctx)
    Clay_SetCurrentContext(NULL);
  free(layout->memory);
  free(layout->group);
  free(layout->alpha);
  free(layout->spring);
  free(layout);
}

static Clay_Color clay_color(uint32_t argb) {
  return (Clay_Color){(float)((argb >> 16) & 0xff), (float)((argb >> 8) & 0xff), (float)(argb & 0xff),
                      (float)(argb >> 24)};
}

static uint32_t argb_from(Clay_Color c) {
  return ((uint32_t)lroundf(c.a) << 24) | ((uint32_t)lroundf(c.r) << 16) | ((uint32_t)lroundf(c.g) << 8) |
         (uint32_t)lroundf(c.b);
}

static Clay_SizingAxis sizing_axis(const mp_ui *ui, mp_ui_len len, uint8_t min_token, uint8_t max_token) {
  float lo = (float)mp_ui__size_px(ui, min_token);
  float hi = max_token ? (float)mp_ui__size_px(ui, max_token) : 1e9f;
  switch (len.kind) {
  case MP_UI_LEN_GROW:
    return (Clay_SizingAxis){.size = {.minMax = {lo, hi}}, .type = CLAY__SIZING_TYPE_GROW};
  case MP_UI_LEN_FIXED: {
    float px = (float)mp_ui__size_px(ui, len.token);
    return (Clay_SizingAxis){.size = {.minMax = {px, px}}, .type = CLAY__SIZING_TYPE_FIXED};
  }
  case MP_UI_LEN_PX: {
    float px = (float)(len.value * ui->scale);
    return (Clay_SizingAxis){.size = {.minMax = {px, px}}, .type = CLAY__SIZING_TYPE_FIXED};
  }
  case MP_UI_LEN_PCT:
    return (Clay_SizingAxis){.size = {.percent = (float)(len.value > 100 ? 100 : len.value) / 100.0f},
                             .type = CLAY__SIZING_TYPE_PERCENT};
  default:
    return (Clay_SizingAxis){.size = {.minMax = {lo, hi}}, .type = CLAY__SIZING_TYPE_FIT};
  }
}

void mp_ui__padding_px(const mp_ui *ui, const mp_ui_style *s, int pad[4] /* l r t b */) {
  if (s->exact & MP_UI_PX_PAD) {
    for (int i = 0; i < 4; ++i)
      pad[i] = s->pad_px[i] * ui->scale;
    return;
  }
  int all = mp_ui__space_px(ui, s->p);
  int x = s->px ? mp_ui__space_px(ui, s->px) : all;
  int y = s->py ? mp_ui__space_px(ui, s->py) : all;
  pad[0] = s->pl ? mp_ui__space_px(ui, s->pl) : x;
  pad[1] = s->pr ? mp_ui__space_px(ui, s->pr) : x;
  pad[2] = s->pt ? mp_ui__space_px(ui, s->pt) : y;
  pad[3] = s->pb ? mp_ui__space_px(ui, s->pb) : y;
}

static Clay_ElementDeclaration declaration_for(mp_ui *ui, const mp_ui__node *n, int32_t index) {
  const mp_ui_style *s = &n->style;
  Clay_ElementDeclaration d;
  memset(&d, 0, sizeof(d));
  d.id = (Clay_ElementId){.id = n->id};
  mp_ui_len w = s->w, h = s->h;
  if (n->parent < 0 || n->style.layer) { /* the root and layers fill the output unless sized */
    if (w.kind == MP_UI_LEN_FIT && !w.token && !w.value)
      w = MP_UI_GROW(1);
    if (h.kind == MP_UI_LEN_FIT && !h.token && !h.value)
      h = MP_UI_GROW(1);
  }
  if (n->kind == MP_UI__NODE_SPACER) {
    const mp_ui__node *p = n->parent >= 0 ? &ui->nodes[n->parent] : NULL;
    bool row = p && p->style.dir == MP_UI_DIR_ROW;
    w = row ? MP_UI_GROW(1) : MP_UI_FIT;
    h = row ? MP_UI_FIT : MP_UI_GROW(1);
  }
  d.layout.sizing.width = sizing_axis(ui, w, s->min_w, s->max_w);
  d.layout.sizing.height = sizing_axis(ui, h, s->min_h, s->max_h);
  if (n->kind == MP_UI__NODE_TEXT && s->lines > 1 && d.layout.sizing.height.type == CLAY__SIZING_TYPE_FIT) {
    /* 2.0.0-pre.9: at most `lines` lines tall; the lines past it are not drawn (the last one ellipsized). */
    float most = (float)(s->lines * mp_ui__face_line(mp_ui__node_face(ui, n), n->line_rows, mp_ui__type_scale(ui, n->type)));
    if (d.layout.sizing.height.size.minMax.max <= 0 || d.layout.sizing.height.size.minMax.max > most)
      d.layout.sizing.height.size.minMax.max = most;
  }
  if (n->kind == MP_UI__NODE_IMAGE && (n->image.pixels || n->picture.on)) {
    if (w.kind == MP_UI_LEN_FIT && n->image.pixels) {
      float px = (float)(n->image.width * ui->scale);
      d.layout.sizing.width = (Clay_SizingAxis){.size = {.minMax = {px, px}}, .type = CLAY__SIZING_TYPE_FIXED};
    }
    if (h.kind == MP_UI_LEN_FIT && n->image.pixels) {
      float px = (float)(n->image.height * ui->scale);
      d.layout.sizing.height = (Clay_SizingAxis){.size = {.minMax = {px, px}}, .type = CLAY__SIZING_TYPE_FIXED};
    }
    d.image.imageData = (void *)&n->image;
  }
  if (n->kind == MP_UI__NODE_CANVAS && n->canvas.paint)
    d.custom.customData = (void *)&n->canvas;
  if (n->kind == MP_UI__NODE_ICON) {
    int iw = 0, ih = 0;
    mp_ui__icon_mask(n->icon, &iw, &ih);
    if (w.kind == MP_UI_LEN_FIT) {
      float px = (float)(iw * ui->scale);
      d.layout.sizing.width = (Clay_SizingAxis){.size = {.minMax = {px, px}}, .type = CLAY__SIZING_TYPE_FIXED};
    }
    if (h.kind == MP_UI_LEN_FIT) {
      float px = (float)(ih * ui->scale);
      d.layout.sizing.height = (Clay_SizingAxis){.size = {.minMax = {px, px}}, .type = CLAY__SIZING_TYPE_FIXED};
    }
    d.custom.customData = (void *)&n->icon;
  }
  int pad[4];
  mp_ui__padding_px(ui, s, pad);
  d.layout.padding = (Clay_Padding){(uint16_t)pad[0], (uint16_t)pad[1], (uint16_t)pad[2], (uint16_t)pad[3]};
  /* Clay sizes an empty element by its padding only along its own direction;
   * padding is the minimum on both axes here, so an empty padded box keeps it. */
  Clay_SizingAxis *axes[2] = {&d.layout.sizing.width, &d.layout.sizing.height};
  float pads[2] = {(float)(pad[0] + pad[1]), (float)(pad[2] + pad[3])};
  for (int a = 0; a < 2; ++a)
    if ((axes[a]->type == CLAY__SIZING_TYPE_FIT || axes[a]->type == CLAY__SIZING_TYPE_GROW) &&
        axes[a]->size.minMax.min < pads[a])
      axes[a]->size.minMax.min = pads[a];
  if ((s->exact & MP_UI_PX_MIN_H) && (d.layout.sizing.height.type == CLAY__SIZING_TYPE_FIT ||
                                      d.layout.sizing.height.type == CLAY__SIZING_TYPE_GROW)) {
    /* 2.0.0-pre.18: at least min_h_px tall */
    float least = (float)(s->min_h_px * ui->scale);
    Clay_SizingMinMax *mm = &d.layout.sizing.height.size.minMax;
    if (mm->min < least)
      mm->min = least;
    if (mm->max > 0 && mm->max < mm->min)
      mm->max = mm->min;
  }
  d.layout.childGap = (uint16_t)(s->exact & MP_UI_PX_GAP ? s->gap_px * ui->scale : mp_ui__space_px(ui, s->gap));
  bool row = s->dir == MP_UI_DIR_ROW;
  d.layout.layoutDirection = row ? CLAY_LEFT_TO_RIGHT : CLAY_TOP_TO_BOTTOM;
  static const Clay_LayoutAlignmentX ax[] = {CLAY_ALIGN_X_LEFT, CLAY_ALIGN_X_CENTER, CLAY_ALIGN_X_RIGHT};
  static const Clay_LayoutAlignmentY ay[] = {CLAY_ALIGN_Y_TOP, CLAY_ALIGN_Y_CENTER, CLAY_ALIGN_Y_BOTTOM};
  uint8_t main_axis = s->justify > 2 ? 0 : s->justify, cross = s->align > 2 ? 0 : s->align;
  d.layout.childAlignment.x = ax[row ? main_axis : cross];
  d.layout.childAlignment.y = ay[row ? cross : main_axis];
  if (s->bg_argb >> 24 && n->kind != MP_UI__NODE_ICON)
    d.backgroundColor = clay_color(s->bg_argb);
  else if (s->bg && n->kind != MP_UI__NODE_ICON)
    d.backgroundColor = clay_color(mp_ui__color(ui, s->bg));
  int border = s->exact & MP_UI_PX_BORDER ? s->border_px * ui->scale : mp_ui__border_px(ui, s->border);
  if (border > 0) {
    d.border.color = clay_color(s->border_argb >> 24 ? s->border_argb
                                                    : mp_ui__color(ui, s->border_color ? s->border_color : MP_UI_C_BORDER));
    d.border.width = (Clay_BorderWidth){(uint16_t)border, (uint16_t)border, (uint16_t)border, (uint16_t)border, 0};
  }
  float radius = (float)(s->exact & MP_UI_PX_RADIUS ? s->radius_px * ui->scale : mp_ui__radius_px(ui, s->radius));
  d.cornerRadius = (Clay_CornerRadius){radius, radius, radius, radius};
  if (s->clip || s->shrink) /* shrink: a draw-only clip lets Clay size the box below its children; no scissor */
    d.clip = (Clay_ClipElementConfig){.horizontal = true, .vertical = true, .drawOnly = true};
  else if (n->kind == MP_UI__NODE_TEXT && (s->lines != 1 || s->overflow != MP_UI_OVERFLOW_CLIP))
    /* may shrink below its text; ellipsized below. 2.18.1: wrapped text too, so a word wider than the room no longer
     * widens the box past its parent (a 2-line card caption 270 px wide in 208 px, cut by the card's clip) */
    d.clip = (Clay_ClipElementConfig){.horizontal = true};
  if (s->scroll) {
    mp_ui__scroll *st = mp_ui__scroll_state(ui, n->id);
    /* Vertical only: a horizontal clip would stop Clay from fitting the rows to the width. */
    d.clip = (Clay_ClipElementConfig){.vertical = true, .childOffset = {0, st ? -(float)st->offset : 0}};
  }
  if (s->layer) {
    d.floating = (Clay_FloatingElementConfig){
        .attachTo = CLAY_ATTACH_TO_ROOT,
        .zIndex = (int16_t)(100 * s->layer),
        .attachPoints = {CLAY_ATTACH_POINT_LEFT_TOP, CLAY_ATTACH_POINT_LEFT_TOP},
    };
  }
  bool placed = s->position == MP_UI_POS_PARENT || s->position == MP_UI_POS_SCREEN;
  if (!s->layer && n->parent >= 0 &&
      (placed || (ui->nodes[n->parent].kind == MP_UI__NODE_STACK &&
                  (ui->nodes[n->parent].first != index || s->x || s->y || s->anchor || s->z)))) {
    /* Floating children sort by zIndex: inside a layer they take the layer's, so they stay above its first child;
     * z (2.0.0-pre.18) orders them within it, inherited from the nearest floating ancestor that sets one. */
    int layer = 0, z = s->z;
    for (int32_t p = n->parent; p >= 0 && (!layer || !z); p = ui->nodes[p].parent) {
      if (!layer)
        layer = ui->nodes[p].style.layer;
      if (!z && !layer)
        z = ui->nodes[p].style.z;
    }
    if (z > 99)
      z = 99;
    d.floating = (Clay_FloatingElementConfig){
        .attachTo = s->position == MP_UI_POS_SCREEN ? CLAY_ATTACH_TO_ROOT : CLAY_ATTACH_TO_PARENT,
        .zIndex = (int16_t)(100 * layer + z),
        .attachPoints = {CLAY_ATTACH_POINT_LEFT_TOP, CLAY_ATTACH_POINT_LEFT_TOP},
        .pointerCaptureMode = CLAY_POINTER_CAPTURE_MODE_PASSTHROUGH,
        .offset = {(float)(s->x * ui->scale), (float)(s->y * ui->scale)},
        /* 2.0.0-pre.18: a stack's child stays inside its parent's clip (a shelf card cut by the row's edge kept its
         * floating caption whole, drawn over the rail); an element placed with position may reach out of it (an
         * outside focus frame) */
        .clipTo = placed ? CLAY_CLIP_TO_NONE : CLAY_CLIP_TO_ATTACHED_PARENT,
    };
    if (s->anchor == MP_UI_ANCHOR_BOTTOM_LEFT)
      d.floating.attachPoints = (Clay_FloatingAttachPoints){CLAY_ATTACH_POINT_LEFT_BOTTOM, CLAY_ATTACH_POINT_LEFT_BOTTOM};
  }
  d.userData = (void *)(uintptr_t)(index + 1);
  return d;
}

static void emit(mp_ui *ui, int32_t index) {
  const mp_ui__node *n = &ui->nodes[index];
  Clay_ElementDeclaration d = declaration_for(ui, n, index);
  Clay__OpenElement();
  Clay__ConfigureOpenElementPtr(&d);
  if (n->kind == MP_UI__NODE_TEXT && n->text_len > 0) {
    static const Clay_TextAlignment ta[] = {CLAY_TEXT_ALIGN_LEFT, CLAY_TEXT_ALIGN_CENTER, CLAY_TEXT_ALIGN_RIGHT};
    int scale = mp_ui__type_scale(ui, n->type);
    Clay_TextElementConfig config = {
        .userData = (void *)(uintptr_t)(index + 1),
        .textColor = clay_color(n->fg_argb ? n->fg_argb : mp_ui__color(ui, n->fg)),
        .fontId = n->builtin_glyphs ? 0 : ui->font_id,
        .fontSize = (uint16_t)scale,
        /* glyphs drawn from the line top (no centring offset); a face's line is twelfths of its line box (2.1.0) */
        .lineHeight = (uint16_t)mp_ui__face_line(mp_ui__node_face(ui, n), n->line_rows, scale),
        .wrapMode = n->style.lines == 1 ? CLAY_TEXT_WRAP_NONE : CLAY_TEXT_WRAP_WORDS,
        .textAlignment = ta[n->style.text_align > 2 ? 0 : n->style.text_align],
    };
    Clay__OpenTextElement((Clay_String){.isStaticallyAllocated = false, .length = n->text_len, .chars = n->text},
                          Clay__StoreTextElementConfig(config));
  }
  for (int32_t c = n->first; c >= 0; c = ui->nodes[c].next)
    emit(ui, c);
  Clay__CloseElement();
}

static mp_ui_rect to_rect(Clay_BoundingBox b) {
  int x0 = (int)lroundf(b.x), y0 = (int)lroundf(b.y);
  int x1 = (int)lroundf(b.x + b.width), y1 = (int)lroundf(b.y + b.height);
  return (mp_ui_rect){x0, y0, x1 - x0, y1 - y0};
}

static uint32_t sub_key(mp_ui_id id, uint32_t sub) { return mp_ui__hash_bytes(id, &sub, sizeof(sub)); }

/* The last allowed line of a wrapped text that goes on: cut so that it and "..." fit width (trailing spaces go). */
/* 2.1.0, a host face: the longest code point prefix whose width plus the dots' fits; dots shrink to what fits. */
static int32_t face_cut(const mp_ui_text_face *face, int scale, const char *text, int32_t len, int width, bool trim,
                        char *out, int32_t out_cap) {
  int dots_w = mp_ui__face_width(face, "...", 3, scale), dots = 3;
  while (dots > 0 && dots_w > width)
    dots_w = mp_ui__face_width(face, "...", --dots, scale);
  int32_t i = 0;
  if (dots == 3) {
    int32_t best = 0;
    for (int32_t j = 1; j <= len; ++j) {
      if (j < len && ((unsigned char)text[j] & 0xc0) == 0x80)
        continue;
      if (mp_ui__face_width(face, text, j, scale) + dots_w > width)
        break;
      best = j;
    }
    i = best;
  }
  while (trim && i > 0 && text[i - 1] == ' ')
    --i;
  if (i + dots > out_cap)
    return 0;
  memcpy(out, text, (size_t)i);
  memcpy(out + i, "...", (size_t)dots);
  return i + dots;
}

static int32_t ellipsize_more(const char *text, int32_t len, int glyph_px, int width, char *out, int32_t out_cap) {
  int fit = glyph_px > 0 ? width / glyph_px : 0;
  int keep = fit - 3;
  int32_t i = 0;
  for (int cps = 0; i < len && keep > 0; ++i) {
    if (((unsigned char)text[i] & 0xc0) != 0x80) {
      if (cps == keep)
        break;
      ++cps;
    }
  }
  if (keep <= 0)
    i = 0;
  while (i > 0 && text[i - 1] == ' ')
    --i;
  if (i + 3 > out_cap)
    return 0;
  memcpy(out, text, (size_t)i);
  int dots = fit < 3 ? (fit > 0 ? fit : 0) : 3;
  memcpy(out + i, "...", (size_t)dots);
  return i + dots;
}

/* 2.0.0-pre.18: the length of text up to and including its last sentence end, 0 if none. A sentence ends at . ! or ?
 * (with closing quotes or brackets after it) followed by a space or the end; not "..", not after a single capital
 * ("J.") or a listed abbreviation ("Dr."). The rule of v1 Home's sentence overflow. */
static int32_t sentence_end(const char *text, int32_t len) {
  static const char *const abbreviations[] = {"mr", "mrs", "ms", "dr", "prof", "st", "vs", "etc", "e.g", "i.e", "no",
                                              "vol", "co"};
  int32_t result = 0;
  for (int32_t i = 0; i < len; ++i) {
    char ch = text[i];
    if (ch != '.' && ch != '!' && ch != '?')
      continue;
    if (ch == '.') {
      if ((i && text[i - 1] == '.') || (i + 1 < len && text[i + 1] == '.'))
        continue;
      int32_t start = i;
      while (start > 0 && (isalnum((unsigned char)text[start - 1]) || text[start - 1] == '.'))
        --start;
      int32_t n = i - start;
      if (n == 1 && isupper((unsigned char)text[start]))
        continue;
      if (n > 0 && n < 16) {
        char word[16];
        for (int32_t k = 0; k < n; ++k)
          word[k] = (char)tolower((unsigned char)text[start + k]);
        word[n] = 0;
        bool abbreviated = false;
        for (size_t k = 0; k < sizeof(abbreviations) / sizeof(*abbreviations); ++k)
          abbreviated = abbreviated || !strcmp(word, abbreviations[k]);
        if (abbreviated)
          continue;
      }
    }
    int32_t end = i + 1;
    while (end < len && (text[end] == '"' || text[end] == '\'' || text[end] == ')' || text[end] == ']'))
      ++end;
    if (end + 3 <= len && (!memcmp(text + end, "\xe2\x80\x9d", 3) || !memcmp(text + end, "\xe2\x80\x99", 3)))
      end += 3;
    if (end == len || isspace((unsigned char)text[end]))
      result = end;
  }
  return result;
}

/* Fits single-line text into width by cutting code points and adding "..." (Monogram: glyph_px per code point). */
static int32_t ellipsize(const char *text, int32_t len, int glyph_px, int width, char *out, int32_t out_cap) {
  int fit = glyph_px > 0 ? width / glyph_px : 0;
  if (count_codepoints(text, len) <= fit) {
    memcpy(out, text, (size_t)len);
    return len;
  }
  int keep = fit - 3;
  int32_t i = 0;
  for (int cps = 0; i < len && keep > 0; ++i) {
    if (((unsigned char)text[i] & 0xc0) != 0x80) {
      if (cps == keep)
        break;
      ++cps;
    }
  }
  if (keep <= 0)
    i = 0;
  if (i + 3 > out_cap)
    return 0;
  memcpy(out, text, (size_t)i);
  int dots = fit < 3 ? (fit > 0 ? fit : 0) : 3;
  memcpy(out + i, "...", (size_t)dots);
  return i + dots;
}

/* A 2-pixel scrollbar on the right edge of a scroll container whose content
 * is taller than it: track in the border colour, thumb in muted text. */
static void scrollbar(mp_layout *layout, mp_ui *ui, mp_ui__list *list, int32_t index, mp_ui_rect clip) {
  const mp_ui__node *n = &ui->nodes[index];
  if (n->style.scroll != MP_UI_SCROLL_Y)
    return; /* Y_START shows none, as v1 Home's focus-start column */
  mp_ui__scroll *st = mp_ui__scroll_state(ui, n->id);
  mp_ui_rect box;
  if (!st || st->max <= 0 || mp_layout__element_box(layout, n->id, &box) != 0 || box.h <= 0)
    return;
  int bar = 2 * ui->scale;
  int thumb = (int)((int64_t)box.h * box.h / (box.h + st->max));
  if (thumb < bar * 4)
    thumb = bar * 4;
  int y = box.y + (int)((int64_t)(box.h - thumb) * st->offset / st->max);
  mp_ui_rect parts[2] = {{box.x + box.w - bar, box.y, bar, box.h}, {box.x + box.w - bar, y, bar, thumb}};
  uint32_t colors[2] = {mp_ui__color(ui, MP_UI_C_BORDER), mp_ui__color(ui, MP_UI_C_FG_MUTED)};
  for (int i = 0; i < 2; ++i) {
    mp_ui__cmd *cmd = mp_ui__list_push(ui, list);
    if (!cmd)
      return;
    cmd->type = MP_UI__CMD_FILL;
    cmd->key = sub_key(n->id, 0x5c0001u + (uint32_t)i);
    cmd->color = colors[i] | 0xff000000u;
    cmd->base_color = cmd->color;
    if (layout->alpha[index] != 255)
      cmd->color = mp_ui__color_alpha(cmd->color, layout->alpha[index]);
    cmd->group = layout->group[index];
    cmd->layer = layout->cache[index];
    cmd->fade = (uint8_t)(255 - layout->outer[index]);
    cmd->box = parts[i];
    cmd->clip = mp_ui__rect_intersect(clip, parts[i]);
    mp_ui__cmd_finish(cmd);
  }
}

int mp_layout__run(mp_layout *layout, mp_ui *ui, mp_ui__list *list) {
  Clay_Context *previous = Clay_GetCurrentContext();
  Clay_SetCurrentContext(layout->ctx);
  int out_w = ui->width * ui->scale, out_h = ui->height * ui->scale;
  Clay_SetLayoutDimensions((Clay_Dimensions){(float)out_w, (float)out_h});
  /* Presence and style opacity and inherited transitions; parents precede children. */
  for (int32_t i = 0; i < ui->node_count && i < layout->capacity; ++i) {
    const mp_ui__node *n = &ui->nodes[i];
    int32_t p = n->parent;
    uint32_t group = p >= 0 ? layout->group[p] : 0, cache = p >= 0 ? layout->cache[p] : 0;
    unsigned alpha = p >= 0 ? layout->alpha[p] : 255, outer = p >= 0 ? layout->outer[p] : 255;
    if (n->style.cache) { /* a new layer: what is above it becomes the layer's opacity */
      outer = cache ? outer * alpha / 255 : alpha;
      alpha = 255;
      cache = n->id;
    }
    if (n->style.presence) {
      group = n->id;
      unsigned presence = mp_ui__presence_alpha(ui, n->id, n->style.presence);
      if (cache == n->id)
        outer = outer * presence / 255;
      else
        alpha = alpha * presence / 255;
    }
    if (n->style.opacity) { /* 2.0.0-pre.15: a fixed opacity, applied like a presence's */
      if (cache == n->id)
        outer = outer * n->style.opacity / 255;
      else
        alpha = alpha * n->style.opacity / 255;
    }
    if (n->style.hidden) /* 2.0.0-pre.18: laid out, not drawn */
      alpha = outer = 0;
    layout->group[i] = group;
    layout->alpha[i] = (uint8_t)alpha;
    layout->cache[i] = cache;
    layout->outer[i] = (uint8_t)(cache ? outer : 255);
    layout->spring[i] = n->style.transition ? n->style.transition : (p >= 0 ? layout->spring[p] : 0);
  }
  Clay_BeginLayout();
  if (ui->node_count > 0)
    emit(ui, 0);
  Clay_RenderCommandArray commands = Clay_EndLayout();
  /* Clay keeps one record per clip element (each one-line ellipsized text is one) and scans them all for every clip
   * element; only this call drops the records of elements no longer declared. Without it every row ever shown stayed
   * and layout slowed as a session browsed (2.0.0-pre.14). Scrolling uses explicit child offsets, so the call moves
   * nothing: no pointer, no delta, no momentum. */
  Clay_UpdateScrollContainers(false, (Clay_Vector2){0, 0}, 0);

  mp_ui_rect screen = {0, 0, out_w, out_h};
  mp_ui_rect clip_stack[64];
  int32_t clip_node[64];
  int clip_depth = 0;
  int32_t text_node = -1;
  uint32_t text_line = 0;
  for (int32_t i = 0; i < commands.length; ++i) {
    Clay_RenderCommand *rc = Clay_RenderCommandArray_Get(&commands, i);
    mp_ui_rect clip = clip_depth ? clip_stack[clip_depth - 1] : screen;
    mp_ui_rect box = to_rect(rc->boundingBox);
    int32_t node_index = (int32_t)(uintptr_t)rc->userData - 1;
    if (rc->commandType == CLAY_RENDER_COMMAND_TYPE_SCISSOR_START) {
      if (clip_depth < 64) {
        const mp_ui__node *sn = node_index >= 0 && node_index < ui->node_count ? &ui->nodes[node_index] : NULL;
        bool unclipped = sn && sn->style.shrink && !sn->style.clip && !sn->style.scroll;
        mp_ui_rect area = box;
        if (sn && sn->kind == MP_UI__NODE_TEXT) {
          /* Glyphs are drawn from the line top and with line_rows < 12 their descenders reach below the line box
           * (2.0.0-pre.20): a one-line text's own clip (for its ellipsis) cuts only horizontally, and a clipped text
           * keeps its last line's descenders. */
          if (!sn->style.clip && !sn->style.shrink) {
            area.y = clip.y;
            area.h = clip.h;
          } else {
            int sc = mp_ui__type_scale(ui, sn->type);
            const mp_ui_text_face *face = mp_ui__node_face(ui, sn);
            int below = mp_ui__face_cell(face, sc, NULL) - mp_ui__face_line(face, sn->line_rows, sc);
            area.h += below > 0 ? below : 0;
          }
        }
        clip_stack[clip_depth] = unclipped ? clip : mp_ui__rect_intersect(clip, area);
        clip_node[clip_depth] = node_index;
      }
      clip_depth++;
      continue;
    }
    if (rc->commandType == CLAY_RENDER_COMMAND_TYPE_SCISSOR_END) {
      if (clip_depth > 0)
        clip_depth--;
      if (clip_depth < 64 && clip_node[clip_depth] >= 0 && clip_node[clip_depth] < ui->node_count)
        scrollbar(layout, ui, list, clip_node[clip_depth], clip_depth ? clip_stack[clip_depth - 1] : screen);
      continue;
    }
    if (node_index < 0 || node_index >= ui->node_count)
      continue;
    const mp_ui__node *n = &ui->nodes[node_index];
    mp_ui__cmd *cmd = NULL;
    switch (rc->commandType) {
    case CLAY_RENDER_COMMAND_TYPE_RECTANGLE:
      cmd = mp_ui__list_push(ui, list);
      if (!cmd)
        break;
      cmd->type = MP_UI__CMD_FILL;
      cmd->key = sub_key(n->id, 0);
      cmd->color = argb_from(rc->renderData.rectangle.backgroundColor);
      break;
    case CLAY_RENDER_COMMAND_TYPE_BORDER: {
      cmd = mp_ui__list_push(ui, list);
      if (!cmd)
        break;
      Clay_BorderWidth bw = rc->renderData.border.width;
      cmd->type = MP_UI__CMD_BORDER;
      cmd->key = sub_key(n->id, 1);
      cmd->color = argb_from(rc->renderData.border.color);
      cmd->border[0] = bw.left;
      cmd->border[1] = bw.right;
      cmd->border[2] = bw.top;
      cmd->border[3] = bw.bottom;
      break;
    }
    case CLAY_RENDER_COMMAND_TYPE_TEXT: {
      if (text_node != node_index) {
        text_node = node_index;
        text_line = 0;
        ui->nodes[node_index].lines_cut = false;
      } else {
        text_line++;
      }
      if (n->style.lines > 1 && text_line >= n->style.lines) {
        if (n->style.overflow == MP_UI_OVERFLOW_CLIP)
          ui->nodes[node_index].lines_cut = true; /* 2.17.0: dropped without "...": the layout check reports it */
        break;
      }
      Clay_TextRenderData *td = &rc->renderData.text;
      const mp_ui_text_face *face = mp_ui__node_face(ui, n);
      char buffer[1024];
      const char *text = td->stringContents.chars;
      int32_t len = td->stringContents.length;
      if (n->style.lines > 1 && n->style.overflow != MP_UI_OVERFLOW_CLIP &&
          text_line + 1 == (uint32_t)n->style.lines && len < (int32_t)sizeof(buffer) - 4) {
        /* 2.0.0-pre.9: more text follows the last allowed line: end it with "..." within the text's width. */
        const char *end = n->text + n->text_len, *after = text + len;
        while (after < end && (*after == ' ' || *after == '\n'))
          ++after;
        mp_ui_rect own;
        int32_t sentence = after < end && n->style.overflow == MP_UI_OVERFLOW_SENTENCE ? sentence_end(text, len) : 0;
        if (sentence > 0) {
          len = sentence; /* 2.0.0-pre.18: the line ends at its last sentence end, without "..." */
          box.w = face ? mp_ui__face_width(face, text, len, td->fontSize) : len * GLYPH_ADVANCE * td->fontSize;
        } else if (after < end && mp_layout__element_box(layout, n->id, &own) == 0) {
          int avail = own.x + own.w - box.x;
          len = face ? face_cut(face, td->fontSize, text, len, avail, true, buffer, (int32_t)sizeof(buffer))
                     : ellipsize_more(text, len, GLYPH_ADVANCE * td->fontSize, avail, buffer, (int32_t)sizeof(buffer));
          text = buffer;
          box.w = face ? mp_ui__face_width(face, text, len, td->fontSize) : len * GLYPH_ADVANCE * td->fontSize;
        }
      }
      if (n->style.lines != 1 && len < (int32_t)sizeof(buffer) - 4) {
        /* 2.18.1: a wrapped line wider than its box (a word longer than the room) ends in "..." within the box;
         * with overflow clip it stays cut and the layout check reports it */
        mp_ui_rect own;
        int32_t ink = len; /* the line's own glyphs: Clay's line box may count a trailing space */
        while (ink > 0 && text[ink - 1] == ' ')
          --ink;
        int ink_w = face ? mp_ui__face_width(face, text, ink, td->fontSize)
                         : count_codepoints(text, ink) * GLYPH_ADVANCE * td->fontSize;
        bool have_own = mp_layout__element_box(layout, n->id, &own) == 0;
        if (have_own && ink_w > own.w && box.x < own.x)
          box.x = own.x; /* 2.21.1: a centred or end-aligned line too wide starts at the box: its first letters were lost */
        if (have_own && box.x + ink_w > own.x + own.w) {
          if (n->style.overflow == MP_UI_OVERFLOW_CLIP)
            ui->nodes[node_index].lines_cut = true;
          else if (text != buffer) {
            int avail = own.x + own.w - box.x;
            len = face ? face_cut(face, td->fontSize, text, len, avail, true, buffer, (int32_t)sizeof(buffer))
                       : ellipsize_more(text, len, GLYPH_ADVANCE * td->fontSize, avail, buffer, (int32_t)sizeof(buffer));
            text = buffer;
            box.w = face ? mp_ui__face_width(face, text, len, td->fontSize) : len * GLYPH_ADVANCE * td->fontSize;
          }
        }
      }
      if (n->style.lines == 1 && n->style.overflow != MP_UI_OVERFLOW_CLIP && n->parent >= 0) {
        /* Available width: the parent's content box from the text's left edge. */
        mp_ui_rect pbox;
        const mp_ui__node *p = &ui->nodes[n->parent];
        if (mp_layout__element_box(layout, p->id, &pbox) == 0) {
          int pad[4];
          mp_ui__padding_px(ui, &p->style, pad);
          mp_ui_rect own; /* the text element itself, when the layout shrank it */
          bool have_own = mp_layout__element_box(layout, n->id, &own) == 0;
          if (have_own && box.x < own.x && box.w > own.w)
            box.x = own.x; /* centred or end-aligned text wider than its box: ellipsize from the start */
          int avail = pbox.x + pbox.w - pad[1] - box.x;
          if (have_own && own.x + own.w - box.x < avail)
            avail = own.x + own.w - box.x;
          if (box.w > avail && len < (int32_t)sizeof(buffer)) {
            len = face ? face_cut(face, td->fontSize, text, len, avail, false, buffer, (int32_t)sizeof(buffer))
                       : ellipsize(text, len, GLYPH_ADVANCE * td->fontSize, avail, buffer, (int32_t)sizeof(buffer));
            text = buffer;
            box.w = avail > 0 ? avail : 0;
          }
        }
      }
      box.h = mp_ui__face_cell(face, td->fontSize, NULL); /* the whole cell: with line_rows < 12 descenders reach below the line */
      cmd = mp_ui__list_push(ui, list);
      if (!cmd)
        break;
      cmd->type = MP_UI__CMD_TEXT;
      cmd->key = sub_key(n->id, 2 + text_line);
      cmd->color = argb_from(td->textColor);
      cmd->scale = td->fontSize;
      cmd->face = face;
      cmd->glyph_serial = ui->glyph_serial;
      cmd->text = mp_ui__list_text(ui, list, text, len);
      cmd->text_len = cmd->text ? len : 0;
      break;
    }
    case CLAY_RENDER_COMMAND_TYPE_CUSTOM:
      if (n->kind == MP_UI__NODE_CANVAS && n->canvas.paint) {
        cmd = mp_ui__list_push(ui, list);
        if (!cmd)
          break;
        cmd->type = MP_UI__CMD_CANVAS;
        cmd->key = sub_key(n->id, 0xca0u);
        cmd->canvas = n->canvas;
        cmd->theme = ui->theme;
        cmd->scale = ui->scale;
        cmd->color = 0xff000000u; /* only the alpha is used, as the canvas's opacity (presence fades) */
        break;
      }
      if (n->kind != MP_UI__NODE_ICON || !n->icon)
        break;
      cmd = mp_ui__list_push(ui, list);
      if (!cmd)
        break;
      cmd->type = MP_UI__CMD_ICON;
      cmd->key = sub_key(n->id, 0x1c0u);
      cmd->icon = n->icon;
      cmd->icons = n->builtin_glyphs ? NULL : mp_ui__icons_of(ui);
      cmd->glyph_serial = ui->glyph_serial;
      cmd->scale = ui->scale;
      cmd->fit = n->style.icon_fit ? 1 : 0;
      cmd->color = n->fg_argb ? n->fg_argb : mp_ui__color(ui, n->fg) | 0xff000000u;
      break;
    case CLAY_RENDER_COMMAND_TYPE_IMAGE:
      cmd = mp_ui__list_push(ui, list);
      if (!cmd)
        break;
      cmd->type = MP_UI__CMD_IMAGE;
      cmd->key = sub_key(n->id, 0x7fffffffu);
      cmd->image = n->image;
      cmd->fit = n->fit;
      cmd->color = 0xff000000u; /* 2.0.0-pre.5: only the alpha is used, as the image's opacity (presence fades) */
      cmd->picture = n->picture;
      /* 2.0.0-pre.20: a picture with neither a handle nor an image (a card without art) is no hole in the output;
       * it cleared what the card drew under it (its empty panel and caption) */
      /* 2.8.0: plain images too with MP_UI_EXTERNAL_IMAGES, unless placed on the CPU; mp_ui__list_levels() then
       * decides between a hole, a level picture and the CPU */
      cmd->picture.want =
          n->placement != MP_UI_PLACE_CPU &&
          ((n->picture.on && (ui->external & MP_UI_EXTERNAL_PICTURES) && (n->picture.handle || n->image.pixels)) ||
           (!n->picture.on && (ui->external & MP_UI_EXTERNAL_IMAGES) && n->image.pixels));
      cmd->picture.external = cmd->picture.want;
      cmd->node = n->picture.on || cmd->picture.want ? n->id : 0;
      break;
    default:
      break;
    }
    if (cmd) {
      if (cmd->type != MP_UI__CMD_IMAGE && cmd->type != MP_UI__CMD_CANVAS && layout->spring[node_index])
        cmd->color = mp_ui__transition_color(ui, n->id, cmd->key, layout->spring[node_index], cmd->color);
      cmd->base_color = cmd->color;
      if (layout->alpha[node_index] != 255)
        cmd->color = mp_ui__color_alpha(cmd->color, layout->alpha[node_index]);
      cmd->group = layout->group[node_index];
      cmd->layer = layout->cache[node_index];
      cmd->fade = (uint8_t)(255 - layout->outer[node_index]);
      if (cmd->picture.external) { /* a hole in the output, not in a layer buffer: the layer would only cover it */
        cmd->color = mp_ui__color_alpha(cmd->color, (uint8_t)(255 - cmd->fade));
        cmd->base_color = mp_ui__color_alpha(cmd->base_color, (uint8_t)(255 - cmd->fade));
        cmd->layer = 0;
        cmd->fade = 0;
      }
      /* 2.21.0: the selected item's highlight moves with the selection motion (comets), unless motion is off */
      if (n->selection && (cmd->type == MP_UI__CMD_FILL || cmd->type == MP_UI__CMD_BORDER) && !cmd->picture.external &&
          ui->selection_motion == MP_UI_SELECTION_COMETS && !ui->reduced_motion &&
          ui->animations != MP_UI_ANIMATIONS_OFF) {
        cmd->selection = cmd->type == MP_UI__CMD_FILL ? MP_UI__SEL_FILL : MP_UI__SEL_FRAME;
        cmd->sel_step = (uint8_t)(mp_ui_time_ms(ui) % 4000u * 120u / 4000u);
        if (!ui->ambient && !ui->ambient_pictures && !ui->ambient_selection && ui->ambient_next_us <= ui->now_us)
          ui->ambient_next_us = ui->now_us + (uint64_t)mp_ui__ambient_frame_us(ui);
        ui->ambient_selection = true;
      }
      cmd->box = box;
      cmd->clip = mp_ui__rect_intersect(clip, mp_ui__rect_intersect(screen, box));
      /* 2.0.0-pre.20: an element placed with x/y escapes every Clay clip (an outside focus frame reaches past its
       * card), but not its scroll container: content scrolled out of view stays out of view. */
      for (int32_t p = n->parent; p >= 0 && !ui->nodes[p].style.layer; p = ui->nodes[p].parent) {
        mp_ui_rect view;
        if (ui->nodes[p].style.scroll) {
          if (mp_layout__element_box(layout, ui->nodes[p].id, &view) == 0)
            cmd->clip = mp_ui__rect_intersect(cmd->clip, view);
          break;
        }
      }
      mp_ui__cmd_finish(cmd);
    }
  }
  Clay_SetCurrentContext(previous);
  return ui->error;
}

int mp_layout__element_box(const mp_layout *layout, mp_ui_id id, mp_ui_rect *out) {
  Clay_Context *previous = Clay_GetCurrentContext();
  Clay_SetCurrentContext(layout->ctx);
  Clay_ElementData data = Clay_GetElementData((Clay_ElementId){.id = id});
  Clay_SetCurrentContext(previous);
  if (!data.found)
    return -1;
  *out = to_rect(data.boundingBox);
  return 0;
}
