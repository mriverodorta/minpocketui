/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#include <minpocket/ui/ui.h>

#include <stdio.h>
#include <string.h>

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);                                         \
      return 1;                                                                                                        \
    }                                                                                                                  \
  } while (0)

int main(void) {
  CHECK(mp_ui_version() != NULL);
  CHECK(strcmp(mp_ui_version(), MP_UI_VERSION_STRING) == 0);
  CHECK(MP_UI_VERSION_MAJOR == 2);
  CHECK(mp_ui_has(MP_UI_FEATURE_CORE));
  CHECK(!mp_ui_has(MP_UI_FEATURE_NONE));
  for (uint32_t f = MP_UI_FEATURE_CORE; f <= MP_UI_FEATURE_ICON_SOURCE; ++f)
    CHECK(mp_ui_has(f));
  CHECK(mp_ui_has(MP_UI_FEATURE_LEVELS));
  CHECK(mp_ui_has(MP_UI_FEATURE_STEP_DOTS));
  CHECK(mp_ui_has(MP_UI_FEATURE_SKIP_DISABLED));
  CHECK(mp_ui_has(MP_UI_FEATURE_CHOICE_CARDS));
  CHECK(mp_ui_has(MP_UI_FEATURE_STEP_PAGE));
  CHECK(mp_ui_has(MP_UI_FEATURE_ROW_ACCEPT));
  CHECK(mp_ui_has(MP_UI_FEATURE_LAYOUT_CHECK));
  CHECK(mp_ui_has(MP_UI_FEATURE_TEXT_CUT)); /* 2.15.0 */
  CHECK(mp_ui_has(MP_UI_FEATURE_SHELF_ICON)); /* 2.17.0 */
  CHECK(mp_ui_has(MP_UI_FEATURE_USAGE_ROW));  /* 2.19.0 */
  CHECK(mp_ui_has(MP_UI_FEATURE_MOTION_ENGINE)); /* 2.20.0 */
  CHECK(mp_ui_has(MP_UI_FEATURE_MOTION_PICTURES));
  CHECK(mp_ui_has(MP_UI_FEATURE_SELECTION_MOTION)); /* 2.21.0 */
  CHECK(!mp_ui_has(MP_UI_FEATURE_SELECTION_MOTION + 1));
  CHECK(mp_ui_has(MP_UI_FEATURE_STATUS_AREA));
  CHECK(mp_ui_theme_size(mp_ui_theme_default(), MP_UI_SZ_STATUS_AREA) == 52); /* 2.14.0 */
  CHECK(!mp_ui_has(UINT32_MAX));
  printf("minpocket-ui %s\n", mp_ui_version());
  return 0;
}
