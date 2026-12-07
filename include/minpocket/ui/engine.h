/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#ifndef MINPOCKET_UI_ENGINE_H
#define MINPOCKET_UI_ENGINE_H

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
