/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#ifndef MINPOCKET_UI_ENGINE_H
#define MINPOCKET_UI_ENGINE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <minpocket/ui/export.h>
#include <minpocket/ui/style.h>
#include <minpocket/ui/tokens.h>

MP_UI_BEGIN_DECLS

typedef struct mp_ui mp_ui;
typedef uint32_t mp_ui_id;

typedef struct mp_ui_rect {
  int x, y, w, h;
} mp_ui_rect;

typedef struct mp_ui_config {
  uint32_t size;              /* sizeof(mp_ui_config); 0 is accepted for literals */
  int width, height;          /* logical pixels (before scale) */
  int scale;                  /* integer UI scale; 0 = 1 */
  const mp_ui_theme *theme;   /* NULL = mp_ui_theme_default(); must outlive the engine */
  int max_elements;           /* 0 = 1024 */
  size_t text_bytes;          /* per-frame text storage; 0 = 64 KiB */
} mp_ui_config;

/* Creates an engine. All memory is allocated here; frames do not allocate.
 * Returns NULL on invalid configuration or out of memory. */
MP_UI_API mp_ui *mp_ui_create(const mp_ui_config *config);
MP_UI_API void mp_ui_destroy(mp_ui *ui);

/* Marks the tree out of date: the next mp_ui_step() declares it again. */
MP_UI_API void mp_ui_invalidate(mp_ui *ui);
/* Changes the logical size (for example on rotation); invalidates. */
MP_UI_API void mp_ui_resize(mp_ui *ui, int width, int height);
/* Physical pixel size of the output: logical size times scale. */
MP_UI_API void mp_ui_output_size(const mp_ui *ui, int *width, int *height);

/* ---- Declaration: only inside the declare callback of mp_ui_step(). ----
 * Each element is identified by its parent and (key, index); keys need only
 * be unique among siblings. The key string is not kept. */

/* A raw ARGB8888 image owned by the caller, which keeps the pixels alive
 * while the engine uses them and bumps generation when they change. */
typedef struct mp_ui_image {
  uint32_t size; /* sizeof(mp_ui_image); 0 is accepted for literals */
  const uint32_t *pixels;
  int width, height, stride; /* stride in pixels; 0 = width */
  uint32_t generation;
  uint8_t opaque; /* 2.0.0-pre.7: draw every pixel opaque, ignoring its alpha byte (XRGB pictures, such as decoded
                  * JPEG files) */
} mp_ui_image;

typedef enum mp_ui_fit { MP_UI_FIT_STRETCH = 0, MP_UI_FIT_CONTAIN, MP_UI_FIT_COVER } mp_ui_fit;

/* Opens a box; children follow until mp_ui_close(). style may be NULL. */
MP_UI_API void mp_ui_open(mp_ui *ui, const char *key, unsigned index, const mp_ui_style *style);
/* Opens a stack: every child is laid over the box (later children on top);
 * the first child decides the size of a FIT stack. */
MP_UI_API void mp_ui_open_stack(mp_ui *ui, const char *key, unsigned index, const mp_ui_style *style);
MP_UI_API void mp_ui_close(mp_ui *ui);
/* A text element. The UTF-8 text is copied. */
MP_UI_API void mp_ui_text(mp_ui *ui, const char *key, const char *utf8, const mp_ui_style *style);
/* An image element. A FIT size uses the image's own size times the scale. */
MP_UI_API void mp_ui_image_element(mp_ui *ui, const char *key, const mp_ui_image *image, mp_ui_fit fit,
                                   const mp_ui_style *style);
/* 2.0.0-pre.10 (MP_UI_FEATURE_CANVAS): Canvas, the one sanctioned slot for custom painting inside the layout (a
 * controller diagram, a plot). The element is sized by its style like any box (FIT is 0: give it a size or GROW);
 * the engine calls paint whenever it repaints any part of the box, already clipped to the box and to what changed,
 * possibly more than once per change (each buffer, each repainted rectangle) and later than the declaration.
 * So paint draws only from data that stays as it was declared until the next declaration, and the caller changes
 * revision whenever that drawing would change: an unchanged revision (and box) repaints nothing. */
typedef struct mp_ui_painter mp_ui_painter;
/* width and height: the canvas box in logical pixels (output pixels divided by the UI scale). */
typedef void (*mp_ui_paint_fn)(mp_ui_painter *painter, int width, int height, void *user);
typedef struct mp_ui_canvas_props {
  uint32_t size; /* sizeof(mp_ui_canvas_props); 0 is accepted for literals */
  mp_ui_paint_fn paint;
  void *user;
  uint32_t revision;
} mp_ui_canvas_props;
MP_UI_API void mp_ui_canvas(mp_ui *ui, const char *key, const mp_ui_canvas_props *props, const mp_ui_style *style);

/* Painting inside a paint callback, in logical pixels from the canvas box's top left (the engine multiplies by the
 * UI scale). Colours are 0xAARRGGBB; alpha below 255 blends. Everything is clipped to the box. */
MP_UI_API void mp_ui_paint_fill(mp_ui_painter *painter, int x, int y, int w, int h, uint32_t argb);
/* A rectangle outline `width` pixels wide, inside the rectangle. */
MP_UI_API void mp_ui_paint_frame(mp_ui_painter *painter, int x, int y, int w, int h, int width, uint32_t argb);
/* A one-pixel circle outline (midpoint circle) and a filled circle, both centred on (cx, cy). */
MP_UI_API void mp_ui_paint_circle(mp_ui_painter *painter, int cx, int cy, int radius, uint32_t argb);
MP_UI_API void mp_ui_paint_disc(mp_ui_painter *painter, int cx, int cy, int radius, uint32_t argb);
/* Monogram text with its 12-pixel cell top at y, `scale` times its size (1 = 12 px cell); returns its width. */
MP_UI_API int mp_ui_paint_text(mp_ui_painter *painter, int x, int y, const char *utf8, int scale, uint32_t argb);
/* Width of the text at that scale, in logical pixels; usable outside a paint callback. */
MP_UI_API int mp_ui_paint_text_width(const char *utf8, int scale);
/* The colour of a role in the engine's theme, opaque. */
MP_UI_API uint32_t mp_ui_paint_color(const mp_ui_painter *painter, mp_ui_color role);

/* 2.0.0-pre.15 (MP_UI_FEATURE_HOME): Picture, an image element with edge fades, an optional curved mask and a host
 * handle. A picture draws like mp_ui_image_element(), its alpha further scaled by:
 * - fade[side] (left, right, top, bottom): the side fades in linearly over that percent of the box;
 * - mask MP_UI_MASK_CURVE: v1 Home's background mask, an ellipse feathered toward the left. With the box w x h,
 *   x and y from its top left, rx = w * (100 - mask_left) / 100 and ry = h * (50 - mask_inset) / 100,
 *   q = ((w - x) / rx)^2 + ((y - h / 2) / ry)^2 and alpha = smoothstep(1 - q) (3t^2 - 2t^3), 0 where q >= 1;
 *   the software renderer orders-dithers it with a 4 x 4 Bayer matrix.
 * In external mode (mp_ui_set_external_pictures()) pictures are not drawn: each one clears its box in the UI's
 * output (transparent) and is listed by mp_ui_pictures() for the host to compose under the UI. */
typedef enum mp_ui_picture_mask { MP_UI_MASK_NONE = 0, MP_UI_MASK_CURVE } mp_ui_picture_mask;
typedef struct mp_ui_picture_props {
  uint32_t size;              /* sizeof(mp_ui_picture_props); 0 is accepted for literals */
  const mp_ui_image *image;   /* what software rendering draws; may be NULL in external mode */
  uint32_t handle;            /* the host's name for the picture, reported by mp_ui_pictures() */
  uint8_t fit;                /* mp_ui_fit */
  uint8_t fade[4];            /* left, right, top, bottom: percent of the box, 0-100 */
  uint8_t mask;               /* mp_ui_picture_mask */
  uint8_t mask_left;          /* MP_UI_MASK_CURVE: percent of the width left clear of the ellipse, 0-99 */
  uint8_t mask_inset;         /* MP_UI_MASK_CURVE: percent of the height inset at the top and bottom, 0-49 */
  uint8_t motion;             /* 2.20.0 (MP_UI_FEATURE_MOTION_PICTURES): mp_ui_motion */
} mp_ui_picture_props;
/* 2.20.0 (MP_UI_FEATURE_MOTION_PICTURES): a motion picture keeps moving on the host's GPU (proposal 0018): colour
 * cycling and effects whose pixels the host computes from the picture's time. The engine declares nothing per frame:
 * while a moving motion picture is declared, mp_ui_step() asks for frames at the ambient rate (motion.h: 30 fps, 10
 * fps after the ambient idle time) and the host composes each one with mp_ui_picture_motion()'s time. With Animations
 * Off, reduced motion, or drawn by the CPU (image), it shows its still frame: the image, time 0. */
typedef enum mp_ui_motion { MP_UI_MOTION_NONE = 0, MP_UI_MOTION_LOOP = 1 } mp_ui_motion;
/* A FIT size uses the image's own size times the scale, as mp_ui_image_element() does. */
MP_UI_API void mp_ui_picture(mp_ui *ui, const char *key, const mp_ui_picture_props *props, const mp_ui_style *style);
/* Off by default. Takes effect from the next layout (call mp_ui_invalidate() to lay out now). */
MP_UI_API void mp_ui_set_external_pictures(mp_ui *ui, bool external);
/* 2.20.0: a motion picture's time (id from mp_ui_placed_picture): 1 while it moves, with *time_ms since its motion
 * started; 0 when it shows its still frame (*time_ms = 0: not a motion picture, Animations Off, reduced motion);
 * -1 when no element has that id. */
MP_UI_API int mp_ui_picture_motion(const mp_ui *ui, mp_ui_id id, uint32_t *time_ms);
/* 2.20.0: true while a moving motion picture is declared: the host composes a frame at each time mp_ui_step()
 * returns, even when nothing was damaged. */
MP_UI_API bool mp_ui_motion_pictures(const mp_ui *ui);
/* A picture of the last layout, for the host's compositor. Boxes and clips are in output pixels (as
 * mp_ui_element_box()); turn them with mp_ui_target_rect() for an oriented target. */
typedef struct mp_ui_placed_picture {
  uint32_t size;      /* set by mp_ui_pictures() */
  uint32_t handle;
  mp_ui_id id;        /* the picture element */
  mp_ui_image image;  /* as declared, or zero when none was given */
  mp_ui_rect box;     /* the element's box */
  mp_ui_rect clip;    /* the part that may show (already within the output) */
  uint8_t alpha;      /* final opacity: presence, style.opacity and layer fades of its ancestors */
  uint8_t fit, mask, mask_left, mask_inset;
  uint8_t fade[4];
} mp_ui_placed_picture;
/* Writes up to max pictures of the last layout, bottom first, and returns how many there are (which may be more
 * than max). Pictures fading out after their element has gone are included. -1 on invalid arguments. */
MP_UI_API int mp_ui_pictures(const mp_ui *ui, mp_ui_placed_picture *out, int max);

/* ---- 2.8.0 (MP_UI_FEATURE_LEVELS): composition by the host's GPU ----
 * A host that composes images on a GPU asks for it with mp_ui_set_external():
 * - MP_UI_EXTERNAL_PICTURES: pictures (mp_ui_picture()) are composed by the host, as mp_ui_set_external_pictures().
 * - MP_UI_EXTERNAL_IMAGES: plain image elements (mp_ui_image_element()) are too, unless placed on the CPU with
 *   mp_ui_set_placement(). An image without a handle is identified by its pixels and generation.
 * - MP_UI_EXTERNAL_LEVELS: instead of clearing a hole in the UI for each picture, the output is split into levels.
 *   Level k is drawn as: its pictures (mp_ui_level_pictures()), then its UI (mp_ui_render_level()), over level k - 1.
 *   A new level starts at a picture that would cover UI drawn before it in the current level, so the composed frame
 *   equals what the software renderer draws, translucent pictures and fades included. An opaque picture that fills
 *   its box still clears a hole when MP_UI_MAX_LEVELS levels are in use; any other picture past that is drawn by the
 *   CPU. Without UI under pictures (the usual case) the output is one level. A plain fill that a picture lands on (a
 *   panel or row background) is handed to the host too when nothing of the level's UI is under it, so it needs no
 *   level: it is listed before the picture as a 1x1 image of its colour (opaque, image.pixels[0]) stretched over its
 *   box, with its opacity in alpha; a host may draw it as a solid rectangle.
 * Takes effect from the next layout (call mp_ui_invalidate() to lay out now). 0 = everything drawn by the CPU. */
enum {
  MP_UI_EXTERNAL_PICTURES = 1u << 0,
  MP_UI_EXTERNAL_IMAGES = 1u << 1,
  MP_UI_EXTERNAL_LEVELS = 1u << 2,
};
enum { MP_UI_MAX_LEVELS = 4 };
MP_UI_API void mp_ui_set_external(mp_ui *ui, uint32_t flags);
/* Where the element declared last (an image element or picture) is drawn: MP_UI_PLACE_AUTO (the default: by the host
 * when it composes images, else by the CPU) or MP_UI_PLACE_CPU (always into the UI by the CPU; for small images such
 * as icons and badges that change rarely). Only inside a declaration. */
typedef enum mp_ui_placement { MP_UI_PLACE_AUTO = 0, MP_UI_PLACE_CPU = 1 } mp_ui_placement;
MP_UI_API void mp_ui_set_placement(mp_ui *ui, mp_ui_placement placement);
/* A colour role of the engine's current theme, opaque 0xAARRGGBB: MP_UI_C_BG is what the software renderer fills
 * the output with, which a host composing levels draws first. 0 for a NULL engine. */
MP_UI_API uint32_t mp_ui_role_color(const mp_ui *ui, mp_ui_color role);
/* Levels of the last layout: 1 or more (1 without MP_UI_EXTERNAL_LEVELS or before the first step). */
MP_UI_API int mp_ui_levels(const mp_ui *ui);
/* The host-composed pictures of one level, in drawing order (as mp_ui_pictures()); -1 for a bad argument. */
MP_UI_API int mp_ui_level_pictures(const mp_ui *ui, int level, mp_ui_placed_picture *out, int max);

/* An empty element that grows along its parent's main axis. */
MP_UI_API void mp_ui_spacer(mp_ui *ui, const char *key);
/* ID of the element declared or opened last. */
MP_UI_API mp_ui_id mp_ui_last_id(const mp_ui *ui);
/* ID that (key, index) gets under the currently open element. */
MP_UI_API mp_ui_id mp_ui_id_of(const mp_ui *ui, const char *key, unsigned index);
/* ID that (key, index) gets under the element `parent`: names an element
 * before it is declared, for example to focus a page from a rail. */
MP_UI_API mp_ui_id mp_ui_id_child(mp_ui_id parent, const char *key, unsigned index);

/* Box of an element from the last layout, in output pixels. Returns 0 when
 * found, -1 otherwise. */
MP_UI_API int mp_ui_element_box(const mp_ui *ui, mp_ui_id id, mp_ui_rect *out);

/* ---- Layout check (2.11.0, MP_UI_FEATURE_LAYOUT_CHECK): what the last layout put where it does not fit ---- */
typedef enum mp_ui_layout_issue_kind {
  /* The element sticks out of its parent, which draws a box (a fill, border or picture) and neither clips nor
   * scrolls: a row wider than its card, content past the edge of its panel. */
  MP_UI_LAYOUT_OUTSIDE_PARENT = 1,
  /* The visible part of the element (inside every clipping or scrolling ancestor) leaves the output: a footer
   * pushed off the screen. Only the outermost such element is reported. */
  MP_UI_LAYOUT_OUTSIDE_SCREEN,
  /* The element covers an earlier sibling in the flow (room is that sibling): content run into a footer. */
  MP_UI_LAYOUT_OVERLAP,
  /* 2.13.0 (MP_UI_FEATURE_ICON_TEXT): an icon (MP_UI_ICON_*) beside one line of text in a row is not as tall as the
   * text's capitals (its box 6/5 of them: icons draw in the middle 20 of 24 pixels) or not centred on them, within a
   * pixel; room is the capitals. mp_ui_icon_text() and the components' headers keep it. */
  MP_UI_LAYOUT_ICON_TEXT,
  /* 2.15.0 (MP_UI_FEATURE_TEXT_CUT): one line of text without an ellipsis (MP_UI_OVERFLOW_CLIP, the default) that
   * the layout made narrower than its letters, and a clipping or scrolling ancestor cuts them mid-letter; box is the
   * whole line, room what is seen of it. Give it MP_UI_OVERFLOW_ELLIPSIS or more room (or .shrink when it is meant to
   * be clipped). Since 2.15.0 such letters also count at their whole width for the other kinds: a line running into
   * its neighbour is an overlap. */
  MP_UI_LAYOUT_TEXT_CUT,
} mp_ui_layout_issue_kind;

typedef struct mp_ui_layout_issue {
  uint32_t size;    /* set by mp_ui_layout_issues() */
  uint8_t kind;     /* mp_ui_layout_issue_kind */
  mp_ui_id id;
  mp_ui_rect box;   /* what the element shows, in output pixels: its box when it draws one, the letters of a text,
                     * otherwise what its children show (empty boxes and spacers are never reported) */
  mp_ui_rect room;  /* the parent's box, the output, or the covered sibling */
  char path[96];    /* keys from the root, "page/body/rows/r5" (index after '#' when not 0); cut with "..." */
} mp_ui_layout_issue;

/* Checks the last layout. Writes at most max issues to out (may be NULL with max 0) and returns how many there are.
 * With the environment variable MP_UI_LAYOUT_CHECK set (to "1", or "abort" to abort after logging), every step that
 * lays out logs the issues to stderr when they change ("mp-ui layout: ..."), for tests and on the device. */
MP_UI_API int mp_ui_layout_issues(const mp_ui *ui, mp_ui_layout_issue *out, int max);

/* Engine error from the last step: 0, or a positive errno-style value
 * (ENOSPC: element/text capacity, EINVAL: unbalanced open/close or a
 * duplicate key). The frame still renders what was valid. */
MP_UI_API int mp_ui_last_error(const mp_ui *ui);

/* Block macros over open/close. `ui` is evaluated more than once, so pass a
 * plain variable. At least one style prop is required, for example
 *   MP_UI_ROW(ui, "row", .gap = MP_UI_SP_2) { ... }
 * Do not leave a block with break, return or goto: mp_ui_close() would not
 * run. */
#define MP_UI__CAT2(a, b) a##b
#define MP_UI__CAT(a, b) MP_UI__CAT2(a, b)
#define MP_UI__BLOCK(ui, open_expr)                                                                                    \
  for (int MP_UI__CAT(mp_ui__block_, __LINE__) = ((open_expr), 0); MP_UI__CAT(mp_ui__block_, __LINE__) == 0;          \
       MP_UI__CAT(mp_ui__block_, __LINE__) = 1, mp_ui_close(ui))
#define MP_UI_BOX(ui, key, ...) MP_UI__BLOCK(ui, mp_ui_open((ui), (key), 0, &(mp_ui_style){.size = sizeof(mp_ui_style), __VA_ARGS__}))
#define MP_UI_ROW(ui, key, ...) MP_UI_BOX(ui, key, .dir = MP_UI_DIR_ROW, __VA_ARGS__)
#define MP_UI_COL(ui, key, ...) MP_UI_BOX(ui, key, .dir = MP_UI_DIR_COL, __VA_ARGS__)
#define MP_UI_STACK(ui, key, ...) MP_UI__BLOCK(ui, mp_ui_open_stack((ui), (key), 0, &(mp_ui_style){.size = sizeof(mp_ui_style), __VA_ARGS__}))

MP_UI_END_DECLS

#endif
