/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Settings rows: slider, select, switch, navigation and value rows. */
#include "components-internal.h"

#include <stdio.h>

static int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static int stepped(int value, int step, int direction, int lo, int hi) {
  long long v = (long long)value + (long long)step * direction;
  return v < lo ? lo : v > hi ? hi : (int)v;
}

/* ---- Slider ---- */

typedef struct slider_edit {
  int value, minimum, maximum, step;
} slider_edit;

static void slider_adjust(void *user, int direction) {
  slider_edit *e = user;
  e->value = stepped(e->value, e->step, direction, e->minimum, e->maximum);
}

static int percent(int value, int minimum, int maximum) {
  return maximum > minimum ? (int)(((long long)(value - minimum) * 100 + (maximum - minimum) / 2) / (maximum - minimum))
                           : 0;
}

bool mp_ui_slider_row(mp_ui *ui, const char *key, const char *label, int *value, int minimum, int maximum, int step,
                      const mp_ui_row_props *props_in) {
  if (!ui || !value || maximum < minimum)
    return false;
  mp_ui_row_props props = mp_ui__row_props(props_in);
  int before = *value;
  if (step < 1)
    step = 1;
  *value = clamp(*value, minimum, maximum);
  bool lit = mp_ui__row_begin(ui, key, &props);
  mp_ui_id row = mp_ui_last_id(ui);
  bool *editing = mp_ui__flag(ui, row, "editing");
  slider_edit *edit = mp_ui__state_get(ui, mp_ui__hash_bytes(row, "edit", 4), sizeof(slider_edit), NULL);
  if (!props.disabled) {
    mp_ui_handles(ui, MP_UI_ACT_LEFT, NULL);
    mp_ui_handles(ui, MP_UI_ACT_RIGHT, NULL);
    mp_ui_handles(ui, MP_UI_ACT_ACCEPT, "Change");
    if (mp_ui_took(ui, MP_UI_ACT_LEFT))
      *value = stepped(*value, step, -1, minimum, maximum);
    if (mp_ui_took(ui, MP_UI_ACT_RIGHT))
      *value = stepped(*value, step, 1, minimum, maximum);
    if (mp_ui_took(ui, MP_UI_ACT_ACCEPT) && edit) {
      *edit = (slider_edit){*value, minimum, maximum, step};
      *editing = true;
    }
  }
  bool *info = mp_ui__row_info(ui, &props);
  mp_ui__row_label(ui, label);

  char text[32];
  const char *shown = props.value_text;
  if (!shown) {
    snprintf(text, sizeof(text), "%d%%", percent(*value, minimum, maximum));
    shown = text;
  }
  int track = mp_ui_theme_size(ui->theme, MP_UI_SZ_TRACK);
  int lead = mp_ui_theme_space(ui->theme, MP_UI_SP_4);
  int text_px = mp_ui__text_px(ui, shown, MP_UI_T_SM);
  int width = clamp(lead + track + lead + text_px, lead + track + 86, 380); /* the v1 settings geometry */
  int filled = maximum > minimum ? (int)((long long)(*value - minimum) * track / (maximum - minimum)) : 0;
  int knob = 6, half = knob / 2;
  filled = clamp(filled, half, track);
  uint8_t ink = props.disabled ? MP_UI_C_BORDER_STRONG : (lit ? MP_UI_C_FOCUS_FG : MP_UI_C_ACCENT);
  MP_UI_ROW(ui, "slider", .w = MP_UI_PX(width), .align = MP_UI_ALIGN_CENTER) {
    mp_ui_open(ui, "lead", 0, ST(.w = MP_UI_PX(lead), .h = MP_UI_PX(1)));
    mp_ui_close(ui);
    MP_UI_ROW(ui, "track", .w = MP_UI_PX(track + half), .h = MP_UI_PX(16), .align = MP_UI_ALIGN_CENTER) {
      mp_ui_open(ui, "fill", 0, ST(.w = MP_UI_PX(filled - half), .h = MP_UI_PX(6), .bg = ink));
      mp_ui_close(ui);
      mp_ui_open(ui, "knob", 0, ST(.w = MP_UI_PX(knob), .h = MP_UI_PX(16), .bg = ink));
      mp_ui_close(ui);
      mp_ui_open(ui, "rest", 0, ST(.w = MP_UI_PX(track - filled), .h = MP_UI_PX(6), .bg = MP_UI_C_TRACK));
      mp_ui_close(ui);
    }
    mp_ui_spacer(ui, "space");
    mp_ui_text(ui, "value", shown, ST(.lines = 1));
  }
  if (*editing && edit) {
    char body[32];
    snprintf(body, sizeof(body), "%d%%", percent(edit->value, edit->minimum, edit->maximum));
    int result = mp_ui__edit_dialog(ui, "edit", label, body, true, "Apply", slider_adjust, edit);
    if (result != 0)
      *editing = false;
    if (result > 0)
      *value = edit->value;
  }
  mp_ui__row_end(ui, label, &props, info);
  return *value != before;
}

/* ---- Select ---- */

static unsigned choice_index(const mp_ui_choice *choices, unsigned count, int value) {
  for (unsigned i = 0; i < count; ++i)
    if (choices[i].value == value)
      return i;
  return 0;
}

bool mp_ui_select_row(mp_ui *ui, const char *key, const char *label, int *value, const mp_ui_choice *choices,
                      unsigned count, const mp_ui_row_props *props_in) {
  if (!ui || !value || !choices || !count)
    return false;
  mp_ui_row_props props = mp_ui__row_props(props_in);
  int before = *value;
  bool lit = mp_ui__row_begin(ui, key, &props);
  bool *choosing = mp_ui__flag(ui, mp_ui_last_id(ui), "choosing");
  if (!props.disabled) {
    mp_ui_handles(ui, MP_UI_ACT_LEFT, NULL);
    mp_ui_handles(ui, MP_UI_ACT_RIGHT, NULL);
    mp_ui_handles(ui, MP_UI_ACT_ACCEPT, "Change");
    unsigned at = choice_index(choices, count, *value);
    if (mp_ui_took(ui, MP_UI_ACT_LEFT))
      *value = choices[(at + count - 1) % count].value;
    if (mp_ui_took(ui, MP_UI_ACT_RIGHT))
      *value = choices[(at + 1) % count].value;
    if (mp_ui_took(ui, MP_UI_ACT_ACCEPT))
      *choosing = true;
  }
  bool *info = mp_ui__row_info(ui, &props);
  mp_ui__row_label(ui, label);
  const char *shown = choices[choice_index(choices, count, *value)].label;
  mp_ui_text(ui, "value", shown ? shown : "", ST(.lines = 1, .fg = mp_ui__row_value_color(lit, &props)));
  if (*choosing)
    mp_ui_choice_dialog(ui, "choices", choosing, label, value, choices, count);
  mp_ui__row_end(ui, label, &props, info);
  return *value != before;
}

/* ---- Switch ---- */

bool mp_ui_switch_row(mp_ui *ui, const char *key, const char *label, bool *on, const mp_ui_row_props *props_in) {
  if (!ui || !on)
    return false;
  mp_ui_row_props props = mp_ui__row_props(props_in);
  bool before = *on;
  bool lit = mp_ui__row_begin(ui, key, &props);
  if (!props.disabled) {
    mp_ui_handles(ui, MP_UI_ACT_LEFT, NULL);
    mp_ui_handles(ui, MP_UI_ACT_RIGHT, NULL);
    mp_ui_handles(ui, MP_UI_ACT_ACCEPT, "Toggle");
    if (mp_ui_took(ui, MP_UI_ACT_LEFT))
      *on = false;
    if (mp_ui_took(ui, MP_UI_ACT_RIGHT))
      *on = true;
    if (mp_ui_took(ui, MP_UI_ACT_ACCEPT))
      *on = !*on;
  }
  bool *info = mp_ui__row_info(ui, &props);
  mp_ui__row_label(ui, label);
  uint8_t knob = props.disabled ? MP_UI_C_BORDER_STRONG : (*on ? MP_UI_C_ACCENT : MP_UI_C_FG_SUBTLE);
  MP_UI_ROW(ui, "switch", .w = MP_UI_FIXED(MP_UI_SZ_SWITCH_W), .h = MP_UI_FIXED(MP_UI_SZ_SWITCH_H), .px = MP_UI_SP_1,
            .align = MP_UI_ALIGN_CENTER, .justify = *on ? MP_UI_ALIGN_END : MP_UI_ALIGN_START,
            .bg = lit ? MP_UI_C_BORDER : MP_UI_C_SURFACE, .transition = MP_UI__FOCUS_SPRING) {
    mp_ui_open(ui, "knob", 0, ST(.w = MP_UI_PX(24), .h = MP_UI_PX(20), .bg = knob));
    mp_ui_close(ui);
  }
  mp_ui__row_end(ui, label, &props, info);
  return *on != before;
}

/* ---- Navigation and value rows ---- */

bool mp_ui_nav_row(mp_ui *ui, const char *key, const char *label, const char *value, const mp_ui_row_props *props_in) {
  if (!ui)
    return false;
  mp_ui_row_props props = mp_ui__row_props(props_in);
  bool lit = mp_ui__row_begin(ui, key, &props);
  bool opened = false;
  if (!props.disabled) {
    mp_ui_handles(ui, MP_UI_ACT_ACCEPT, "Open");
    opened = mp_ui_took(ui, MP_UI_ACT_ACCEPT);
  }
  bool *info = mp_ui__row_info(ui, &props);
  mp_ui__row_label(ui, label);
  uint8_t ink = mp_ui__row_value_color(lit, &props);
  MP_UI_ROW(ui, "trail", .gap = MP_UI_SP_6, .align = MP_UI_ALIGN_CENTER, .fg = ink) {
    if (value && *value)
      mp_ui_text(ui, "value", value, ST(.lines = 1));
    mp_ui_text(ui, "chevron", ">", NULL);
  }
  mp_ui__row_end(ui, label, &props, info);
  return opened;
}

void mp_ui_value_row(mp_ui *ui, const char *key, const char *label, const char *value,
                     const mp_ui_row_props *props_in) {
  if (!ui)
    return;
  mp_ui_row_props props = mp_ui__row_props(props_in);
  bool lit = mp_ui__row_begin(ui, key, &props);
  bool *info = mp_ui__row_info(ui, &props);
  mp_ui__row_label(ui, label);
  mp_ui_text(ui, "value", value ? value : "", ST(.lines = 1, .fg = mp_ui__row_value_color(lit, &props)));
  mp_ui__row_end(ui, label, &props, info);
}
