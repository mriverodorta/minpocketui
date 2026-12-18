/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Button (2.5.0, MP_UI_FEATURE_BUTTON): Accept presses the focused one once, a disabled one never answers (nor takes focus, 2.10.0), and it is
 * as wide as its label, not as the box it stands in. */
#include <minpocket/ui/ui.h>

#include <stdio.h>

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);                                         \
      return 1;                                                                                                        \
    }                                                                                                                  \
  } while (0)

static int pressed, refused;
static mp_ui_id go, off;
static bool focus_off;

static void declare(mp_ui *ui, void *user) {
  (void)user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .align = MP_UI_ALIGN_CENTER) {
    go = mp_ui_id_of(ui, "go", 0);
    if (mp_ui_button(ui, "go", "Restart now", NULL))
      pressed++;
    off = mp_ui_id_of(ui, "off", 0);
    if (mp_ui_button(ui, "off", "Off", &(mp_ui_row_props){.size = sizeof(mp_ui_row_props), .disabled = true}))
      refused++;
  }
  if (focus_off)
    mp_ui_focus(ui, off);
}

static void press(mp_ui *ui, uint64_t *now) {
  mp_ui_input(ui, MP_UI_ACT_ACCEPT, true, *now += 1000);
  mp_ui_step(ui, declare, NULL, *now);
  mp_ui_input(ui, MP_UI_ACT_ACCEPT, false, *now += 1000);
  mp_ui_step(ui, declare, NULL, *now);
}

int main(void) {
  CHECK(mp_ui_has(MP_UI_FEATURE_BUTTON));
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 960, .height = 720});
  CHECK(ui);
  uint64_t now = 1000000;
  for (int i = 0; i < 5; ++i)
    mp_ui_step(ui, declare, NULL, now += 33333);
  CHECK(mp_ui_focused(ui) == go);
  press(ui, &now);
  CHECK(pressed == 1 && !refused);
  mp_ui_rect box;
  CHECK(mp_ui_element_box(ui, go, &box) == 0);
  CHECK(box.w > 0 && box.w < 480);
  focus_off = true;
  mp_ui_invalidate(ui); /* the host changed what it declares */
  mp_ui_step(ui, declare, NULL, now += 33333);
  focus_off = false;
  /* 2.10.0 (MP_UI_FEATURE_SKIP_DISABLED): a disabled button cannot take focus, so the request is refused and Accept
   * still goes to the focused one; the disabled one never answers */
  CHECK(mp_ui_focused(ui) == go);
  press(ui, &now);
  CHECK(pressed == 2 && !refused);
  mp_ui_destroy(ui);
  return 0;
}
