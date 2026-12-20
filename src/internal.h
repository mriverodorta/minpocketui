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
  uint16_t spring_ms[MP_UI__SPRING_COUNT];
  uint16_t spring_bounce[MP_UI__SPRING_COUNT]; /* permille */
  bool is_default;
};

/* ---- Declared tree (rebuilt on each declare) ---- */

enum { MP_UI__NODE_BOX, MP_UI__NODE_STACK, MP_UI__NODE_TEXT, MP_UI__NODE_IMAGE, MP_UI__NODE_SPACER, MP_UI__NODE_ICON,
       MP_UI__NODE_CANVAS };

/* A picture's extras (2.0.0-pre.15); on = 0 for a plain image element. */
typedef struct mp_ui__picture {
  uint32_t handle;
  /* want: the host composes it (set by layout from mp_ui_set_external() and the placement); external, decided after
   * layout: 0 = drawn by the CPU, 1 = a hole (its clip cleared, listed), 2 = a level picture (nothing drawn, listed) */
  uint8_t on, external, want;
  uint8_t mask, mask_left, mask_inset;
  uint8_t fade[4];
  uint8_t motion;           /* 2.20.0: mp_ui_motion */
  uint64_t motion_start_us; /* 2.20.0: when its motion started (engine time) */
} mp_ui__picture;

typedef struct mp_ui__node {
  mp_ui_id id;
  int32_t parent, first, last, next; /* indices, -1 = none */
  uint8_t kind;
  uint8_t fit; /* image */
  mp_ui_style style;
  uint8_t fg, type; /* inherited, resolved tokens */
  uint8_t line_rows; /* inherited line height in font rows (2.0.0-pre.17), 1-12 */
  uint8_t builtin_glyphs; /* 2.1.0: draw in built-in Monogram and icons (the tray), inherited */
  uint32_t fg_argb; /* inherited literal text colour (2.0.0-pre.16), 0 = use fg */
  const char *text; /* in the frame text pool */
  int32_t text_len;
  mp_ui_image image;
  uint16_t icon;    /* MP_UI__NODE_ICON */
  uint16_t handles; /* bit per mp_ui_action declared with mp_ui_handles() */
  mp_ui_canvas_props canvas; /* MP_UI__NODE_CANVAS */
  mp_ui__picture picture;    /* MP_UI__NODE_IMAGE declared by mp_ui_picture() */
  uint8_t placement;         /* 2.8.0: mp_ui_placement */
  /* 2.11.0: the key and index it was declared with (the key cut to 19 bytes), for the layout check's paths */
  char key[20];
  uint32_t index;
  /* 2.17.0: set by the layout when a text limited to style.lines lines without an ellipsis had more lines, which
   * were dropped (the layout check reports it as cut text) */
  bool lines_cut;
  /* 2.21.0: the element is the selected item's highlight (MP_UI__SEL_*): its fill or its frame moves with the
   * selection motion */
  uint8_t selection;
} mp_ui__node;
enum { MP_UI__SEL_NONE = 0, MP_UI__SEL_FILL = 1, MP_UI__SEL_FRAME = 2 };

/* 2.11.0 (check.c): the MP_UI_LAYOUT_CHECK mode of a value (NULL, "" or "0" off; "abort" 2; anything else 1), and
 * the check after a layout: logs the issues to stderr when they change, and aborts in mode 2 when there are any. */
uint8_t mp_ui__layout_check_mode(const char *value);
void mp_ui__layout_check_after(mp_ui *ui);
const char *mp_ui__layout_issue_name(uint8_t kind);

/* A legend declared with mp_ui_handles(). */
typedef struct mp_ui__handler {
  int32_t node;
  uint8_t action;
  const char *legend; /* in the frame text pool, or NULL */
} mp_ui__handler;

/* What routing needs from the last laid-out tree: the next declaration
 * replaces ui->nodes, so focus and actions are resolved against this. */
typedef struct mp_ui__pnode {
  mp_ui_id id;
  int32_t parent;
  uint8_t focus, layer;
  uint16_t handles;
  mp_ui_rect box;
} mp_ui__pnode;

/* ---- Render list ---- */

enum { MP_UI__CMD_FILL, MP_UI__CMD_BORDER, MP_UI__CMD_TEXT, MP_UI__CMD_IMAGE, MP_UI__CMD_ICON, MP_UI__CMD_CANVAS };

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
  uint16_t icon;
  mp_ui_canvas_props canvas;   /* MP_UI__CMD_CANVAS */
  mp_ui__picture picture;      /* MP_UI__CMD_IMAGE of a picture */
  mp_ui_id node;               /* MP_UI__CMD_IMAGE of a picture: its element */
  const mp_ui_theme *theme;    /* MP_UI__CMD_CANVAS: for mp_ui_paint_color() */
  const mp_ui_text_face *face;       /* MP_UI__CMD_TEXT: the engine's face, NULL = Monogram (2.1.0) */
  const mp_ui_icon_source *icons;    /* MP_UI__CMD_ICON: the engine's icon source, NULL = built-in (2.1.0) */
  uint32_t glyph_serial;             /* MP_UI__CMD_TEXT and _ICON: the engine's glyph_serial, in the hash */
  uint32_t group;      /* id of the nearest element with presence, 0 = none */
  uint32_t base_color; /* colour before presence opacity (for exit fades) */
  /* Layer cache (2.0.0-pre.4): id of the nearest element with style.cache, 0 = none. The colour of a layer's
   * command carries only the opacity of presences inside the layer; the layer's own opacity is 255 - fade and is
   * applied when the layer is composed (or to each command when the layer is painted directly). */
  uint32_t layer;
  uint32_t local_hash; /* content hash relative to the layer's origin (equal = identical pixels in the layer) */
  uint8_t fade;
  int16_t layer_index; /* index in the list's layer table, -1 = none */
  uint8_t level;       /* 2.8.0: composition level (MP_UI_EXTERNAL_LEVELS), else 0 */
  uint8_t selection;   /* 2.21.0: MP_UI__SEL_* of a moving highlight (FILL or BORDER), drawn at sel_step */
  uint8_t sel_step;    /* 0..119: the instant in the 4 s selection loop */
  uint32_t solid;      /* 2.8.0: a FILL the host composes (picture.external = 2): its colour, opaque, as a 1x1 image */
} mp_ui__cmd;

/* A layer as one render list holds it: its commands, bounds and opacity. */
typedef struct mp_ui__list_layer {
  uint32_t id;
  int first, last, count; /* command indices */
  bool contiguous;        /* no other command between first and last: it can be composed in their place */
  mp_ui_rect box;         /* union of its commands' clips, in output pixels */
  /* When the first command fills the whole box (a scrim, a panel's background), that fill is drawn directly when
   * the layer is composed and the buffer holds only cbox, the union of the other commands' clips; else cbox = box.
   * Local coordinates are relative to cbox. */
  bool has_base;
  uint32_t base;
  mp_ui_rect cbox;
  uint8_t opacity;
  uint32_t sig;           /* content: keys and local hashes of its commands, and its size */
} mp_ui__list_layer;

enum { MP_UI__LIST_LAYERS = 32 };

typedef struct mp_ui__list {
  mp_ui__cmd *cmds;
  int count, capacity;
  char *text;
  size_t text_used, text_capacity;
  mp_ui__list_layer layers[MP_UI__LIST_LAYERS];
  int layer_count;
  int level_count;                     /* 2.8.0: 1 or more */
  int level_first[MP_UI_MAX_LEVELS];   /* index of each level's first command */
} mp_ui__list;

/* ---- Layer cache: offscreen buffers of cached elements, kept across frames ---- */

enum { MP_UI__LAYERS = 16, MP_UI__LAYER_STABLE = 2 };
#define MP_UI__LAYER_BUDGET ((size_t)16 << 20) /* bytes of layer pixels, DESIGN.md 6.7 */

typedef struct mp_ui__layer_entry { /* what a layer buffer holds, for its own damage */
  uint32_t key, hash;
  mp_ui_rect clip; /* relative to the layer */
} mp_ui__layer_entry;

typedef struct mp_ui__layer {
  uint32_t id;       /* 0 = free */
  uint32_t sig;      /* content at the last layout */
  uint32_t stable;   /* steps since the content last changed */
  uint32_t seen;     /* frame of the last step whose list held it */
  uint32_t used;     /* frame of the last render that composed it (LRU) */
  uint32_t *pixels;  /* NULL until it is composed */
  int width, height; /* logical, as stored */
  int orient;
  bool valid;        /* pixels match entries */
  mp_ui__layer_entry *entries;
  int entry_count, entry_capacity;
} mp_ui__layer;

/* ---- Damage history ---- */

enum { MP_UI__HISTORY = 8 };

typedef struct mp_ui__damage {
  mp_ui_rect rects[MP_UI_MAX_DAMAGE_RECTS];
  int count;
  bool full;
  uint32_t frame; /* in the history: the step that produced it */
} mp_ui__damage;

/* ---- State store: small per-element records that survive frames ---- */

typedef struct mp_ui__state_slot {
  mp_ui_id id; /* 0 = free */
  uint32_t last_seen;
  uint16_t bytes;
  _Alignas(8) unsigned char data[48];
} mp_ui__state_slot;

enum { MP_UI__STATE_SLOTS = 1024 };

typedef struct mp_layout mp_layout;

struct mp_ui {
  int width, height, scale; /* logical size and scale */
  /* 2.11.0: MP_UI_LAYOUT_CHECK (0 off, 1 log, 2 log and abort) and the issues last logged (a hash, to log changes) */
  uint8_t layout_check;
  uint32_t layout_check_hash;
  /* 2.11.0: boxes a declaration sized its content from (a list's rows that fit): when the layout it makes gives one a
   * different height, the step declares again at once. Reset at each declaration pass. */
  struct {
    mp_ui_id id;
    int h;
  } watches[16];
  uint8_t watch_count;
  const mp_ui_theme *theme;
  /* 2.1.0 glyph sources (glyphs.h): face.glyph == NULL = built-in Monogram, icons.icon == NULL = built-in icons.
   * glyph_serial counts mp_ui_set_text_face/mp_ui_set_icon_source calls; it is in the hash of every text and icon
   * command, so a change redraws them. font_id is Clay's fontId for the face (0 = Monogram). */
  mp_ui_text_face face;
  mp_ui_icon_source icons;
  uint32_t glyph_serial;
  uint16_t font_id;
  int builtin_glyphs; /* > 0 while a component that keeps built-in glyphs declares its elements */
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
  int32_t last_node; /* index of the element declared or opened last, -1 = none */

  mp_layout *layout;

  /* render lists: previous and current */
  mp_ui__list lists[2];
  int current; /* index of the newest list */
  uint32_t frame; /* number of completed steps */
  /* The last MP_UI__HISTORY steps that changed something (steps without damage are not kept, so a buffer's age
   * can span idle wakeups): history[n % HISTORY] is the n-th such step. history_lost is the frame + 1 of the newest
   * entry overwritten so far (0 = none), so a render can tell when the damage it needs is gone. */
  mp_ui__damage history[MP_UI__HISTORY];
  uint32_t history_count, history_lost;

  mp_ui__state_slot state[MP_UI__STATE_SLOTS];

  /* input and focus (input.c) */
  uint64_t now_us;
  mp_ui_controls controls;
  uint8_t queue[16];
  int queue_len;
  struct {
    bool down;
    uint64_t next_us;
    uint64_t since_us; /* when it went down */
  } held[MP_UI_ACT_COUNT_];
  uint16_t release_watch; /* bit per action: mp_ui_action_down() asked; its release declares again */
  mp_ui__handler *handlers;
  int handler_count, handler_capacity;
  mp_ui__pnode *prev;           /* last laid-out tree */
  int prev_count;
  mp_ui__handler *prev_handlers; /* node indices into prev; legends in prev_text */
  int prev_handler_count;
  char *prev_text;
  size_t prev_text_used, prev_text_capacity;
  mp_ui_id focus_id;
  mp_ui_id focus_request;     /* mp_ui_focus() target, resolved after the declaration */
  mp_ui_id focus_path[32];    /* ancestors of focus_id in the last declaration pass, nearest first */
  int focus_path_len;
  mp_ui_id focus_path_of;     /* the focus_id focus_path belongs to */
  uint8_t deliver_action;     /* action routed to deliver_to in this declaration */
  mp_ui_id deliver_to;
  bool declare_changed;       /* an action was taken or focus was requested while declaring */
  struct {
    mp_ui_id scope, opener;
  } scopes[8];
  int scope_depth;

  /* motion (motion.c) */
  bool reduced_motion;
  uint32_t external;      /* 2.8.0: MP_UI_EXTERNAL_* (mp_ui_set_external(); 2.0.0-pre.15 set_external_pictures) */
  bool animating_paint;   /* a transition or presence fade is running: lay out again next frame */
  bool animating_declare; /* an mp_ui_animate() value is moving: declare again next frame */
  /* 2.20.0 motion engine core */
  uint8_t animations;        /* mp_ui_animations */
  bool ambient;              /* an mp_ui_loop() was declared in the last declaration */
  bool ambient_pictures;     /* a moving motion picture was declared in the last declaration */
  bool ambient_selection;    /* 2.21.0: the last layout drew a moving highlight */
  uint8_t selection_motion;  /* 2.21.0: mp_ui_selection_motion */
  uint32_t ambient_idle_ms;  /* 30 -> 10 fps after this long without input (0: never) */
  uint64_t ambient_next_us;  /* when the next ambient frame is due */
  uint64_t first_us;         /* now_us of the first step (engine time 0) */
  uint64_t last_input_us;    /* last pressed input (0: none yet, counts from the first step) */

  /* layer cache (render.c) */
  mp_ui__layer layers[MP_UI__LAYERS];
  size_t layer_bytes;

  /* timers: a declaration asks to be run again at wake_us (absolute, 0 = none); reset when a declaration starts */
  uint64_t wake_us;
  /* toast queues (components/toasts.c), allocated by the first post */
  struct mp_ui__toasts *toasts;
  /* backdrop copies (components/backdrop.c), allocated when a backdrop is first declared */
  struct mp_ui__backdrops *backdrops;
  struct mp_ui__keyboard *keyboard; /* components/keyboard.c: the open keyboard and the clipboard */
  uint16_t *list_skip; /* components/collections.c: the focused row's title scroll while scroll_titles is set */
  int16_t grid_image_w, grid_image_h; /* components/collections.c: a grid tile's picture box, logical pixels */
  uint8_t screen_compact; /* components/collections.c: the open Screen is compact (2.0.0-pre.8) */
  uint8_t grid_flow;      /* components/collections.c: inside a flow grid's cell callback (2.0.0-pre.8) */
  uint8_t list_row; /* components/collections.c: inside a list row callback: 1 plain, 2 focused, 3 focused while the list is not */

  /* perf HUD */
  mp_ui_stats stats;
  bool hud, hud_dirty; /* hud_dirty: its rectangle needs a repaint next step */
};

/* input.c */
void mp_ui__route(mp_ui *ui, uint8_t action);
bool mp_ui__focus_fixup(mp_ui *ui); /* after a declaration; true when focus changed */
void mp_ui__snapshot(mp_ui *ui);    /* after layout: keep what routing needs */
void mp_ui__repeat(mp_ui *ui, uint64_t now_us, int64_t *next_due_us);
int64_t mp_ui__ambient_frame_us(const mp_ui *ui);
int32_t mp_ui__find_node(const mp_ui *ui, mp_ui_id id);
/* The focused element for legends: the focus outside modal layers when the
 * caller is not in one (its opener), else the focus itself. */
mp_ui_id mp_ui__legend_focus(const mp_ui *ui, bool caller_in_layer);
bool mp_ui__in_layer(const mp_ui *ui, int32_t node);

/* motion.c */
/* Eased progress in [0, 1] (may overshoot with bounce) of a spring started at
 * start_us; *done is set when it has finished. */
float mp_ui__spring_progress(const mp_ui *ui, uint8_t spring, uint64_t start_us, bool *done);
/* Colour of a transitioning element's sub-part at ui->now_us. */
uint32_t mp_ui__transition_color(mp_ui *ui, mp_ui_id id, uint32_t sub, uint8_t spring, uint32_t target);
/* Presence opacity 0-255 of an element at ui->now_us. */
uint8_t mp_ui__presence_alpha(mp_ui *ui, mp_ui_id id, uint8_t presence);
/* Copies fading-out commands of vanished presence groups from previous into current. */
void mp_ui__presence_exits(mp_ui *ui, const mp_ui__list *previous, mp_ui__list *current);
uint32_t mp_ui__color_alpha(uint32_t argb, uint8_t alpha);

/* icons.c */
const uint32_t *mp_ui__icon_mask(uint16_t icon, int *width, int *height); /* rows of bits, LSB = left */

/* scroll (render.c) */
typedef struct mp_ui__scroll {
  int offset; /* pixels scrolled down */
  int max;    /* largest offset from the last layout */
  /* MP_UI_SCROLL_Y_START (2.0.0-pre.18): the ease to the focused child */
  int from, target;
  uint64_t start_us;
} mp_ui__scroll;
mp_ui__scroll *mp_ui__scroll_state(mp_ui *ui, mp_ui_id id);

/* Declares again at at_us (absolute, step time) at the latest. Only inside a declaration. */
void mp_ui__wake_at(mp_ui *ui, uint64_t at_us);
void mp_ui__watch_height(mp_ui *ui, mp_ui_id id, int h);
/* 2.12.0: the element's height less what its nearest Y-scrolling ancestor's content runs past the viewport. */
int mp_ui__room_height(mp_ui *ui, mp_ui_id id);
/* components/toasts.c: frees the toast queues (engine destroy). */
void mp_ui__toasts_free(mp_ui *ui);
/* components/backdrop.c: frees backdrop copies not declared for a while (after each declaration), or all of them
 * (engine destroy). */
void mp_ui__backdrops_sweep(mp_ui *ui);
void mp_ui__backdrops_free(mp_ui *ui);
/* components/keyboard.c: erases and frees the keyboard state (engine destroy). */
void mp_ui__keyboard_free(mp_ui *ui);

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
/* 2.1.0: the engine's text face, NULL = built-in Monogram, and its icon source, NULL = built-in. */
static inline const mp_ui_text_face *mp_ui__face_of(const mp_ui *ui) { return ui->face.glyph ? &ui->face : NULL; }
static inline const mp_ui_icon_source *mp_ui__icons_of(const mp_ui *ui) { return ui->icons.icon ? &ui->icons : NULL; }
/* The same for one element: NULL for elements that keep built-in glyphs (the tray). */
static inline const mp_ui_text_face *mp_ui__node_face(const mp_ui *ui, const mp_ui__node *n) {
  return n && n->builtin_glyphs ? NULL : mp_ui__face_of(ui);
}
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
void mp_ui__state_drop(mp_ui *ui, mp_ui_id id);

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
/* After layout and exit fades: fills list->layers and each command's layer_index and local_hash. */
void mp_ui__list_layers(mp_ui__list *list);
/* 2.8.0: after layout and exit fades, before mp_ui__list_layers(): decides each listed picture's external mode and
 * splits the list into levels (MP_UI_EXTERNAL_LEVELS). */
void mp_ui__list_levels(const mp_ui *ui, mp_ui__list *list);
/* Frees every layer buffer (engine destroy). */
void mp_ui__layers_free(mp_ui *ui);

/* Damage between two lists, merged to at most MP_UI_MAX_DAMAGE_RECTS. */
void mp_ui__diff(const mp_ui__list *previous, const mp_ui__list *current, int out_w, int out_h,
                 mp_ui__damage *damage);
void mp_ui__damage_add(mp_ui__damage *damage, mp_ui_rect rect, int out_w, int out_h);

void mp_ui__padding_px(const mp_ui *ui, const mp_ui_style *style, int pad[4]); /* left, right, top, bottom */

mp_ui_rect mp_ui__rect_intersect(mp_ui_rect a, mp_ui_rect b);
mp_ui_rect mp_ui__rect_union(mp_ui_rect a, mp_ui_rect b);

#endif
