/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Settings rows: slider, select, switch, navigation and value rows. */
#include "components-internal.h"

#include <stdio.h>
#include <string.h>

static int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static int stepped(int value, int step, int direction, int lo, int hi) {
  long long v = (long long)value + (long long)step * direction;
  return v < lo ? lo : v > hi ? hi : (int)v;
}

/* ---- Slider ---- */

static void slider_track(mp_ui *ui, int value, int minimum, int maximum, const char *value_text, bool lit,
                         bool disabled);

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
    mp_ui_handles(ui, MP_UI_ACT_ACCEPT, props.accept ? props.accept : "Change");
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

  slider_track(ui, *value, minimum, maximum, props.value_text, lit, props.disabled);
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

/* The track, knob and value text of a slider row (also drawn by mp_ui_setting_row). */
static void slider_track(mp_ui *ui, int value, int minimum, int maximum, const char *value_text, bool lit,
                         bool disabled) {
  char text[32];
  const char *shown = value_text;
  if (!shown) {
    snprintf(text, sizeof(text), "%d%%", percent(value, minimum, maximum));
    shown = text;
  }
  int track = mp_ui_theme_size(ui->theme, MP_UI_SZ_TRACK);
  int lead = mp_ui_theme_space(ui->theme, MP_UI_SP_4);
  int text_px = mp_ui__text_px(ui, shown, MP_UI_T_SM);
  int width = clamp(lead + track + lead + text_px, lead + track + 86, 380); /* the v1 settings geometry */
  int filled = maximum > minimum ? (int)((long long)(value - minimum) * track / (maximum - minimum)) : 0;
  int knob = 6, half = knob / 2;
  filled = clamp(filled, half, track);
  uint8_t ink = disabled ? MP_UI_C_BORDER_STRONG : (lit ? MP_UI_C_FOCUS_FG : MP_UI_C_ACCENT);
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
    mp_ui_handles(ui, MP_UI_ACT_ACCEPT, props.accept ? props.accept : "Change");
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
  mp_ui_text(ui, "value", shown ? shown : "",
             ST(.lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS, .fg = mp_ui__row_value_color(lit, &props)));
  if (*choosing)
    mp_ui_choice_dialog(ui, "choices", choosing, label, value, choices, count);
  mp_ui__row_end(ui, label, &props, info);
  return *value != before;
}

/* ---- Switch ---- */

static void switch_track(mp_ui *ui, bool on, bool lit, bool disabled);

bool mp_ui_switch_row(mp_ui *ui, const char *key, const char *label, bool *on, const mp_ui_row_props *props_in) {
  if (!ui || !on)
    return false;
  mp_ui_row_props props = mp_ui__row_props(props_in);
  bool before = *on;
  bool lit = mp_ui__row_begin(ui, key, &props);
  if (!props.disabled) {
    mp_ui_handles(ui, MP_UI_ACT_LEFT, NULL);
    mp_ui_handles(ui, MP_UI_ACT_RIGHT, NULL);
    mp_ui_handles(ui, MP_UI_ACT_ACCEPT, props.accept ? props.accept : "Toggle");
    if (mp_ui_took(ui, MP_UI_ACT_LEFT))
      *on = false;
    if (mp_ui_took(ui, MP_UI_ACT_RIGHT))
      *on = true;
    if (mp_ui_took(ui, MP_UI_ACT_ACCEPT))
      *on = !*on;
  }
  bool *info = mp_ui__row_info(ui, &props);
  mp_ui__row_label(ui, label);
  switch_track(ui, *on, lit, props.disabled);
  mp_ui__row_end(ui, label, &props, info);
  return *on != before;
}

static void switch_track(mp_ui *ui, bool on, bool lit, bool disabled) {
  uint8_t knob = disabled ? MP_UI_C_BORDER_STRONG : (on ? MP_UI_C_ACCENT : MP_UI_C_FG_SUBTLE);
  MP_UI_ROW(ui, "switch", .w = MP_UI_FIXED(MP_UI_SZ_SWITCH_W), .h = MP_UI_FIXED(MP_UI_SZ_SWITCH_H), .px = MP_UI_SP_1,
            .align = MP_UI_ALIGN_CENTER, .justify = on ? MP_UI_ALIGN_END : MP_UI_ALIGN_START,
            .bg = lit ? MP_UI_C_BORDER : MP_UI_C_SURFACE, .transition = MP_UI__FOCUS_SPRING) {
    mp_ui_open(ui, "knob", 0, ST(.w = MP_UI_PX(24), .h = MP_UI_PX(20), .bg = knob));
    mp_ui_close(ui);
  }
}

/* ---- Navigation and value rows ---- */

bool mp_ui_nav_row(mp_ui *ui, const char *key, const char *label, const char *value, const mp_ui_row_props *props_in) {
  if (!ui)
    return false;
  mp_ui_row_props props = mp_ui__row_props(props_in);
  bool lit = mp_ui__row_begin(ui, key, &props);
  bool opened = false;
  if (!props.disabled) {
    mp_ui_handles(ui, MP_UI_ACT_ACCEPT, props.accept ? props.accept : "Open");
    opened = mp_ui_took(ui, MP_UI_ACT_ACCEPT);
  }
  bool *info = mp_ui__row_info(ui, &props);
  mp_ui__row_label(ui, label);
  uint8_t ink = mp_ui__row_value_color(lit, &props);
  MP_UI_ROW(ui, "trail", .gap = MP_UI_SP_6, .align = MP_UI_ALIGN_CENTER, .fg = ink) {
    if (value && *value)
      mp_ui_text(ui, "value", value, ST(.lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
    mp_ui_text(ui, "chevron", ">", NULL);
  }
  mp_ui__row_end(ui, label, &props, info);
  return opened;
}

/* ---- Button (2.5.0) ---- */

bool mp_ui_button(mp_ui *ui, const char *key, const char *label, const mp_ui_row_props *props_in) {
  if (!ui || !key)
    return false;
  mp_ui_row_props props = mp_ui__row_props(props_in);
  bool lit = mp_ui_has_focus(ui, mp_ui_id_of(ui, key, 0), true);
  uint8_t ink = props.disabled ? MP_UI_C_FG_MUTED : lit ? MP_UI_C_FOCUS_FG : MP_UI_C_FG;
  bool pressed = false;
  MP_UI_ROW(ui, key, .h = MP_UI_FIXED(MP_UI_SZ_ROW_SETTING), .px = MP_UI_SP_8, .align = MP_UI_ALIGN_CENTER,
            .justify = MP_UI_ALIGN_CENTER, .focus = props.disabled ? 0 : MP_UI_FOCUSABLE,
            .bg = lit ? MP_UI_C_FOCUS_BG : MP_UI_C_SURFACE,
            .border = MP_UI_B_1, .border_color = lit ? MP_UI_C_FOCUS_BG : MP_UI_C_BORDER, .fg = ink,
            .type = MP_UI_T_SM, .transition = MP_UI__FOCUS_SPRING) {
    if (!props.disabled) {
      mp_ui_handles(ui, MP_UI_ACT_ACCEPT, label);
      pressed = mp_ui_took(ui, MP_UI_ACT_ACCEPT);
    }
    mp_ui_text(ui, "label", label ? label : "", ST(.lines = 1));
  }
  return pressed;
}

void mp_ui_value_row(mp_ui *ui, const char *key, const char *label, const char *value,
                     const mp_ui_row_props *props_in) {
  if (!ui)
    return;
  mp_ui_row_props props = mp_ui__row_props(props_in);
  bool lit = mp_ui__row_begin(ui, key, &props);
  bool *info = mp_ui__row_info(ui, &props);
  mp_ui__row_label(ui, label);
  mp_ui_text(ui, "value", value ? value : "",
             ST(.lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS, .fg = mp_ui__row_value_color(lit, &props)));
  mp_ui__row_end(ui, label, &props, info);
}

/* 2.19.0: the value row, then its bar as the box (key, 1) after it (owner's sketch A, T167). */
void mp_ui_usage_row(mp_ui *ui, const char *key, const char *label, const char *value, int percent,
                     const mp_ui_row_props *props) {
  if (!ui)
    return;
  mp_ui_value_row(ui, key, label, value, props);
  mp_ui_open(ui, key, 1, ST(.dir = MP_UI_DIR_COL, .w = MP_UI_GROW(1)));
  mp_ui_progress(ui, "bar", percent < 0 ? 0 : percent > 100 ? 100 : percent, ST(.w = MP_UI_GROW(1)));
  mp_ui_close(ui);
}

/* ---- Setting row (2.0.0-pre.28): the same rows, drawn from a given state, for hosts that handle the input ---- */

void mp_ui_setting_row(mp_ui *ui, const char *key, const char *label, const mp_ui_setting_row_props *props_in) {
  if (!ui || !props_in)
    return;
  mp_ui_setting_row_props p = {0};
  size_t n = props_in->size && props_in->size < sizeof p ? props_in->size : sizeof p;
  memcpy(&p, props_in, n);
  bool lit = p.focused;
  /* A disabled label is muted, as v1 settings draw it (FG_SUBTLE is the value colour in the theme roles). */
  uint8_t ink = p.disabled ? MP_UI_C_FG_MUTED : (lit ? MP_UI_C_FOCUS_FG : MP_UI_C_FG);
  mp_ui_open(ui, key, 0,
             ST(.dir = MP_UI_DIR_ROW, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .px = MP_UI_SP_2,
                .align = MP_UI_ALIGN_CENTER, .bg = lit ? MP_UI_C_FOCUS_BG : MP_UI_C_BG, .fg = ink, .type = MP_UI_T_SM,
                .transition = MP_UI__FOCUS_SPRING));
  mp_ui__row_label(ui, label ? label : "");
  mp_ui_row_props rp = {.size = sizeof rp, .disabled = p.disabled};
  uint8_t value_ink = mp_ui__row_value_color(lit, &rp);
  if (p.note && *p.note) {
    uint32_t argb = 0xff000000u | (lit && p.note_focused_rgb ? p.note_focused_rgb : p.note_rgb);
    MP_UI_ROW(ui, "note", .pr = MP_UI_SP_6) {
      mp_ui_text(ui, "text", p.note, ST(.lines = 1, .fg_argb = p.note_rgb ? argb : 0, .fg = value_ink));
    }
  }
  switch (p.kind) {
  case MP_UI_SETTING_ROW_SWITCH:
    switch_track(ui, p.on, lit, p.disabled);
    break;
  case MP_UI_SETTING_ROW_SLIDER:
    slider_track(ui, p.value, p.minimum, p.maximum, p.value_text, lit, p.disabled);
    break;
  case MP_UI_SETTING_ROW_NAV:
    MP_UI_ROW(ui, "trail", .gap = MP_UI_SP_6, .align = MP_UI_ALIGN_CENTER, .fg = value_ink) {
      if (p.value_text && *p.value_text)
        mp_ui_text(ui, "value", p.value_text, ST(.lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
      mp_ui_text(ui, "chevron", ">", NULL);
    }
    break;
  default: /* value and select */
    if (p.value_glyph)
      mp_ui_icon(ui, "glyph", p.value_glyph, ST(.fg = value_ink));
    else if (p.value_text && *p.value_text)
      mp_ui_text(ui, "value", p.value_text, ST(.lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS, .fg = value_ink));
    break;
  }
  mp_ui_close(ui);
}
