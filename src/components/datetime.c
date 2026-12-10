/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Date and time picker (2.4.0, proposal 0010): a date or a time entered field by field in a modal panel. Each field
 * shows its value in a box with the values one step up and down faded above and below; Up selects the value shown
 * above (one less), Down the one below (one more), and both wrap inside the field. The value is always valid and
 * inside min..max, so the picker never shows what it would refuse. */
#include "components-internal.h"

#include <stdio.h>
#include <string.h>

enum { F_YEAR, F_MONTH, F_DAY, F_HOUR, F_HOUR12, F_MINUTE, F_AMPM };
enum { MAX_FIELDS = 3, MESSAGE = 40, PANEL_W = 700, BOX_PAD = 14 };

typedef struct dt_edit {
  mp_ui_datetime value;
  uint8_t field; /* index into the mode's fields */
  bool open;
  char message[MESSAGE]; /* validate's refusal: one line, as much as the panel shows */
} dt_edit;
_Static_assert(sizeof(dt_edit) <= 48, "dt_edit must fit one state store entry");

static const mp_ui_datetime FIRST = {1970, 1, 1, 0, 0}, LAST = {9999, 12, 31, 23, 59};

static bool leap(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

static int days_in(int y, int m) {
  static const uint8_t days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  return m == 2 && leap(y) ? 29 : days[(m - 1) % 12];
}

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static int wrap(int v, int lo, int hi) {
  int n = hi - lo + 1;
  return lo + ((v - lo) % n + n) % n;
}

/* Every field in its own range, the day inside its month. */
static mp_ui_datetime valid(mp_ui_datetime v) {
  v.year = (int16_t)clampi(v.year, FIRST.year, LAST.year);
  v.month = (uint8_t)clampi(v.month, 1, 12);
  v.day = (uint8_t)clampi(v.day, 1, days_in(v.year, v.month));
  v.hour = (uint8_t)clampi(v.hour, 0, 23);
  v.minute = (uint8_t)clampi(v.minute, 0, 59);
  return v;
}

static long date_key(const mp_ui_datetime *v) { return (long)v->year * 10000 + v->month * 100 + v->day; }
static int time_key(const mp_ui_datetime *v) { return v->hour * 60 + v->minute; }

/* The props with defaults: the size rule, the range (all zero = the whole range) in order. */
static mp_ui_datetime_props props_of(const mp_ui_datetime_props *in) {
  mp_ui_datetime_props p = {0};
  if (in)
    memcpy(&p, in, in->size && in->size < sizeof(p) ? in->size : sizeof(p));
  p.size = sizeof(p);
  if (p.mode > MP_UI_DATETIME_TIME)
    p.mode = MP_UI_DATETIME_DATE;
  p.min = p.min.year ? valid(p.min) : FIRST;
  p.max = p.max.year ? valid(p.max) : LAST;
  if (date_key(&p.max) < date_key(&p.min) ||
      (date_key(&p.max) == date_key(&p.min) && time_key(&p.max) < time_key(&p.min)))
    p.max = p.min;
  return p;
}

/* Inside min..max. A date compares by its date; a time only on the range's first or last day, where it is bounded. */
static mp_ui_datetime in_range(mp_ui_datetime v, const mp_ui_datetime_props *p) {
  v = valid(v);
  if (p->mode == MP_UI_DATETIME_DATE) {
    if (date_key(&v) < date_key(&p->min))
      v.year = p->min.year, v.month = p->min.month, v.day = p->min.day;
    if (date_key(&v) > date_key(&p->max))
      v.year = p->max.year, v.month = p->max.month, v.day = p->max.day;
  } else {
    if (date_key(&v) == date_key(&p->min) && time_key(&v) < time_key(&p->min))
      v.hour = p->min.hour, v.minute = p->min.minute;
    if (date_key(&v) == date_key(&p->max) && time_key(&v) > time_key(&p->max))
      v.hour = p->max.hour, v.minute = p->max.minute;
  }
  return v;
}

static unsigned fields_of(const mp_ui_datetime_props *p, uint8_t out[MAX_FIELDS]) {
  if (p->mode == MP_UI_DATETIME_DATE) {
    out[0] = F_YEAR, out[1] = F_MONTH, out[2] = F_DAY;
    return 3;
  }
  if (p->hour12) {
    out[0] = F_HOUR12, out[1] = F_MINUTE, out[2] = F_AMPM;
    return 3;
  }
  out[0] = F_HOUR, out[1] = F_MINUTE;
  return 2;
}

/* One step of a field, wrapping inside it; the day follows the month's length and the result stays in range. */
static mp_ui_datetime step(mp_ui_datetime v, int field, int direction, const mp_ui_datetime_props *p) {
  switch (field) {
  case F_YEAR:
    v.year = (int16_t)wrap(v.year + direction, p->min.year, p->max.year);
    break;
  case F_MONTH:
    v.month = (uint8_t)wrap(v.month + direction, 1, 12);
    break;
  case F_DAY:
    v.day = (uint8_t)wrap(v.day + direction, 1, days_in(v.year, v.month));
    break;
  case F_HOUR:
    v.hour = (uint8_t)wrap(v.hour + direction, 0, 23);
    break;
  case F_HOUR12: {
    int pm = v.hour >= 12, h12 = wrap((v.hour % 12 ? v.hour % 12 : 12) + direction, 1, 12);
    v.hour = (uint8_t)(h12 % 12 + (pm ? 12 : 0));
    break;
  }
  case F_MINUTE:
    v.minute = (uint8_t)wrap(v.minute + direction, 0, 59);
    break;
  case F_AMPM:
    v.hour = (uint8_t)((v.hour + 12) % 24);
    break;
  }
  return in_range(v, p);
}

static void field_text(const mp_ui_datetime *v, int field, char out[8]) {
  switch (field) {
  case F_YEAR:
    snprintf(out, 8, "%04d", v->year);
    break;
  case F_MONTH:
    snprintf(out, 8, "%02d", v->month);
    break;
  case F_DAY:
    snprintf(out, 8, "%02d", v->day);
    break;
  case F_HOUR:
    snprintf(out, 8, "%02d", v->hour);
    break;
  case F_HOUR12:
    snprintf(out, 8, "%d", v->hour % 12 ? v->hour % 12 : 12);
    break;
  case F_MINUTE:
    snprintf(out, 8, "%02d", v->minute);
    break;
  default:
    snprintf(out, 8, "%s", v->hour >= 12 ? "PM" : "AM");
    break;
  }
}

int mp_ui_datetime_format(const mp_ui_datetime *value, const mp_ui_datetime_props *props, char *out, size_t capacity) {
  if (!value || (!out && capacity))
    return -1;
  mp_ui_datetime_props p = props_of(props);
  mp_ui_datetime v = valid(*value);
  if (p.mode == MP_UI_DATETIME_DATE)
    return snprintf(out, capacity, "%04d-%02d-%02d", v.year, v.month, v.day);
  if (p.hour12)
    return snprintf(out, capacity, "%d:%02d %s", v.hour % 12 ? v.hour % 12 : 12, v.minute, v.hour >= 12 ? "PM" : "AM");
  return snprintf(out, capacity, "%02d:%02d", v.hour, v.minute);
}

static void open_edit(dt_edit *e, const mp_ui_datetime *value, const mp_ui_datetime_props *p) {
  memset(e, 0, sizeof(*e));
  e->value = in_range(*value, p);
  e->open = true;
}

/* The committed value: the caller's value with the mode's part replaced. */
static mp_ui_datetime merged(const mp_ui_datetime *value, const dt_edit *e, const mp_ui_datetime_props *p) {
  mp_ui_datetime v = *value;
  if (p->mode == MP_UI_DATETIME_DATE)
    v.year = e->value.year, v.month = e->value.month, v.day = e->value.day;
  else
    v.hour = e->value.hour, v.minute = e->value.minute;
  return v;
}

/* The width of a field's box: its widest text at type lg and a margin, so any text face fits. */
static int box_width(const mp_ui *ui, int field) {
  const char *widest = field == F_YEAR ? "0000" : field == F_AMPM ? "PM" : "00";
  return mp_ui__text_px(ui, widest, MP_UI_T_LG) + 2 * BOX_PAD;
}

static void column(mp_ui *ui, unsigned index, const dt_edit *e, int field, bool lit, const mp_ui_datetime_props *p) {
  char above[8], shown[8], below[8];
  mp_ui_datetime up = step(e->value, field, -1, p), down = step(e->value, field, 1, p);
  field_text(&up, field, above);
  field_text(&e->value, field, shown);
  field_text(&down, field, below);
  /* At the range's edge a step can land on the same value: show no neighbour rather than a repeat. */
  if (!strcmp(above, shown))
    snprintf(above, sizeof(above), " ");
  if (!strcmp(below, shown))
    snprintf(below, sizeof(below), " ");
  mp_ui_open(ui, "field", index,
             ST(.dir = MP_UI_DIR_COL, .w = MP_UI_PX(box_width(ui, field)), .align = MP_UI_ALIGN_CENTER,
                .gap = MP_UI_SP_1));
  MP_UI_ROW(ui, "above", .align = MP_UI_ALIGN_CENTER, .fg = lit ? MP_UI_C_FG : MP_UI_C_FG_MUTED) {
    mp_ui_text(ui, "text", above, ST(.type = MP_UI_T_SM, .lines = 1));
  }
  mp_ui_open(ui, "box", 0,
             ST(.dir = MP_UI_DIR_ROW, .w = MP_UI_GROW(1), .py = MP_UI_SP_1, .justify = MP_UI_ALIGN_CENTER,
                .align = MP_UI_ALIGN_CENTER, .type = MP_UI_T_LG, .bg = lit ? MP_UI_C_ACCENT : MP_UI_C_INPUT,
                .fg = lit ? MP_UI_C_ACCENT_FG : MP_UI_C_FG));
  mp_ui_text(ui, "text", shown, ST(.lines = 1));
  mp_ui_close(ui);
  MP_UI_ROW(ui, "below", .align = MP_UI_ALIGN_CENTER, .fg = lit ? MP_UI_C_FG : MP_UI_C_FG_MUTED) {
    mp_ui_text(ui, "text", below, ST(.type = MP_UI_T_SM, .lines = 1));
  }
  mp_ui_close(ui);
}

static void separator(mp_ui *ui, unsigned index, const char *text) {
  mp_ui_open(ui, "sep", index, ST(.dir = MP_UI_DIR_ROW, .align = MP_UI_ALIGN_CENTER, .fg = MP_UI_C_FG_MUTED));
  mp_ui_text(ui, "text", text, ST(.type = MP_UI_T_LG, .lines = 1));
  mp_ui_close(ui);
}

static void legend(mp_ui *ui, unsigned index, uint16_t glyph, uint16_t glyph2, const char *label) {
  mp_ui_open(ui, "hint", index, ST(.dir = MP_UI_DIR_ROW, .gap = MP_UI_SP_1, .align = MP_UI_ALIGN_CENTER));
  if (glyph)
    mp_ui_icon(ui, "glyph", glyph, NULL);
  if (glyph2)
    mp_ui_icon(ui, "glyph2", glyph2, NULL);
  mp_ui_text(ui, "label", label, ST(.lines = 1));
  mp_ui_close(ui);
}

static const uint8_t picker_actions[] = {MP_UI_ACT_LEFT,   MP_UI_ACT_RIGHT, MP_UI_ACT_UP,   MP_UI_ACT_DOWN,
                                         MP_UI_ACT_ACCEPT, MP_UI_ACT_MENU, MP_UI_ACT_BACK};

/* The open picker as a modal layer. Returns 1 when committed (*value written), -1 when cancelled, 0 otherwise. */
static int picker_layer(mp_ui *ui, dt_edit *e, mp_ui_datetime *value, const mp_ui_datetime_props *p) {
  uint8_t fields[MAX_FIELDS];
  unsigned count = fields_of(p, fields);
  if (e->field >= count)
    e->field = 0;
  int result = 0;
  mp_ui__layer_open(ui, "picker");
  MP_UI_COL(ui, "panel", .w = MP_UI_PX(PANEL_W), .px = MP_UI_SP_4, .pt = MP_UI_SP_3, .pb = MP_UI_SP_4,
            .bg = MP_UI_C_SURFACE, .focus = MP_UI_FOCUSABLE) {
    for (unsigned i = 0; i < sizeof(picker_actions); ++i)
      mp_ui_handles(ui, (mp_ui_action)picker_actions[i], NULL);
    if (mp_ui_took(ui, MP_UI_ACT_LEFT) && e->field > 0)
      e->field--;
    if (mp_ui_took(ui, MP_UI_ACT_RIGHT) && e->field + 1u < count)
      e->field++;
    if (mp_ui_took(ui, MP_UI_ACT_UP))
      e->value = step(e->value, fields[e->field], -1, p), e->message[0] = 0;
    if (mp_ui_took(ui, MP_UI_ACT_DOWN))
      e->value = step(e->value, fields[e->field], 1, p), e->message[0] = 0;
    if (mp_ui_took(ui, MP_UI_ACT_BACK))
      result = -1;
    if (mp_ui_took(ui, MP_UI_ACT_ACCEPT) || mp_ui_took(ui, MP_UI_ACT_MENU)) {
      mp_ui_datetime v = merged(value, e, p);
      const char *refused = p->validate ? p->validate(p->user, &v) : NULL;
      if (refused) {
        snprintf(e->message, sizeof(e->message), "%s", refused);
      } else {
        *value = v;
        result = 1;
      }
    }
    MP_UI_ROW(ui, "title", .w = MP_UI_GROW(1), .h = MP_UI_FIXED(MP_UI_SZ_ROW_MD), .pl = MP_UI_SP_2,
              .align = MP_UI_ALIGN_CENTER) {
      const char *title = p->title ? p->title : p->mode == MP_UI_DATETIME_DATE ? "Date" : "Time";
      mp_ui_text(ui, "text", title, ST(.type = MP_UI_T_MD, .lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
    }
    MP_UI_ROW(ui, "fields", .w = MP_UI_GROW(1), .pt = MP_UI_SP_4, .gap = MP_UI_SP_2, .justify = MP_UI_ALIGN_CENTER,
              .align = MP_UI_ALIGN_CENTER) {
      for (unsigned i = 0; i < count; ++i) {
        if (fields[i] == F_AMPM)
          mp_ui_open(ui, "gap", 0, ST(.w = MP_UI_PX(16), .h = MP_UI_PX(1))), mp_ui_close(ui);
        column(ui, i, e, fields[i], i == e->field, p);
        if (i + 1 < count && fields[i + 1] != F_AMPM)
          separator(ui, i, p->mode == MP_UI_DATETIME_DATE ? "-" : ":");
      }
    }
    MP_UI_ROW(ui, "message", .w = MP_UI_GROW(1), .pt = MP_UI_SP_2, .justify = MP_UI_ALIGN_CENTER,
              .fg = MP_UI_C_DANGER) {
      mp_ui_text(ui, "text", e->message[0] ? e->message : " ",
                 ST(.type = MP_UI_T_SM, .lines = 1, .overflow = MP_UI_OVERFLOW_ELLIPSIS));
    }
    MP_UI_ROW(ui, "legends", .w = MP_UI_GROW(1), .pt = MP_UI_SP_2, .gap = MP_UI_SP_3, .justify = MP_UI_ALIGN_END,
              .align = MP_UI_ALIGN_CENTER, .type = MP_UI_T_SM) {
      legend(ui, 0, MP_UI_GLYPH_UP, MP_UI_GLYPH_DOWN, "Change");
      legend(ui, 1, MP_UI_GLYPH_LEFT, MP_UI_GLYPH_RIGHT, "Field");
      legend(ui, 2, mp_ui_action_glyph(ui, MP_UI_ACT_ACCEPT), 0, p->confirm ? p->confirm : "Set");
      legend(ui, 3, mp_ui_action_glyph(ui, MP_UI_ACT_BACK), 0, "Cancel");
    }
  }
  mp_ui_close(ui);
  return result;
}

static dt_edit *edit_of(mp_ui *ui, mp_ui_id id) {
  return mp_ui__state_get(ui, mp_ui__hash_bytes(id, "datetime", 8), sizeof(dt_edit), NULL);
}

bool mp_ui_datetime_dialog(mp_ui *ui, const char *key, bool *open, mp_ui_datetime *value,
                           const mp_ui_datetime_props *props) {
  if (!ui || !key || !open || !value)
    return false;
  mp_ui_datetime_props p = props_of(props);
  /* An empty box in the flow carries the dialog's identity; the picker itself is a modal layer. */
  mp_ui_open(ui, key, 0, ST(.w = MP_UI_PX(0), .h = MP_UI_PX(0)));
  dt_edit *e = edit_of(ui, mp_ui_last_id(ui));
  bool committed = false;
  if (!*open || !e) {
    if (e)
      e->open = false;
  } else {
    if (!e->open)
      open_edit(e, value, &p);
    int result = picker_layer(ui, e, value, &p);
    if (result) {
      committed = result > 0;
      e->open = false;
      *open = false;
    }
  }
  mp_ui_close(ui);
  return committed;
}

bool mp_ui_datetime_field(mp_ui *ui, const char *key, const char *label, mp_ui_datetime *value,
                          const mp_ui_datetime_props *props) {
  if (!ui || !key || !value)
    return false;
  mp_ui_datetime_props p = props_of(props);
  mp_ui_row_props row_props = {.size = sizeof(row_props), .info = p.info, .disabled = p.disabled};
  bool lit = mp_ui__row_begin(ui, key, &row_props);
  dt_edit *e = edit_of(ui, mp_ui_last_id(ui));
  if (!p.disabled && e) {
    mp_ui_handles(ui, MP_UI_ACT_ACCEPT, "Change");
    if (mp_ui_took(ui, MP_UI_ACT_ACCEPT) && !e->open)
      open_edit(e, value, &p);
  }
  bool *info = mp_ui__row_info(ui, &row_props);
  mp_ui__row_label(ui, label);
  char shown[24];
  mp_ui_datetime_format(value, &p, shown, sizeof(shown));
  MP_UI_ROW(ui, "trail", .align = MP_UI_ALIGN_CENTER, .fg = mp_ui__row_value_color(lit, &row_props)) {
    mp_ui_text(ui, "value", shown, ST(.lines = 1));
  }
  bool committed = false;
  if (e && e->open) {
    int result = picker_layer(ui, e, value, &p);
    if (result)
      e->open = false;
    committed = result > 0;
  }
  mp_ui__row_end(ui, label, &row_props, info);
  return committed;
}
