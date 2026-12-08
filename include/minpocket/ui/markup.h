/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#ifndef MINPOCKET_UI_MARKUP_H
#define MINPOCKET_UI_MARKUP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <minpocket/ui/engine.h>
#include <minpocket/ui/export.h>

MP_UI_BEGIN_DECLS

/* Markup (2.0.0-pre.16, MP_UI_FEATURE_MARKUP): theme screens written in the MinPocket theme scene format
 * (docs/MARKUP.md), compiled offline by tools/mp-ui-markup.py into the MPSCENE1 form that themes have always shipped.
 * mp_ui_markup_declare() declares the current screen through the same calls as C code (boxes, stacks, text,
 * pictures, icons, shelves), so markup and C share one layout, paint, focus and motion path. The host supplies the
 * content through bindings. */

typedef struct mp_ui_markup mp_ui_markup;

/* Limits of the compiled form. */
enum {
  MP_UI_MARKUP_MAX_BYTES = 128 * 1024,
  MP_UI_MARKUP_MAX_SCREENS = 32,
  MP_UI_MARKUP_MAX_NODES = 256,
  MP_UI_MARKUP_MAX_DEPTH = 24,
  MP_UI_MARKUP_ROLES = 24, /* colour roles, in the order docs/MARKUP.md lists them */
};

/* mp_ui_markup_value.flags */
enum {
  MP_UI_MARKUP_DISABLED = 1u << 0, /* the item or control cannot be focused or chosen; text in the disabled role */
  MP_UI_MARKUP_CHECKED = 1u << 1,
};

/* A bound value. Everything is borrowed: it must stay valid until mp_ui_markup_declare() returns (text is copied;
 * images must outlive the frame as for mp_ui_picture()). */
typedef struct mp_ui_markup_value {
  uint32_t size;            /* set by the interpreter */
  const char *text;         /* text, or the asset name an asset-of: binding resolves to */
  const char *action;       /* accept action of an item (item.action, or an empty action on a collection) */
  int number;               /* visible/unless (non-zero = true) and opacity_from (0-255) */
  uint32_t flags;           /* MP_UI_MARKUP_* */
  const mp_ui_image *image; /* image and icon nodes: what software rendering draws; NULL = none */
  uint32_t picture;         /* image nodes: the host's picture handle (mp_ui_pictures()); 0 = none */
  uint16_t icon;            /* icon nodes: an mp_ui_icon_id, drawn in the text colour; 0 = use image */
} mp_ui_markup_value;

/* Every callback may be NULL. source is NULL for screen-level bindings; inside a collection, shelf or carousel item
 * it is the collection's binding and index the item. */
typedef struct mp_ui_markup_bindings {
  uint32_t size; /* sizeof(mp_ui_markup_bindings); 0 is accepted for literals */
  void *user;
  /* Fills *out (zeroed first) and returns true, or false for an unknown binding (empty content). */
  bool (*value)(void *user, const char *binding, const char *source, unsigned index, mp_ui_markup_value *out);
  /* A theme asset by name (asset:<name>, and asset-of: bindings). */
  bool (*asset)(void *user, const char *name, mp_ui_markup_value *out);
  unsigned (*count)(void *user, const char *source);
  unsigned (*selection)(void *user, const char *source);
  /* The user moved a collection's selection. */
  void (*select)(void *user, const char *source, unsigned index);
  /* A host action of the focused node (anything but focus:<id>, screen:<name> and back with history). */
  void (*action)(void *user, const char *action, const char *source, unsigned index);
  /* component and the settings types (setting, slider, switch, field, progress): declare a UI 2 component in the
   * open box, which has the node's size. kind is the markup type name; focused is true while the node holds focus. */
  void (*component)(mp_ui *ui, void *user, const char *kind, const char *binding, const char *source, unsigned index,
                    bool focused);
  /* The theme's colours, 0xRRGGBB per role; NULL maps the roles to the engine theme's tokens. */
  const uint32_t *roles;
} mp_ui_markup_bindings;

/* Checks a compiled document as mp_ui_markup_load() does. Returns 0, or EINVAL (malformed), EBADMSG (checksum),
 * EFBIG (over the limits). */
MP_UI_API int mp_ui_markup_validate(const void *data, size_t bytes);
/* Loads a compiled document (the bytes are copied). Returns NULL and sets *error (if not NULL) as above, or ENOMEM. */
MP_UI_API mp_ui_markup *mp_ui_markup_load(const void *data, size_t bytes, int *error);
MP_UI_API void mp_ui_markup_free(mp_ui_markup *markup);

/* The document's theme id (0-15) and its screens. */
MP_UI_API unsigned mp_ui_markup_identity(const mp_ui_markup *markup);
MP_UI_API unsigned mp_ui_markup_screen_count(const mp_ui_markup *markup);
MP_UI_API const char *mp_ui_markup_screen_name(const mp_ui_markup *markup, unsigned index);
/* Shows a screen (the first is shown after loading) with focus on its initial node, and clears the back history.
 * Returns 0, or -1 when there is no such screen. Takes effect at the next declaration (call mp_ui_invalidate()). */
MP_UI_API int mp_ui_markup_show(mp_ui_markup *markup, const char *screen);
MP_UI_API const char *mp_ui_markup_current_screen(const mp_ui_markup *markup);
/* 2.0.0-pre.25 (MP_UI_FEATURE_MARKUP_SCREENS): the host's own `screen:<name>` and `back` actions. Open shows a screen
 * and puts the current one, with its focused node, on the back history (16 deep), so `back` (Back on any focusable
 * node, or mp_ui_markup_back()) returns to the node it left. Back returns to the previous screen. Both return 0, or -1
 * for an unknown screen, a full history (open) or an empty one (back). They take effect at the next step. */
MP_UI_API int mp_ui_markup_open(mp_ui_markup *markup, mp_ui *ui, const char *screen);
MP_UI_API int mp_ui_markup_back(mp_ui_markup *markup, mp_ui *ui);
/* Focuses a node of the current screen by its id at the next declaration. Returns 0, or -1 for an unknown or
 * unfocusable node. */
MP_UI_API int mp_ui_markup_focus(mp_ui_markup *markup, const char *node);

/* The element a node of the current screen became in the last declaration (for mp_ui_element_box(), mp_ui_focus(),
 * mp_ui_has_focus()), or 0 when it was not declared (hidden, another screen, or inside an item template). */
MP_UI_API mp_ui_id mp_ui_markup_element(const mp_ui_markup *markup, const char *node);
/* 2.0.0-pre.19: the binding (source) of the current screen's collection, shelf or carousel that holds focus, itself or
 * in an item, after the last declaration; NULL when focus is elsewhere. A host uses it to follow which collection
 * its screen-level bindings describe (v1 mp_ui_scene_focused_source()). */
MP_UI_API const char *mp_ui_markup_focused_source(const mp_ui_markup *markup, const mp_ui *ui);
/* 2.0.0-pre.19: focuses the current screen's focusable collection, shelf or carousel bound to source at the next
 * declaration (v1 mp_ui_scene_focus_source()). Returns 0, or -1 when there is none. */
MP_UI_API int mp_ui_markup_focus_source(mp_ui_markup *markup, const char *source);

/* Declares the current screen inside the open element (or as the root), filling it. Call it from the declare
 * callback of mp_ui_step() on every declaration. */
MP_UI_API void mp_ui_markup_declare(mp_ui *ui, mp_ui_markup *markup, const mp_ui_markup_bindings *bindings);

MP_UI_END_DECLS

#endif
