/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#include <minpocket/ui/style.h>

#include <string.h>

#define TAKE(field)                                                                                                    \
  if (overlay->field)                                                                                                  \
  style->field = overlay->field
#define TAKE_LEN(field)                                                                                                \
  if (overlay->field.kind || overlay->field.token || overlay->field.value)                                             \
  style->field = overlay->field

void mp_ui_style_merge(mp_ui_style *style, const mp_ui_style *overlay) {
  if (!style || !overlay)
    return;
  TAKE(dir);
  TAKE(align);
  TAKE(justify);
  TAKE(clip);
  TAKE(gap);
  TAKE(p);
  TAKE(px);
  TAKE(py);
  TAKE(pt);
  TAKE(pr);
  TAKE(pb);
  TAKE(pl);
  TAKE_LEN(w);
  TAKE_LEN(h);
  TAKE(min_w);
  TAKE(min_h);
  TAKE(max_w);
  TAKE(max_h);
  TAKE(bg);
  TAKE(fg);
  TAKE(border_color);
  TAKE(border);
  TAKE(radius);
  TAKE(type);
  TAKE(lines);
  TAKE(overflow);
  TAKE(text_align);
  TAKE(cache);
}

void mp_ui_recipe_resolve(const mp_ui_recipe *recipe, unsigned variant, unsigned size_index, unsigned state_flags,
                          mp_ui_style *out) {
  if (!out)
    return;
  memset(out, 0, sizeof(*out));
  out->size = sizeof(*out);
  if (!recipe)
    return;
  *out = recipe->base;
  out->size = sizeof(*out);
  if (recipe->variants && variant < recipe->variant_count)
    mp_ui_style_merge(out, &recipe->variants[variant]);
  if (recipe->sizes && size_index < recipe->size_count)
    mp_ui_style_merge(out, &recipe->sizes[size_index]);
  if (state_flags & MP_UI_STATE_SELECTED)
    mp_ui_style_merge(out, &recipe->selected);
  if (state_flags & MP_UI_STATE_FOCUSED)
    mp_ui_style_merge(out, &recipe->focused);
  if (state_flags & MP_UI_STATE_PRESSED)
    mp_ui_style_merge(out, &recipe->pressed);
  if (state_flags & MP_UI_STATE_DISABLED)
    mp_ui_style_merge(out, &recipe->disabled);
}
