/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#include <minpocket/ui/features.h>

bool mp_ui_has(uint32_t feature) {
  switch (feature) {
  case MP_UI_FEATURE_CORE:
    return true;
  default:
    return false;
  }
}
