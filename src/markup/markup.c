/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Markup interpreter (2.0.0-pre.16): loads the compiled MPSCENE1 form of theme screens and declares the current
 * screen through the public C API. docs/MARKUP.md describes the format; tools/mp-ui-markup.py writes it. */
#include "../internal.h"
#include "../core/canvas.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <minpocket/ui/components.h>
#include <minpocket/ui/icons.h>
#include <minpocket/ui/input.h>
#include <minpocket/ui/markup.h>
#include <minpocket/ui/motion.h>

/* ---- the compiled form ---- */

enum { HEADER = 32, SCREEN_WORDS = 6, NODE_WORDS = 48, MAX_STRINGS = 16384, MAX_ELEMENTS = 2048, MAX_ITEMS = 16 };
enum {
  W_KIND, W_ID, W_PARENT, W_BIND, W_TEXT, W_ACTION, W_BACK, W_VISIBLE, W_W_MODE, W_W, W_H_MODE, W_H, W_X, W_Y,
  W_PAD_L, W_PAD_R, W_PAD_T, W_PAD_B, W_GAP, W_ALIGN_X, W_ALIGN_Y, W_BG, W_FG, W_FONT, W_RADIUS, W_COLUMNS, W_ROWS,
  W_FIT, W_FLAGS, W_UP, W_DOWN, W_LEFT, W_RIGHT, W_ALWAYS, W_LINES, W_FOCUS_W, W_FOCUS_H, W_FOCUS_FG, W_FOCUS_BG,
  W_BORDER, W_BORDER_WIDTH, W_TEXT_ALIGN, W_EMPTY, W_FADE_L, W_FADE_R, W_FADE_T, W_FADE_B, W_OPACITY
};
enum {
  K_COLUMN = 1, K_ROW, K_OVERLAY, K_PANEL, K_TEXT, K_IMAGE, K_ICON, K_COLLECTION, K_BUTTON, K_COMPONENT, K_SPACER,
  K_SLIDER, K_SWITCH, K_FIELD, K_PROGRESS, K_SETTING, K_CAROUSEL, K_SHELF, K_PRELOAD
};
enum {
  F_FOCUSABLE = 1, F_WRAP = 2, F_ABSOLUTE = 4, F_CLIP = 8, F_EDIT = 16, F_FOLLOW = 32, F_UNLESS = 64, F_ITEM = 128,
  F_LAST_LINE = 256, F_FOCUS_BORDER = 512, F_CURVED = 1024, F_OPACITY_BIND = 2048, F_SENTENCE = 4096,
  F_LAYER = 8192, F_TEXT_CLIP = 16384, F_BOTTOM = 32768, F_BG_ALPHA = 65536, F_BORDER_OUTSIDE = 131072,
  F_RESERVE_LINES = 262144, F_FIT_ROWS = 524288, F_ICON_FIT = 1048576, F_MOTION = 2097152,
  F_ALL = 4194303
};
enum { M_FIXED, M_GROW, M_FIT, M_PERCENT };
#define NONE 0xffffffffu
#define NAV_NONE (NONE - 1)
#define LITERAL 0x1000000u
static const char *const kind_names[] = {"",        "column",    "row",    "overlay", "panel",  "text",   "image",
                                         "icon",    "collection", "button", "component", "spacer", "slider", "switch",
                                         "field",   "progress",  "setting", "carousel", "shelf",  "preload"};

struct mp_ui_markup {
  unsigned identity, screens, nodes, strings;
  uint32_t screen[MP_UI_MARKUP_MAX_SCREENS][SCREEN_WORDS];
  uint32_t node[MP_UI_MARKUP_MAX_NODES][NODE_WORDS];
  uint16_t end[MP_UI_MARKUP_MAX_NODES];  /* one past the node's last descendant */
  uint8_t owner[MP_UI_MARKUP_MAX_NODES]; /* screen */
  char text[MAX_STRINGS];
  /* state */
  unsigned current;
  int pending_focus; /* node to focus at the next declaration, or -1 */
  unsigned pending_tries; /* declarations that asked for it without it holding focus yet */
  unsigned history_count;
  uint8_t history[16];
  uint16_t history_focus[16];
  mp_ui_id ids[MP_UI_MARKUP_MAX_NODES]; /* element of each screen-level node when last declared */
  uint32_t seen[MP_UI_MARKUP_MAX_NODES]; /* serial of the declaration that declared it */
  uint32_t serial;                       /* declarations so far */
  /* 2.0.0-pre.20: the deepest screen-level focusable node holding focus at the last declaration, and for each node
   * the one that held focus before it took it (index + 1; 0 = none), for `return` navigation */
  uint16_t holder;
  uint16_t came_from[MP_UI_MARKUP_MAX_NODES];
};

static uint32_t le32(const unsigned char *p) {
  return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
static uint32_t crc32(const unsigned char *p, size_t n) {
  uint32_t c = ~0u;
  while (n--) {
    c ^= *p++;
    for (int b = 0; b < 8; b++)
      c = (c >> 1) ^ ((0u - (c & 1)) & 0xedb88320u);
  }
  return ~c;
}
static const char *str(const mp_ui_markup *m, uint32_t at) { return at < m->strings ? m->text + at : ""; }
static bool string_ok(const mp_ui_markup *m, uint32_t at, size_t max) {
  return at < m->strings && memchr(m->text + at, 0, m->strings - at) && strlen(m->text + at) <= max;
}
static bool identifier(const char *s) {
  if (!((*s >= 'A' && *s <= 'Z') || (*s >= 'a' && *s <= 'z')))
    return false;
  for (; *s; s++)
    if (!((*s >= 'A' && *s <= 'Z') || (*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9') || strchr("_-.", *s)))
      return false;
  return true;
}
static bool color_ok(uint32_t c) { return c == NONE || c < MP_UI_MARKUP_ROLES || (c & 0xff000000u) == LITERAL; }
static bool is_collection(uint32_t kind) { return kind == K_COLLECTION || kind == K_CAROUSEL || kind == K_SHELF; }
static int find_screen(const mp_ui_markup *m, const char *name) {
  for (unsigned i = 0; i < m->screens; i++)
    if (!strcmp(str(m, m->screen[i][0]), name))
      return (int)i;
  return -1;
}
static int find_node(const mp_ui_markup *m, unsigned screen, const char *name) {
  for (unsigned i = 0; i < m->nodes; i++)
    if (m->owner[i] == screen && !strcmp(str(m, m->node[i][W_ID]), name))
      return (int)i;
  return -1;
}
static bool action_ok(const mp_ui_markup *m, unsigned owner, const char *a) {
  if (!strncmp(a, "screen:", 7))
    return find_screen(m, a + 7) >= 0;
  if (!strncmp(a, "focus:", 6)) {
    int n = find_node(m, owner, a + 6);
    return n >= 0 && (m->node[n][W_FLAGS] & F_FOCUSABLE);
  }
  for (; *a; a++)
    if (!((*a >= 'a' && *a <= 'z') || (*a >= 'A' && *a <= 'Z') || (*a >= '0' && *a <= '9') || strchr("_$:.-", *a)))
      return false;
  return true;
}

/* The same structural rules as the MinPocket SDK's scene loader. */
static bool graph_valid(mp_ui_markup *m) {
  if (!m->strings || m->text[0] || m->text[m->strings - 1])
    return false;
  unsigned stack[MP_UI_MARKUP_MAX_DEPTH], depth = 0, owner = 0;
  uint64_t mult[MP_UI_MARKUP_MAX_DEPTH], expanded = 0;
  for (unsigned i = 0; i < m->nodes; i++) {
    const uint32_t *p = m->node[i];
    uint32_t parent = p[W_PARENT];
    if (parent == NONE) {
      while (depth)
        m->end[stack[--depth]] = (uint16_t)i;
      while (owner < m->screens && m->screen[owner][1] != i)
        owner++;
      if (owner >= m->screens)
        return false;
    } else {
      while (depth && stack[depth - 1] != parent)
        m->end[stack[--depth]] = (uint16_t)i;
      if (!depth || parent >= i)
        return false;
    }
    if (depth >= MP_UI_MARKUP_MAX_DEPTH)
      return false;
    uint64_t factor = depth ? mult[depth - 1] : 1;
    uint64_t extra = factor * (1u + ((p[W_FLAGS] & F_BORDER_OUTSIDE) ? 1u : 0u) +
                               ((p[W_KIND] == K_COLUMN && (p[W_FLAGS] & F_FOLLOW)) ? 1u : 0u));
    if (factor > MAX_ELEMENTS || expanded + extra > MAX_ELEMENTS)
      return false;
    expanded += extra;
    uint32_t kind = p[W_KIND];
    if (!kind || kind > K_PRELOAD || !string_ok(m, p[W_ID], 63) || !identifier(str(m, p[W_ID])))
      return false;
    const unsigned short_strings[] = {W_BIND, W_ACTION, W_BACK, W_VISIBLE};
    for (unsigned k = 0; k < 4; k++)
      if (!string_ok(m, p[short_strings[k]], 95))
        return false;
    if (!string_ok(m, p[W_TEXT], 1023) || !string_ok(m, p[W_EMPTY], 1023))
      return false;
    for (unsigned j = 0; j < i; j++)
      if (!strcmp(str(m, p[W_ID]), str(m, m->node[j][W_ID])))
        return false;
    if (p[W_W_MODE] > M_PERCENT || p[W_H_MODE] > M_PERCENT || p[W_W] > (p[W_W_MODE] == M_PERCENT ? 10000u : 8192u) ||
        p[W_H] > (p[W_H_MODE] == M_PERCENT ? 10000u : 8192u))
      return false;
    if ((int32_t)p[W_X] < -8192 || (int32_t)p[W_X] > 8192 || (int32_t)p[W_Y] < -8192 || (int32_t)p[W_Y] > 8192)
      return false;
    bool rolling = kind == K_CAROUSEL || kind == K_SHELF;
    for (unsigned k = W_PAD_L; k <= W_GAP; k++)
      if (p[k] > (rolling && k == W_GAP ? 1920u : 512u))
        return false;
    bool timed = rolling || (kind == K_COLUMN && (p[W_FLAGS] & F_FOLLOW));
    if (p[W_ALIGN_X] > 2 || p[W_ALIGN_Y] > 2 || p[W_TEXT_ALIGN] > 2 ||
        (timed ? p[W_FONT] > 1000 : (p[W_FONT] < 8 || p[W_FONT] > 112)) || p[W_RADIUS] > 128 ||
        p[W_BORDER_WIDTH] > 16 || p[W_FIT] > ((p[W_FLAGS] & F_BG_ALPHA) ? 255u : 3u) || p[W_FLAGS] > F_ALL ||
        p[W_ALWAYS] > 255 || p[W_LINES] < 1 || p[W_LINES] > 12 || p[W_FOCUS_W] > 8192 || p[W_FOCUS_H] > 8192 ||
        p[W_OPACITY] > 255)
      return false;
    if (kind == K_SHELF) {
      if (!p[W_COLUMNS] || p[W_COLUMNS] > 1920 || !p[W_ROWS] || p[W_ROWS] > 1440 || p[W_RADIUS] < 100 ||
          p[W_RADIUS] > 128 || !p[W_GAP])
        return false;
    } else if (p[W_FLAGS] & F_LAYER) {
      if (is_collection(kind) || p[W_COLUMNS] > 30000)
        return false;
    } else if (p[W_COLUMNS] < 1 || p[W_COLUMNS] > 8 || p[W_ROWS] < 1 || p[W_ROWS] > 12 ||
               p[W_COLUMNS] * p[W_ROWS] > 64) {
      return false;
    }
    if (kind == K_PRELOAD && (p[W_COLUMNS] > 8 || !p[W_BIND]))
      return false;
    if ((p[W_FLAGS] & F_LAST_LINE) && kind != K_TEXT)
      return false;
    if ((p[W_FLAGS] & F_RESERVE_LINES) &&
        (kind != K_TEXT || p[W_H_MODE] != M_FIT || (p[W_FLAGS] & F_LAST_LINE)))
      return false;
    if ((p[W_FLAGS] & F_FIT_ROWS) && (kind != K_COLLECTION || i + 1 >= m->nodes || m->node[i + 1][W_PARENT] != i ||
                                      m->node[i + 1][W_H_MODE] != M_FIXED || !m->node[i + 1][W_H]))
      return false;
    if ((p[W_FLAGS] & F_CURVED) && (kind != K_IMAGE || p[W_FADE_L] > 90 || p[W_FADE_B] > 40))
      return false;
    if ((p[W_FLAGS] & F_MOTION) && kind != K_IMAGE) /* 2.20.0: a motion picture */
      return false;
    if ((p[W_FLAGS] & F_OPACITY_BIND) && !string_ok(m, p[W_EMPTY], 95))
      return false;
    if (kind == K_CAROUSEL &&
        (p[W_W_MODE] != M_FIXED || p[W_H_MODE] != M_FIXED || !p[W_W] || !p[W_H] || !p[W_FOCUS_W] ||
         p[W_FOCUS_W] > 1920 || !p[W_FOCUS_H] || p[W_FOCUS_H] > 1440 || !p[W_GAP] ||
         (p[W_W] + p[W_FOCUS_W] + p[W_GAP] - 1) / p[W_GAP] + 1 > MAX_ITEMS))
      return false;
    const unsigned colors[] = {W_BG, W_FG, W_FOCUS_FG, W_FOCUS_BG, W_BORDER};
    for (unsigned k = 0; k < 5; k++)
      if (!color_ok(p[colors[k]]))
        return false;
    for (unsigned k = W_FADE_L; k <= W_FADE_B; k++)
      if (p[k] > 100)
        return false;
    if ((p[W_FLAGS] & F_ITEM) && (p[W_FLAGS] & F_FOCUSABLE))
      return false;
    if (depth) {
      const uint32_t *pp = m->node[parent];
      bool item = (pp[W_FLAGS] & F_ITEM) || is_collection(pp[W_KIND]) || pp[W_KIND] == K_PRELOAD;
      if (item != !!(p[W_FLAGS] & F_ITEM))
        return false;
      if (pp[W_KIND] == K_PRELOAD &&
          ((kind != K_TEXT && kind != K_IMAGE) || p[W_W_MODE] != M_FIXED ||
           (p[W_H_MODE] != M_FIXED && !(kind == K_TEXT && p[W_H_MODE] == M_FIT))))
        return false;
    } else if (p[W_FLAGS] & F_ITEM) {
      return false;
    }
    m->owner[i] = (uint8_t)owner;
    m->end[i] = (uint16_t)m->nodes;
    stack[depth] = i;
    mult[depth] = factor * (rolling ? MAX_ITEMS : kind == K_COLLECTION ? p[W_COLUMNS] * p[W_ROWS] : 1);
    if (mult[depth] > MAX_ELEMENTS)
      return false;
    if (is_collection(kind)) {
      uint64_t wrappers = factor * (rolling ? MAX_ITEMS : 2 + p[W_ROWS] + p[W_ROWS] * p[W_COLUMNS]);
      if (expanded + wrappers > MAX_ELEMENTS)
        return false;
      expanded += wrappers;
    }
    depth++;
  }
  while (depth)
    m->end[stack[--depth]] = (uint16_t)m->nodes;
  for (unsigned i = 0; i < m->nodes; i++) {
    const uint32_t *p = m->node[i];
    if (!action_ok(m, m->owner[i], str(m, p[W_ACTION])) || !action_ok(m, m->owner[i], str(m, p[W_BACK])))
      return false;
    if ((is_collection(p[W_KIND]) || p[W_KIND] == K_PRELOAD) && m->end[i] == i + 1)
      return false;
    for (unsigned d = W_UP; d <= W_RIGHT; d++) {
      uint32_t n = p[d];
      if (n < NAV_NONE && (n >= m->nodes || m->owner[n] != m->owner[i] || !(m->node[n][W_FLAGS] & F_FOCUSABLE)))
        return false;
    }
  }
  for (unsigned i = 0; i < m->screens; i++) {
    const uint32_t *p = m->screen[i];
    if (!string_ok(m, p[0], 63) || !identifier(str(m, p[0])) || p[1] >= m->nodes || p[2] >= m->nodes ||
        m->owner[p[1]] != i || m->owner[p[2]] != i || m->node[p[1]][W_PARENT] != NONE ||
        !(m->node[p[2]][W_FLAGS] & F_FOCUSABLE) || !color_ok(p[3]) || p[4] || p[5])
      return false;
    for (unsigned j = 0; j < i; j++)
      if (!strcmp(str(m, p[0]), str(m, m->screen[j][0])))
        return false;
  }
  return true;
}

static int parse(mp_ui_markup *m, const void *data, size_t bytes) {
  const unsigned char *b = data;
  if (!b || bytes < HEADER)
    return EINVAL;
  if (bytes > MP_UI_MARKUP_MAX_BYTES)
    return EFBIG;
  if (memcmp(b, "MPSCENE1", 8) || le32(b + 8) != 1 || le32(b + 12) > 15)
    return EINVAL;
  unsigned screens = le32(b + 16), nodes = le32(b + 20), strings = le32(b + 24);
  if (!screens || !nodes)
    return EINVAL;
  if (screens > MP_UI_MARKUP_MAX_SCREENS || nodes > MP_UI_MARKUP_MAX_NODES || strings > MAX_STRINGS)
    return EFBIG;
  if (bytes != HEADER + (size_t)screens * SCREEN_WORDS * 4 + (size_t)nodes * NODE_WORDS * 4 + strings)
    return EINVAL;
  if (crc32(b + HEADER, bytes - HEADER) != le32(b + 28))
    return EBADMSG;
  memset(m, 0, sizeof(*m));
  m->identity = le32(b + 12);
  m->screens = screens;
  m->nodes = nodes;
  m->strings = strings;
  size_t at = HEADER;
  for (unsigned i = 0; i < screens; i++)
    for (unsigned k = 0; k < SCREEN_WORDS; k++, at += 4)
      m->screen[i][k] = le32(b + at);
  for (unsigned i = 0; i < nodes; i++)
    for (unsigned k = 0; k < NODE_WORDS; k++, at += 4)
      m->node[i][k] = le32(b + at);
  memcpy(m->text, b + at, strings);
  if (!graph_valid(m))
    return EINVAL;
  m->pending_focus = (int)m->screen[0][2];
  m->pending_tries = 0;
  return 0;
}

int mp_ui_markup_validate(const void *data, size_t bytes) {
  mp_ui_markup *m = malloc(sizeof(*m));
  if (!m)
    return ENOMEM;
  int error = parse(m, data, bytes);
  free(m);
  return error;
}

mp_ui_markup *mp_ui_markup_load(const void *data, size_t bytes, int *error) {
  mp_ui_markup *m = malloc(sizeof(*m));
  int e = m ? parse(m, data, bytes) : ENOMEM;
  if (e) {
    free(m);
    m = NULL;
  }
  if (error)
    *error = e;
  return m;
}

void mp_ui_markup_free(mp_ui_markup *markup) { free(markup); }
unsigned mp_ui_markup_identity(const mp_ui_markup *m) { return m ? m->identity : 0; }
unsigned mp_ui_markup_screen_count(const mp_ui_markup *m) { return m ? m->screens : 0; }
const char *mp_ui_markup_screen_name(const mp_ui_markup *m, unsigned index) {
  return m && index < m->screens ? str(m, m->screen[index][0]) : NULL;
}
const char *mp_ui_markup_current_screen(const mp_ui_markup *m) { return m ? str(m, m->screen[m->current][0]) : NULL; }

int mp_ui_markup_show(mp_ui_markup *m, const char *screen) {
  int s = m && screen ? find_screen(m, screen) : -1;
  if (s < 0)
    return -1;
  m->current = (unsigned)s;
  m->history_count = 0;
  m->holder = 0;
  memset(m->came_from, 0, sizeof(m->came_from));
  m->pending_focus = (int)m->screen[s][2];
  m->pending_tries = 0;
  return 0;
}

int mp_ui_markup_focus(mp_ui_markup *m, const char *node) {
  int n = m && node ? find_node(m, m->current, node) : -1;
  if (n < 0 || !(m->node[n][W_FLAGS] & F_FOCUSABLE))
    return -1;
  m->pending_focus = n;
  m->pending_tries = 0;
  return 0;
}

mp_ui_id mp_ui_markup_element(const mp_ui_markup *m, const char *node) {
  int n = m && node ? find_node(m, m->current, node) : -1;
  return n >= 0 && m->seen[n] == m->serial ? m->ids[n] : 0;
}

int mp_ui_markup_focus_source(mp_ui_markup *m, const char *source) {
  if (!m || !source)
    return -1;
  for (unsigned i = 0; i < m->nodes; i++)
    if (m->owner[i] == m->current && is_collection(m->node[i][W_KIND]) && (m->node[i][W_FLAGS] & F_FOCUSABLE) &&
        !strcmp(str(m, m->node[i][W_BIND]), source)) {
      m->pending_focus = (int)i;
      m->pending_tries = 0;
      return 0;
    }
  return -1;
}

const char *mp_ui_markup_focused_source(const mp_ui_markup *m, const mp_ui *ui) {
  if (!m || !ui)
    return NULL;
  for (unsigned i = 0; i < m->nodes; i++)
    if (m->owner[i] == m->current && is_collection(m->node[i][W_KIND]) && m->ids[i] && m->seen[i] == m->serial &&
        mp_ui_has_focus(ui, m->ids[i], true))
      return str(m, m->node[i][W_BIND]);
  return NULL;
}

/* ---- declaring ---- */

typedef struct ctx {
  mp_ui *ui;
  mp_ui_markup *m;
  mp_ui_markup_bindings b;
  float grow; /* the shelf card being declared: 0 at rest .. 1 grown */
  uint8_t z;  /* the drawing order `layer` gives the node's floating descendants (style.z), 0 = none */
} ctx;

typedef struct paint {
  uint8_t token;
  uint32_t argb; /* 0 = none or the token */
} paint;

/* Roles without a theme profile: the nearest engine token. */
static const uint8_t role_tokens[MP_UI_MARKUP_ROLES] = {
    MP_UI_C_BG,       MP_UI_C_SURFACE, MP_UI_C_FG,       MP_UI_C_FG_MUTED,  MP_UI_C_ACCENT,       MP_UI_C_FOCUS_BG,
    MP_UI_C_FOCUS_FG, MP_UI_C_SELECTION, MP_UI_C_BORDER, MP_UI_C_TRACK,    MP_UI_C_SURFACE,      MP_UI_C_FG_SUBTLE,
    MP_UI_C_SUCCESS,  MP_UI_C_WARNING, MP_UI_C_DANGER,   MP_UI_C_FG,        MP_UI_C_SCRIM,        MP_UI_C_SURFACE_2,
    MP_UI_C_SURFACE_2, MP_UI_C_FG,     MP_UI_C_BORDER,   MP_UI_C_BORDER_STRONG, MP_UI_C_ACCENT,   MP_UI_C_INPUT};
enum { ROLE_DISABLED = 11 };

static paint color_of(const ctx *c, uint32_t word) {
  if (word == NONE)
    return (paint){0, 0};
  if ((word & 0xff000000u) == LITERAL)
    return (paint){0, 0xff000000u | (word & 0xffffffu)};
  if (word < MP_UI_MARKUP_ROLES && c->b.roles)
    return (paint){0, 0xff000000u | (c->b.roles[word] & 0xffffffu)};
  return (paint){word < MP_UI_MARKUP_ROLES ? role_tokens[word] : 0, 0};
}

/* v1 Home lines are 10 font rows apart (cap height 7): mp_font_line_height_px. */
enum { LINE_ROWS = 10 };

/* v1 sizes text by cap height in pixels; UI 2 draws Monogram at whole-number scales (cap height 7 per scale). */
static uint8_t type_of(uint32_t px) {
  unsigned scale = (px + 3) / 7;
  return scale <= 2 ? MP_UI_T_XS : scale == 3 ? MP_UI_T_SM : scale == 4 ? MP_UI_T_MD : scale == 5 ? MP_UI_T_LG
         : scale <= 7 ? MP_UI_T_XL : MP_UI_T_2XL;
}

static mp_ui_len len_of(uint32_t mode, uint32_t value) {
  switch (mode) {
  case M_GROW:
    return MP_UI_GROW(1);
  case M_FIT:
    return MP_UI_FIT;
  case M_PERCENT:
    return MP_UI_PCT((value + 50) / 100 ? (value + 50) / 100 : 1);
  default:
    return MP_UI_PX(value);
  }
}

static bool resolve(const ctx *c, const char *binding, const char *source, unsigned index, mp_ui_markup_value *v);

static bool asset(const ctx *c, const char *name, mp_ui_markup_value *v) {
  memset(v, 0, sizeof(*v));
  v->size = sizeof(*v);
  return name && *name && c->b.asset && c->b.asset(c->b.user, name, v);
}

static unsigned count_of(const ctx *c, const char *source) {
  unsigned n = c->b.count ? c->b.count(c->b.user, source) : 0;
  return n > 100000 ? 100000 : n;
}
static unsigned selection_of(const ctx *c, const char *source, unsigned count) {
  unsigned s = count && c->b.selection ? c->b.selection(c->b.user, source) : 0;
  return s < count ? s : (count ? count - 1 : 0);
}
static bool focus_within(const ctx *c, unsigned n) { return c->m->ids[n] && mp_ui_has_focus(c->ui, c->m->ids[n], true); }

static bool resolve(const ctx *c, const char *binding, const char *source, unsigned index, mp_ui_markup_value *v) {
  memset(v, 0, sizeof(*v));
  v->size = sizeof(*v);
  if (!binding || !*binding)
    return false;
  if (source && !strcmp(binding, "item.unselected")) {
    v->number = (int)((1.0f - c->grow) * 255.0f + 0.5f);
    return true;
  }
  if (source && !strcmp(binding, "item.has_image")) {
    mp_ui_markup_value im;
    resolve(c, "item.image", source, index, &im);
    v->number = im.image != NULL || im.picture != 0;
    return true;
  }
  if (source && (!strcmp(binding, "item.selected") || !strcmp(binding, "item.focused"))) {
    v->number = index == selection_of(c, source, count_of(c, source));
    if (v->number && !strcmp(binding, "item.focused")) {
      /* the focused node is the collection bound to source */
      bool focused = false;
      for (unsigned i = 0; i < c->m->nodes && !focused; i++)
        focused = c->m->owner[i] == c->m->current && is_collection(c->m->node[i][W_KIND]) &&
                  !strcmp(str(c->m, c->m->node[i][W_BIND]), source) && c->m->ids[i] &&
                  mp_ui_has_focus(c->ui, c->m->ids[i], true);
      v->number = focused;
    }
    return true;
  }
  if (!strncmp(binding, "asset-of:", 9)) {
    mp_ui_markup_value name;
    if (!resolve(c, binding + 9, source, index, &name) || !name.text)
      return false;
    return asset(c, name.text, v);
  }
  if (!strncmp(binding, "asset:", 6))
    return asset(c, binding + 6, v);
  if (!strncmp(binding, "focus:", 6)) {
    int n = find_node(c->m, c->m->current, binding + 6);
    v->number = n >= 0 && focus_within(c, (unsigned)n);
    return true;
  }
  return c->b.value && c->b.value(c->b.user, binding, source, index, v);
}

static bool node_visible(const ctx *c, unsigned n, const char *source, unsigned index) {
  const uint32_t *p = c->m->node[n];
  if (!p[W_VISIBLE])
    return true;
  mp_ui_markup_value v;
  resolve(c, str(c->m, p[W_VISIBLE]), source, index, &v);
  bool shown = v.number != 0;
  return (p[W_FLAGS] & F_UNLESS) ? !shown : shown;
}

/* Whether a screen-level node can hold focus now: shown, enabled, and a collection with items. */
static bool available(const ctx *c, unsigned n) {
  const uint32_t *p = c->m->node[n];
  if (!(p[W_FLAGS] & F_FOCUSABLE))
    return false;
  const char *source = str(c->m, p[W_BIND]);
  if (is_collection(p[W_KIND]))
    return count_of(c, source) > 0;
  mp_ui_markup_value v;
  resolve(c, source, NULL, 0, &v);
  return !(v.flags & MP_UI_MARKUP_DISABLED);
}

static void focus_node(ctx *c, uint32_t n) {
  if (n < c->m->nodes && c->m->ids[n])
    mp_ui_focus(c->ui, c->m->ids[n]);
  else if (n < c->m->nodes) {
    c->m->pending_focus = (int)n;
    c->m->pending_tries = 0;
  }
}

/* `screen:<name>`: the current screen and its focused node go on the back history. */
static int open_screen(mp_ui_markup *m, mp_ui *ui, const char *screen) {
  int next = find_screen(m, screen);
  if (next < 0 || m->history_count >= 16)
    return -1;
  mp_ui_id focused = mp_ui_focused(ui);
  unsigned at = m->screen[m->current][2];
  for (unsigned i = 0; i < m->nodes; i++)
    if (m->owner[i] == m->current && m->ids[i] == focused && focused)
      at = i;
  m->history[m->history_count] = (uint8_t)m->current;
  m->history_focus[m->history_count++] = (uint16_t)at;
  m->current = (unsigned)next;
  m->pending_focus = (int)m->screen[next][2];
  m->pending_tries = 0;
  memset(m->ids, 0, sizeof(m->ids));
  m->holder = 0;
  mp_ui__wake_at(ui, ui->now_us + 1);
  return 0;
}

/* `back`: the previous screen, focus on the node it had. */
static int back_screen(mp_ui_markup *m, mp_ui *ui) {
  if (!m->history_count)
    return -1;
  unsigned n = --m->history_count;
  m->current = m->history[n];
  m->pending_focus = m->history_focus[n];
  m->pending_tries = 0;
  memset(m->ids, 0, sizeof(m->ids));
  m->holder = 0;
  mp_ui__wake_at(ui, ui->now_us + 1);
  return 0;
}

int mp_ui_markup_open(mp_ui_markup *m, mp_ui *ui, const char *screen) {
  return m && ui && screen ? open_screen(m, ui, screen) : -1;
}

int mp_ui_markup_back(mp_ui_markup *m, mp_ui *ui) { return m && ui ? back_screen(m, ui) : -1; }

static void run_action(ctx *c, const char *action, const char *source, unsigned index) {
  mp_ui_markup *m = c->m;
  if (!action || !*action)
    return;
  if (!strncmp(action, "focus:", 6)) {
    int n = find_node(m, m->current, action + 6);
    if (n >= 0)
      focus_node(c, (unsigned)n);
    return;
  }
  if (!strncmp(action, "screen:", 7)) {
    (void)open_screen(m, c->ui, action + 7);
    return;
  }
  if (!strcmp(action, "back") && m->history_count) {
    (void)back_screen(m, c->ui);
    return;
  }
  if (c->b.action)
    c->b.action(c->b.user, action, source, index);
}

/* Accept and Back of a focusable node. */
static void actions(ctx *c, unsigned n, const char *source, unsigned count, unsigned index) {
  const uint32_t *p = c->m->node[n];
  mp_ui_handles(c->ui, MP_UI_ACT_ACCEPT, NULL);
  if (mp_ui_took(c->ui, MP_UI_ACT_ACCEPT)) {
    const char *action = str(c->m, p[W_ACTION]);
    if (!*action || !strcmp(action, "item.action")) {
      mp_ui_markup_value v;
      resolve(c, count ? "item" : source, count ? source : NULL, index, &v);
      action = v.action ? v.action : "";
    }
    run_action(c, action, count ? source : NULL, index);
  }
  const char *back = str(c->m, p[W_BACK]);
  if (*back || c->m->history_count) {
    mp_ui_handles(c->ui, MP_UI_ACT_BACK, NULL);
    if (mp_ui_took(c->ui, MP_UI_ACT_BACK))
      run_action(c, *back ? back : "back", count ? source : NULL, index);
  }
}

/* Up/Down past the end of a collection (no declared target): the first or last available item of the same column. */
static void edge_wrap(ctx *c, unsigned n, unsigned d) {
  const uint32_t *p = c->m->node[n];
  if (p[W_KIND] != K_COLLECTION)
    return; /* shelves and carousels keep their item */
  const char *source = str(c->m, p[W_BIND]);
  unsigned count = count_of(c, source), index = selection_of(c, source, count);
  if (!count)
    return;
  int64_t columns = p[W_COLUMNS] ? (int64_t)p[W_COLUMNS] : 1, column = (int64_t)index % columns;
  int64_t next = d == 0 ? ((int64_t)(count - 1) / columns) * columns + column : column, step = d == 0 ? -columns : columns;
  if (next >= (int64_t)count)
    next -= columns;
  for (; next >= 0 && next < (int64_t)count; next += step) {
    mp_ui_markup_value v;
    resolve(c, "item", source, (unsigned)next, &v);
    if (!(v.flags & MP_UI_MARKUP_DISABLED)) {
      if ((unsigned)next != index && c->b.select)
        c->b.select(c->b.user, source, (unsigned)next);
      return;
    }
  }
}

/* Explicit navigation of a focusable node; move(d) for the directions a collection moves inside itself. */
typedef bool (*move_fn)(ctx *c, unsigned n, unsigned direction, bool apply);
static void navigation(ctx *c, unsigned n, move_fn move) {
  const uint32_t *p = c->m->node[n];
  static const uint8_t acts[4] = {MP_UI_ACT_UP, MP_UI_ACT_DOWN, MP_UI_ACT_LEFT, MP_UI_ACT_RIGHT};
  for (unsigned d = 0; d < 4; d++) {
    bool inside = move && !(p[W_ALWAYS] & (1u << d)) && move(c, n, d, false);
    uint32_t target = p[W_UP + d];
    /* 2.0.0-pre.21: Up/Down never leave a collection, shelf or carousel by the engine's spatial move (owner,
     * 2026-12-08: "we should never change section by default unless explicitly intended"). A collection wraps to
     * its other end in the same column; a shelf or carousel stays. Only a declared target leaves. */
    bool edge = is_collection(p[W_KIND]) && d < 2 && !inside && target == NONE && count_of(c, str(c->m, p[W_BIND]));
    if (!inside && target == NONE && !edge)
      continue; /* auto: the engine's spatial move */
    mp_ui_handles(c->ui, acts[d], NULL);
    if (!mp_ui_took(c->ui, acts[d]))
      continue;
    unsigned back = c->m->came_from[n];
    if (edge)
      edge_wrap(c, n, d);
    else if (inside)
      move(c, n, d, true);
    else if ((p[W_ALWAYS] & (16u << d)) && back && back - 1 < c->m->nodes && c->m->owner[back - 1] == c->m->current &&
             available(c, back - 1))
      focus_node(c, back - 1); /* `return`: back to where focus came from (2.0.0-pre.20) */
    else if (target != NAV_NONE && target < c->m->nodes && available(c, target))
      focus_node(c, target);
  }
}

/* A collection's selection move in one direction (v1 rules: grid steps, wrap, rows kept for Left/Right, disabled
 * items skipped). Returns whether it moves; with apply, tells the host. */
static bool collection_move(ctx *c, unsigned n, unsigned d, bool apply) {
  const uint32_t *p = c->m->node[n];
  const char *source = str(c->m, p[W_BIND]);
  unsigned count = count_of(c, source);
  if (!count)
    return false;
  if ((p[W_FLAGS] & F_EDIT) && d >= 2) {
    if (apply)
      run_action(c, d == 2 ? "$edit.left" : "$edit.right", source, selection_of(c, source, count));
    return true;
  }
  unsigned index = selection_of(c, source, count);
  int columns = p[W_KIND] == K_COLLECTION ? (int)p[W_COLUMNS] : 1;
  if (p[W_KIND] != K_COLLECTION && d < 2)
    return false; /* shelves and carousels move sideways only */
  int delta = d == 2 ? -1 : d == 3 ? 1 : d == 0 ? -columns : columns;
  int64_t next = (int64_t)index + delta;
  for (unsigned attempts = 0; attempts++ < count;) {
    if (next < 0 || next >= (int64_t)count) {
      if (!(p[W_FLAGS] & F_WRAP))
        return false;
      next = next < 0 ? (int64_t)count - 1 : 0;
    }
    if (p[W_KIND] == K_COLLECTION && p[W_ROWS] > 1 && p[W_COLUMNS] > 1 && d >= 2 &&
        next / columns != (int64_t)index / columns)
      return false;
    mp_ui_markup_value v;
    resolve(c, "item", source, (unsigned)next, &v);
    if (!(v.flags & MP_UI_MARKUP_DISABLED)) {
      if (apply && (unsigned)next != index && c->b.select)
        c->b.select(c->b.user, source, (unsigned)next);
      return (unsigned)next != index || (p[W_FLAGS] & F_WRAP);
    }
    next += delta;
  }
  return false;
}

static void emit(ctx *c, unsigned n, const char *source, unsigned index, bool item_active, bool overlay_child);

static void children(ctx *c, unsigned n, const char *source, unsigned index, bool active) {
  bool overlay = c->m->node[n][W_KIND] == K_OVERLAY;
  for (unsigned child = n + 1; child < c->m->end[n]; child = c->m->end[child])
    emit(c, child, source, index, active, overlay);
}

/* A line of text of the node's font, logical pixels. */
static int line_px(ctx *c, const uint32_t *p) {
  return mp_ui__face_line(mp_ui__face_of(c->ui), LINE_ROWS, mp_ui__type_scale(c->ui, type_of(p[W_FONT]))) /
         (c->ui->scale > 0 ? c->ui->scale : 1);
}

static void text_child(ctx *c, const uint32_t *p, const char *text, paint fg, bool box_fit_width) {
  mp_ui_style t = {.size = sizeof(mp_ui_style)};
  t.type = type_of(p[W_FONT]);
  t.lines = (uint8_t)p[W_LINES];
  int line = line_px(c, p);
  if (p[W_H_MODE] == M_FIXED) {
    /* never show a cut line: ellipsize the last one that fits */
    int room = (int)p[W_H] - (int)p[W_PAD_T] - (int)p[W_PAD_B];
    unsigned fit = line > 0 && room > line ? (unsigned)(room / line) : 1;
    if (!t.lines || t.lines > fit)
      t.lines = (uint8_t)(fit > 255 ? 255 : fit);
  }
  t.overflow = (p[W_FLAGS] & F_TEXT_CLIP)  ? MP_UI_OVERFLOW_CLIP
               : (p[W_FLAGS] & F_SENTENCE) ? MP_UI_OVERFLOW_SENTENCE
                                           : MP_UI_OVERFLOW_ELLIPSIS;
  if ((p[W_FLAGS] & F_RESERVE_LINES) && t.lines) {
    /* as tall as its lines whatever the text: the layout does not move with the text's length */
    t.exact |= MP_UI_PX_MIN_H;
    t.min_h_px = (uint16_t)(t.lines * line);
  }
  if (p[W_FLAGS] & F_LAST_LINE) {
    /* anchor last-line: the node is one line tall at its last line; the lines above reach up out of it */
    t.position = MP_UI_POS_PARENT;
    t.anchor = MP_UI_ANCHOR_BOTTOM_LEFT;
  }
  t.text_align = (uint8_t)p[W_TEXT_ALIGN];
  t.align = t.text_align; /* lines shorter than the box: place the text, not only its lines within it */
  t.w = box_fit_width ? MP_UI_FIT : MP_UI_GROW(1);
  t.fg = fg.token;
  t.fg_argb = fg.argb;
  mp_ui_text(c->ui, "text", text, &t);
}

typedef struct shelf_user {
  ctx *c;
  unsigned n;
  const char *source;
} shelf_user;

static void shelf_card(mp_ui *ui, const mp_ui_shelf_card *card, void *user) {
  shelf_user *s = user;
  float before = s->c->grow;
  s->c->grow = card->grow;
  mp_ui_style box = {.size = sizeof(mp_ui_style)};
  box.w = MP_UI_PX(card->width);
  box.h = MP_UI_PX(card->height);
  mp_ui_open(ui, "card", 0, &box);
  children(s->c, s->n, s->source, card->index, card->lit);
  mp_ui_close(ui);
  s->c->grow = before;
}

static uint8_t nearest_space(int px) {
  static const int steps[] = {0, 4, 6, 8, 10, 12, 16, 20, 24, 32, 40, 48, 64};
  unsigned best = 0;
  for (unsigned i = 1; i < sizeof(steps) / sizeof(*steps); i++)
    if (abs(steps[i] - px) < abs(steps[best] - px))
      best = i;
  return (uint8_t)(MP_UI_SP_0 + best);
}

/* An empty collection, shelf or carousel shows its empty text, as in v1. */
static void empty_text(ctx *c, const uint32_t *p) {
  if (p[W_EMPTY] && !(p[W_FLAGS] & F_OPACITY_BIND))
    text_child(c, p, str(c->m, p[W_EMPTY]), color_of(c, p[W_FG]), false);
}

static void shelf(ctx *c, unsigned n, bool focused) {
  const uint32_t *p = c->m->node[n];
  const char *source = str(c->m, p[W_BIND]);
  unsigned count = count_of(c, source), selected = selection_of(c, source, count), before = selected;
  if (!count) {
    empty_text(c, p);
    return;
  }
  bool carousel = p[W_KIND] == K_CAROUSEL;
  int width = (int)(carousel ? p[W_FOCUS_W] : p[W_COLUMNS]), height = (int)(carousel ? p[W_FOCUS_H] : p[W_ROWS]);
  mp_ui_shelf_props props = {.size = sizeof(props)};
  props.card_width = width;
  props.card_height = height;
  props.gap = nearest_space((int)p[W_GAP] - width);
  props.focus_percent = (uint8_t)(carousel ? 100 : p[W_RADIUS]);
  props.scroll = carousel ? MP_UI_SHELF_CENTER : MP_UI_SHELF_END; /* a carousel centres its selection, as v1 */
  props.wrap = carousel && (p[W_FLAGS] & F_WRAP);
  shelf_user user = {c, n, source};
  (void)focused;
  mp_ui_shelf(c->ui, "shelf", count, &selected, shelf_card, &user, &props);
  if (selected != before && c->b.select)
    c->b.select(c->b.user, source, selected);
}

static void collection(ctx *c, unsigned n, bool focused) {
  mp_ui *ui = c->ui;
  const uint32_t *p = c->m->node[n];
  const char *source = str(c->m, p[W_BIND]);
  unsigned count = count_of(c, source), selected = selection_of(c, source, count);
  if (!count) {
    empty_text(c, p);
    return;
  }
  unsigned columns = p[W_COLUMNS], rows = p[W_ROWS], row_height = 0;
  if (p[W_FLAGS] & F_FIT_ROWS) {
    /* as many fixed-height rows as fit in the height the last layout gave the list */
    row_height = c->m->node[n + 1][W_H];
    mp_ui_rect box;
    if (!mp_ui_element_box(ui, c->m->ids[n], &box) && box.h >= 0) {
      int scale = ui->scale > 0 ? ui->scale : 1;
      unsigned fit = ((unsigned)(box.h / scale) + p[W_GAP]) / (row_height + p[W_GAP]);
      rows = fit < 1 ? 1 : fit < rows ? fit : rows;
    } else {
      mp_ui__wake_at(ui, ui->now_us + 1); /* no layout yet: declare again once there is one */
    }
  }
  unsigned slots = columns * rows, first = (selected / slots) * slots;
  if (p[W_FLAGS] & F_FOLLOW)
    first = selected >= slots ? (selected / columns - rows + 1) * columns : 0;
  mp_ui_style list = {.size = sizeof(mp_ui_style), .dir = MP_UI_DIR_COL, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)};
  list.shrink = 1; /* rows and cells take their share of the collection, as in v1 */
  list.exact = MP_UI_PX_GAP;
  list.gap_px = (uint16_t)p[W_GAP];
  if (row_height) {
    list.position = MP_UI_POS_PARENT; /* rows never add to the list's own size */
    list.clip = 1;
  }
  mp_ui_open(ui, "list", 0, &list);
  for (unsigned r = 0; r < rows; r++) {
    mp_ui_style row = {.size = sizeof(mp_ui_style), .dir = MP_UI_DIR_ROW, .w = MP_UI_GROW(1)};
    row.shrink = 1;
    row.h = row_height ? MP_UI_PX(row_height) : MP_UI_GROW(1);
    row.exact = MP_UI_PX_GAP;
    row.gap_px = (uint16_t)p[W_GAP];
    mp_ui_open(ui, "row", r, &row);
    for (unsigned col = 0; col < columns; col++) {
      mp_ui_style cell = {.size = sizeof(mp_ui_style), .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)};
      cell.shrink = 1;
      cell.clip = (p[W_FLAGS] & F_CLIP) ? 1 : 0;
      mp_ui_open(ui, "cell", col, &cell);
      unsigned item = first + r * columns + col;
      if (item < count)
        children(c, n, source, item, focused && item == selected);
      mp_ui_close(ui);
    }
    mp_ui_close(ui);
  }
  mp_ui_close(ui);
}

static void emit(ctx *c, unsigned n, const char *source, unsigned index, bool item_active, bool overlay_child) {
  mp_ui *ui = c->ui;
  mp_ui_markup *m = c->m;
  const uint32_t *p = m->node[n];
  uint32_t kind = p[W_KIND];
  if (kind == K_PRELOAD || !node_visible(c, n, source, index))
    return;
  const char *key = str(m, p[W_ID]);
  mp_ui_id id = mp_ui_id_of(ui, key, 0);
  bool screen_level = !source;
  bool active = screen_level ? mp_ui_has_focus(ui, id, true) : item_active;
  bool focusable = screen_level && (p[W_FLAGS] & F_FOCUSABLE) && available(c, n);

  mp_ui_style st = {.size = sizeof(mp_ui_style)};
  uint32_t w = p[W_W], h = p[W_H], wm = p[W_W_MODE], hm = p[W_H_MODE];
  bool rolling = kind == K_CAROUSEL || kind == K_SHELF;
  if (!rolling) {
    /* focus sizes: a fixed size eases to the focus size while the node holds focus */
    if (p[W_FOCUS_W] && wm == M_FIXED)
      w = (uint32_t)(mp_ui_animate(ui, key, 0x10001u, (float)(active ? p[W_FOCUS_W] : w), MP_UI_SPRING_SNAPPY) + 0.5f);
    else if (p[W_FOCUS_W] && active)
      wm = M_FIXED, w = p[W_FOCUS_W];
    if (p[W_FOCUS_H] && hm == M_FIXED)
      h = (uint32_t)(mp_ui_animate(ui, key, 0x10002u, (float)(active ? p[W_FOCUS_H] : h), MP_UI_SPRING_SNAPPY) + 0.5f);
    else if (p[W_FOCUS_H] && active)
      hm = M_FIXED, h = p[W_FOCUS_H];
  }
  st.w = len_of(wm, w);
  st.h = len_of(hm, h);
  if (kind == K_TEXT && (p[W_FLAGS] & F_LAST_LINE))
    st.h = MP_UI_PX(line_px(c, p) + p[W_PAD_T] + p[W_PAD_B]); /* one line: its text reaches up out of it */
  st.dir = kind == K_ROW ? MP_UI_DIR_ROW : MP_UI_DIR_COL;
  uint8_t ax = (uint8_t)p[W_ALIGN_X], ay = (uint8_t)p[W_ALIGN_Y];
  st.justify = kind == K_ROW ? ax : ay;
  st.align = kind == K_ROW ? ay : ax;
  st.exact = MP_UI_PX_GAP | MP_UI_PX_PAD | MP_UI_PX_RADIUS;
  st.gap_px = (uint16_t)(rolling ? 0 : p[W_GAP]);
  st.pad_px[0] = (uint16_t)p[W_PAD_L];
  st.pad_px[1] = (uint16_t)p[W_PAD_R];
  st.pad_px[2] = (uint16_t)p[W_PAD_T];
  st.pad_px[3] = (uint16_t)p[W_PAD_B];
  st.radius_px = (uint8_t)(rolling ? 0 : p[W_RADIUS]);
  /* v1 measures text itself and clips its box; here the text element measures, wraps and ellipsizes, and a clipped
   * box would not grow to the wrapped lines. */
  st.clip = (p[W_FLAGS] & F_CLIP) && kind != K_TEXT && kind != K_BUTTON ? 1 : 0;
  /* v1 gives a grow or percent box its share of the parent whatever its children need; they overflow it */
  st.shrink = kind != K_TEXT && kind != K_BUTTON && (wm == M_GROW || wm == M_PERCENT || hm == M_GROW || hm == M_PERCENT);
  paint bg = color_of(c, active && p[W_FOCUS_BG] != NONE ? p[W_FOCUS_BG] : p[W_BG]);
  if ((p[W_FLAGS] & F_BG_ALPHA) && (bg.argb || bg.token)) {
    uint32_t rgb = bg.argb ? bg.argb : (mp_ui_theme_color(mp_ui_theme_default(), (mp_ui_color)bg.token));
    bg.argb = (p[W_FIT] << 24) | (rgb & 0xffffffu);
    if (!p[W_FIT])
      bg = (paint){0, 0};
  }
  st.bg = bg.token;
  st.bg_argb = bg.argb;
  paint fg = color_of(c, active && p[W_FOCUS_FG] != NONE ? p[W_FOCUS_FG] : p[W_FG]);
  mp_ui_markup_value value;
  const char *binding = str(m, p[W_BIND]);
  bool leaf = kind == K_TEXT || kind == K_BUTTON || kind == K_IMAGE || kind == K_ICON;
  if (leaf)
    resolve(c, binding, source, index, &value);
  else
    memset(&value, 0, sizeof(value));
  if (value.flags & MP_UI_MARKUP_DISABLED)
    fg = color_of(c, ROLE_DISABLED);
  st.fg = fg.token;
  st.fg_argb = fg.argb;
  bool border = p[W_BORDER] != NONE && p[W_BORDER_WIDTH] && (!(p[W_FLAGS] & F_FOCUS_BORDER) || active);
  bool outline = border && (p[W_FLAGS] & F_BORDER_OUTSIDE);
  paint edge = color_of(c, p[W_BORDER]);
  if (border && !outline) {
    st.exact |= MP_UI_PX_BORDER;
    st.border_px = (uint8_t)p[W_BORDER_WIDTH];
    st.border_color = edge.token;
    st.border_argb = edge.argb;
  }
  unsigned opacity = p[W_OPACITY];
  if (p[W_FLAGS] & F_OPACITY_BIND) {
    mp_ui_markup_value v;
    resolve(c, str(m, p[W_EMPTY]), source, index, &v);
    unsigned amount = v.number < 0 ? 0 : v.number > 255 ? 255 : (unsigned)v.number;
    opacity = (opacity * amount + 127) / 255;
  }
  st.opacity = (uint8_t)(opacity >= 255 ? 0 : opacity);
  st.hidden = opacity == 0; /* laid out, not drawn */
  uint8_t outer_z = c->z;
  if (p[W_FLAGS] & F_LAYER) /* layer: floating descendants draw over the page's (style.z 1-99) */
    c->z = (uint8_t)(p[W_COLUMNS] < 1 ? 1 : p[W_COLUMNS] > 99 ? 99 : p[W_COLUMNS]);
  if (overlay_child || (p[W_FLAGS] & F_ABSOLUTE))
    st.z = c->z;
  if (p[W_FLAGS] & F_ABSOLUTE)
    st.position = MP_UI_POS_SCREEN;
  else if (overlay_child)
    st.position = MP_UI_POS_PARENT;
  if (st.position) {
    st.x = (int16_t)(int32_t)p[W_X];
    st.y = (int16_t)(int32_t)p[W_Y];
    if (p[W_FLAGS] & F_BOTTOM)
      st.anchor = MP_UI_ANCHOR_BOTTOM_LEFT;
  }
  if (focusable && !rolling)
    st.focus = MP_UI_FOCUSABLE;
  if (kind == K_COLUMN && (p[W_FLAGS] & F_FOLLOW))
    st.scroll = MP_UI_SCROLL_Y_START; /* focus-start: the focused child at the top */

  /* Image and icon nodes are elements of their own. */
  if (kind == K_IMAGE || (kind == K_ICON && !value.icon)) {
    mp_ui_picture_props pic = {.size = sizeof(pic)};
    pic.image = value.image;
    pic.handle = value.picture;
    static const uint8_t fits[4] = {MP_UI_FIT_COVER, MP_UI_FIT_CONTAIN, MP_UI_FIT_STRETCH, MP_UI_FIT_COVER};
    pic.fit = kind == K_ICON ? MP_UI_FIT_CONTAIN : fits[p[W_FIT] & 3];
    if (p[W_FLAGS] & F_MOTION)
      pic.motion = MP_UI_MOTION_LOOP;
    if (p[W_FLAGS] & F_CURVED) {
      pic.mask = MP_UI_MASK_CURVE;
      pic.mask_left = (uint8_t)p[W_FADE_L];
      pic.mask_inset = (uint8_t)p[W_FADE_B];
    } else {
      for (unsigned k = 0; k < 4; k++)
        pic.fade[k] = (uint8_t)p[W_FADE_L + k];
    }
    if (kind == K_ICON) {
      if (wm == M_FIT)
        st.w = MP_UI_PX(32);
      if (hm == M_FIT)
        st.h = MP_UI_PX(32);
    }
    mp_ui_picture(ui, key, &pic, &st);
  } else if (kind == K_ICON) {
    if (wm == M_FIT)
      st.w = MP_UI_FIT;
    st.icon_fit = (p[W_FLAGS] & F_ICON_FIT) ? 1 : 0;
    mp_ui_icon(ui, key, value.icon, &st);
  } else if (kind == K_OVERLAY) {
    mp_ui_open_stack(ui, key, 0, &st);
  } else {
    mp_ui_open(ui, key, 0, &st);
  }
  if (border && !outline && (p[W_FLAGS] & F_FOCUS_BORDER) && ui->last_node >= 0 && kind != K_TEXT && kind != K_ICON)
    ui->nodes[ui->last_node].selection = MP_UI__SEL_FRAME; /* 2.21.0: the focus frame is the highlight */
  else if (active && p[W_FOCUS_BG] != NONE && ui->last_node >= 0 && kind != K_TEXT && kind != K_ICON)
    ui->nodes[ui->last_node].selection = MP_UI__SEL_FILL; /* 2.21.0: the focus background is the highlight */
  if (screen_level) {
    m->ids[n] = mp_ui_last_id(ui);
    m->seen[n] = m->serial;
  }
  bool opened = !(kind == K_IMAGE || kind == K_ICON);
  if (focusable) {
    unsigned count = is_collection(kind) ? count_of(c, binding) : 0;
    navigation(c, n, kind == K_COLLECTION ? collection_move : NULL);
    actions(c, n, binding, count, selection_of(c, binding, count));
    if ((int)n == m->pending_focus) {
      /* asked again until it holds focus: a shelf, say, has nothing focusable before its first layout */
      if (mp_ui_has_focus(ui, mp_ui_last_id(ui), true) || ++m->pending_tries > 4)
        m->pending_focus = -1;
      else
        mp_ui_focus(ui, mp_ui_last_id(ui));
    }
  }
  if (opened) {
    switch (kind) {
    case K_TEXT:
    case K_BUTTON:
      text_child(c, p, value.text ? value.text : str(m, p[W_TEXT]), fg, wm == M_FIT);
      break;
    case K_COLLECTION:
      collection(c, n, active);
      break;
    case K_SHELF:
    case K_CAROUSEL:
      shelf(c, n, active);
      break;
    case K_COMPONENT:
    case K_SLIDER:
    case K_SWITCH:
    case K_FIELD:
    case K_PROGRESS:
    case K_SETTING:
      if (c->b.component)
        c->b.component(ui, c->b.user, kind_names[kind], binding, source, index, active);
      break;
    case K_SPACER:
      break;
    default:
      children(c, n, source, index, active);
      break;
    }
    if (outline) {
      /* border_position outside: a frame around the box, over its neighbours */
      /* The frame's size: the node's fixed size, else its box in the last layout (a frame of the same size until
       * the first layout). */
      int z = (int)p[W_BORDER_WIDTH], scale = ui->scale > 0 ? ui->scale : 1, bw = 0, bh = 0;
      mp_ui_rect box;
      bool known = !mp_ui_element_box(ui, id, &box);
      if (known)
        bw = box.w / scale, bh = box.h / scale;
      if (wm == M_FIXED)
        bw = (int)w;
      if (hm == M_FIXED)
        bh = (int)h;
      /* 2.0.0-pre.22: no box yet (the first layout of this node): declare once more at once, so the frame never
       * stays a dot until something else changes (a host that steps only on changes, such as a boot snapshot). */
      if (!known && (wm != M_FIXED || hm != M_FIXED))
        mp_ui__wake_at(ui, ui->now_us + 1);
      mp_ui_style f = {.size = sizeof(mp_ui_style), .position = MP_UI_POS_PARENT, .x = (int16_t)-z, .y = (int16_t)-z};
      f.w = MP_UI_PX(bw + 2 * z);
      f.h = MP_UI_PX(bh + 2 * z);
      f.exact = MP_UI_PX_BORDER;
      f.border_px = (uint8_t)z;
      f.border_color = edge.token;
      f.border_argb = edge.argb;
      mp_ui_open(ui, "outline", 0, &f);
      if (ui->last_node >= 0 && (p[W_FLAGS] & F_FOCUS_BORDER))
        ui->nodes[ui->last_node].selection = MP_UI__SEL_FRAME; /* 2.21.0: the focus frame is the highlight */
      mp_ui_close(ui);
    }
    mp_ui_close(ui);
  }
  c->z = outer_z;
}

void mp_ui_markup_declare(mp_ui *ui, mp_ui_markup *markup, const mp_ui_markup_bindings *bindings) {
  if (!ui || !markup)
    return;
  ctx c = {.ui = ui, .m = markup};
  if (bindings)
    memcpy(&c.b, bindings, bindings->size && bindings->size < sizeof(c.b) ? bindings->size : sizeof(c.b));
  const uint32_t *screen = markup->screen[markup->current];
  markup->serial++;
  paint bg = color_of(&c, screen[3]);
  mp_ui_style root = {.size = sizeof(mp_ui_style), .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .clip = 1};
  root.bg = bg.token;
  root.bg_argb = bg.argb;
  root.line_rows = LINE_ROWS; /* every text on the screen, components' included, spaces lines as v1 Home did */
  mp_ui_open(ui, str(markup, screen[0]), 0, &root);
  /* a pending focus whose node is not available falls back to the screen's initial node, then the first one */
  if (markup->pending_focus >= 0 && !available(&c, (unsigned)markup->pending_focus)) {
    markup->pending_focus = available(&c, screen[2]) ? (int)screen[2] : -1;
    markup->pending_tries = 0;
    for (unsigned i = 0; i < markup->nodes && markup->pending_focus < 0; i++)
      if (markup->owner[i] == markup->current && available(&c, i))
        markup->pending_focus = (int)i;
  }
  emit(&c, screen[1], NULL, 0, false, false);
  mp_ui_close(ui);
  /* where focus is now, and where it came from when it moved (focus moves between declarations) */
  unsigned holder = 0;
  for (unsigned i = 0; i < markup->nodes; i++)
    if (markup->owner[i] == markup->current && (markup->node[i][W_FLAGS] & F_FOCUSABLE) && markup->ids[i] &&
        markup->seen[i] == markup->serial && mp_ui_has_focus(ui, markup->ids[i], true))
      holder = i + 1; /* the last match is the deepest */
  if (holder && holder != markup->holder) {
    if (markup->holder)
      markup->came_from[holder - 1] = markup->holder;
    markup->holder = (uint16_t)holder;
  }
}
