/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#include <minpocket/ui/features.h>

bool mp_ui_has(uint32_t feature) {
  switch (feature) {
  case MP_UI_FEATURE_CORE:
  case MP_UI_FEATURE_TOKENS:
  case MP_UI_FEATURE_STYLE:
  case MP_UI_FEATURE_ENGINE:
  case MP_UI_FEATURE_RENDER:
  case MP_UI_FEATURE_STEP:
  case MP_UI_FEATURE_PERF_HUD:
  case MP_UI_FEATURE_INPUT:
  case MP_UI_FEATURE_MOTION:
  case MP_UI_FEATURE_LAYERS:
  case MP_UI_FEATURE_ICONS:
  case MP_UI_FEATURE_SETTINGS_COMPONENTS:
  case MP_UI_FEATURE_ORIENTED_TARGETS:
  case MP_UI_FEATURE_LAYER_CACHE:
  case MP_UI_FEATURE_OVERLAYS:
  case MP_UI_FEATURE_TEXT_INPUT:
  case MP_UI_FEATURE_COLLECTIONS:
  case MP_UI_FEATURE_CANVAS:
  case MP_UI_FEATURE_PICKER:
  case MP_UI_FEATURE_SCREEN_TONE:
  case MP_UI_FEATURE_HOME:
  case MP_UI_FEATURE_MARKUP:
  case MP_UI_FEATURE_LINE_HEIGHT:
  case MP_UI_FEATURE_MARKUP_OPTIONS:
  case MP_UI_FEATURE_HOME_ICONS:
  case MP_UI_FEATURE_ICON_FIT:
  case MP_UI_FEATURE_MARKUP_SCREENS:
    return true;
  default:
    return false;
  }
}
