/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Progress view (2.5.0, MP_UI_FEATURE_PROGRESS_VIEW): the middle of a long-task screen, centred: a picture, the step
 * or the result, a subtitle, then the bar, the percentage and a hint while running, or a message and a button when
 * done or failed (proposal 0011). */
#include "components-internal.h"

#include <string.h>

/* The panel's middle column: the bar, the message and the button. */
#define MIDDLE_W 560

static void centred(mp_ui *ui, const char *key, const char *text, uint8_t type, uint8_t fg, uint16_t lines) {
  if (text && *text)
    mp_ui_text(ui, key, text, ST(.type = type, .fg = fg, .text_align = MP_UI_TEXT_CENTER, .lines = lines, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
}

bool mp_ui_progress_view(mp_ui *ui, const char *key, const mp_ui_progress_view_props *props_in) {
  if (!ui || !key)
    return false;
  mp_ui_progress_view_props p = {0};
  if (props_in)
    memcpy(&p, props_in, props_in->size && props_in->size < sizeof(p) ? props_in->size : sizeof(p));
  if (p.state > MP_UI_PROGRESS_FAILED)
    p.state = MP_UI_PROGRESS_FAILED;
  bool running = p.state == MP_UI_PROGRESS_RUNNING;
  bool pressed = false;
  mp_ui_id root = mp_ui_id_of(ui, key, 0), button = root;
  /* The state last shown, plus one (0: never), so focus moves only when the state changes. */
  uint8_t *shown = mp_ui__state_get(ui, mp_ui__hash_bytes(root, "progress-view", 13), 1, NULL);

  mp_ui_open(ui, key, 0,
             ST(.dir = MP_UI_DIR_COL, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .gap = MP_UI_SP_4,
                .align = MP_UI_ALIGN_CENTER, .justify = MP_UI_ALIGN_CENTER, .focus = MP_UI_FOCUSABLE));
  if (p.image)
    mp_ui_image_element(ui, "image", p.image, MP_UI_FIT_CONTAIN, NULL);
  centred(ui, "title", p.title, MP_UI_T_LG, MP_UI_C_FG, 2);
  centred(ui, "subtitle", p.subtitle, MP_UI_T_SM, MP_UI_C_FG_MUTED, 2);
  MP_UI_COL(ui, "middle", .w = MP_UI_PX(MIDDLE_W), .gap = MP_UI_SP_4, .pt = MP_UI_SP_2, .align = MP_UI_ALIGN_CENTER) {
    if (running) {
      mp_ui_progress(ui, "bar", p.percent < 0 ? -1 : p.percent > 100 ? 100 : p.percent, NULL);
      if (p.percent >= 0) {
        char text[8];
        int percent = p.percent > 100 ? 100 : p.percent;
        text[0] = '\0';
        if (percent >= 100)
          memcpy(text, "100%", 5);
        else if (percent >= 10)
          text[0] = (char)('0' + percent / 10), text[1] = (char)('0' + percent % 10), text[2] = '%', text[3] = '\0';
        else
          text[0] = (char)('0' + percent), text[1] = '%', text[2] = '\0';
        centred(ui, "percent", text, MP_UI_T_2XL, MP_UI_C_FG, 1);
      }
      centred(ui, "hint", p.hint, MP_UI_T_SM, MP_UI_C_FG_MUTED, 2);
    } else {
      char broken[1024]; /* 2.21.1: a path or a code wider than the column breaks between letters */
      centred(ui, "message", mp_ui__break_long_words(ui, p.message, MIDDLE_W, MP_UI_T_SM, broken, sizeof broken), MP_UI_T_SM,
              p.state == MP_UI_PROGRESS_FAILED ? MP_UI_C_DANGER : MP_UI_C_FG, 6); /* 2.17.0: 6 lines (was 3), then "..." */
      if (p.action && *p.action) {
        mp_ui_open(ui, "space", 0, ST(.h = MP_UI_PX(8)));
        mp_ui_close(ui);
        button = mp_ui_id_of(ui, "action", 0);
        pressed = mp_ui_button(ui, "action", p.action, NULL);
      }
    }
  }
  mp_ui_close(ui);

  /* While running the view holds focus and takes no buttons; when it ends, focus goes to the button. */
  if (shown && *shown != p.state + 1) {
    *shown = (uint8_t)(p.state + 1);
    mp_ui_focus(ui, running ? root : button);
  }
  return pressed;
}
