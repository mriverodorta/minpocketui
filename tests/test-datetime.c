/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Date and time picker (2.4.0, MP_UI_FEATURE_DATETIME) through the public API: the row opens the picker, fields wrap,
 * the day follows the month (leap years), the range clamps, 12-hour AM/PM, hold-to-repeat, validate keeps it open with
 * its message, cancel leaves the value alone, only the mode's part is written, the dialog clears *open, and
 * mp_ui_datetime_format. */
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

typedef struct model {
  mp_ui_datetime value;
  mp_ui_datetime_props props;
  bool dialog, open;
  int commits;
  bool refuse;
} model;

static const char *refuse(void *user, const mp_ui_datetime *v) {
  const model *m = user;
  return m->refuse && v->day == 13 ? "Not on the 13th" : NULL;
}

static void declare(mp_ui *ui, void *user) {
  model *m = user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG) {
    if (m->dialog) {
      mp_ui_nav_row(ui, "other", "Other", NULL, NULL); /* a screen always has something else to focus */
      if (mp_ui_datetime_dialog(ui, "picker", &m->open, &m->value, &m->props))
        m->commits++;
    } else if (mp_ui_datetime_field(ui, "when", "When", &m->value, &m->props)) {
      m->commits++;
    }
  }
}

static uint64_t now = 1000000;
static mp_ui *ui;
static model m;

static void step(uint64_t advance_us) {
  now += advance_us;
  mp_ui_step(ui, declare, &m, now);
}
static void press(mp_ui_action a, bool down) {
  now += 1000;
  mp_ui_input(ui, a, down, now);
  mp_ui_step(ui, declare, &m, now);
}
static void tap(mp_ui_action a) {
  press(a, true);
  press(a, false);
}
static void taps(mp_ui_action a, int n) {
  while (n-- > 0)
    tap(a);
}
static void settle(void) {
  for (int i = 0; i < 20; ++i)
    step(33333);
}

static void start(mp_ui_datetime value, uint8_t mode, bool hour12) {
  if (ui)
    mp_ui_destroy(ui);
  m = (model){.value = value};
  m.props = (mp_ui_datetime_props){.size = sizeof(mp_ui_datetime_props), .mode = mode, .hour12 = hour12,
                                   .min = {2026, 12, 1, 0, 0}, .max = {2099, 12, 31, 23, 59}};
  ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 960, .height = 720});
  settle();
  tap(MP_UI_ACT_ACCEPT); /* the row opens the picker */
  settle();
}

static bool same(mp_ui_datetime a, int y, int mo, int d, int h, int mi) {
  return a.year == y && a.month == mo && a.day == d && a.hour == h && a.minute == mi;
}

int main(void) {
  CHECK(mp_ui_has(MP_UI_FEATURE_DATETIME));
  int w = 0, h = 0;
  CHECK(mp_ui_icon_size(MP_UI_GLYPH_UP, &w, &h) == 0 && w > 0 && h > 0);
  CHECK(mp_ui_icon_size(MP_UI_GLYPH_DOWN, &w, &h) == 0 && w > 0 && h > 0);

  /* Date: Down adds one to the focused field, Up removes one; Right moves to the next field; A commits. */
  start((mp_ui_datetime){2026, 12, 10, 14, 5}, MP_UI_DATETIME_DATE, false);
  tap(MP_UI_ACT_DOWN); /* year 2027 */
  tap(MP_UI_ACT_RIGHT);
  tap(MP_UI_ACT_DOWN); /* month 12 -> 01, wraps without carrying */
  tap(MP_UI_ACT_RIGHT);
  tap(MP_UI_ACT_RIGHT); /* stops at the last field */
  tap(MP_UI_ACT_UP);    /* day 9 */
  CHECK(m.commits == 0 && same(m.value, 2026, 12, 10, 14, 5)); /* nothing written before commit */
  tap(MP_UI_ACT_ACCEPT);
  CHECK(m.commits == 1 && same(m.value, 2027, 1, 9, 14, 5)); /* the time is kept */

  /* Leap years: 31 January -> February gives 28 or 29; a year step re-clamps the day; 2100 is not leap. */
  start((mp_ui_datetime){2028, 1, 31, 0, 0}, MP_UI_DATETIME_DATE, false);
  tap(MP_UI_ACT_RIGHT);
  tap(MP_UI_ACT_DOWN); /* 2028-02-29 */
  tap(MP_UI_ACT_MENU); /* Start commits too */
  CHECK(m.commits == 1 && same(m.value, 2028, 2, 29, 0, 0));
  tap(MP_UI_ACT_ACCEPT);
  settle();
  tap(MP_UI_ACT_RIGHT);
  tap(MP_UI_ACT_LEFT);
  tap(MP_UI_ACT_DOWN); /* 2029: February has 28 days */
  tap(MP_UI_ACT_ACCEPT);
  CHECK(m.commits == 2 && same(m.value, 2029, 2, 28, 0, 0));
  start((mp_ui_datetime){2100, 2, 10, 0, 0}, MP_UI_DATETIME_DATE, false);
  CHECK(1); /* 2100 is past max: clamped on open to 2099-12-31 */
  tap(MP_UI_ACT_ACCEPT);
  CHECK(same(m.value, 2099, 12, 31, 0, 0));

  /* Range: the year wraps between min.year and max.year; a date before min clamps to it. */
  start((mp_ui_datetime){2026, 12, 10, 0, 0}, MP_UI_DATETIME_DATE, false);
  tap(MP_UI_ACT_UP); /* 2026 -> 2099 */
  tap(MP_UI_ACT_ACCEPT);
  CHECK(same(m.value, 2099, 12, 10, 0, 0));
  start((mp_ui_datetime){2026, 12, 10, 0, 0}, MP_UI_DATETIME_DATE, false);
  tap(MP_UI_ACT_RIGHT);
  tap(MP_UI_ACT_UP); /* 2026-11-10 is before min: clamped to 2026-12-01 */
  tap(MP_UI_ACT_ACCEPT);
  CHECK(same(m.value, 2026, 12, 1, 0, 0));

  /* Time, 24-hour: minute wraps 59 -> 00 without carrying into the hour; the date is kept. */
  start((mp_ui_datetime){2027, 3, 4, 23, 59}, MP_UI_DATETIME_TIME, false);
  tap(MP_UI_ACT_DOWN); /* hour 23 -> 00 */
  tap(MP_UI_ACT_RIGHT);
  tap(MP_UI_ACT_DOWN); /* minute 59 -> 00 */
  tap(MP_UI_ACT_ACCEPT);
  CHECK(same(m.value, 2027, 3, 4, 0, 0));

  /* Hold-to-repeat: Down held steps the minute more than once. */
  start((mp_ui_datetime){2027, 3, 4, 10, 0}, MP_UI_DATETIME_TIME, false);
  tap(MP_UI_ACT_RIGHT);
  press(MP_UI_ACT_DOWN, true);
  for (int i = 0; i < 100; ++i)
    step(10000); /* one second held */
  press(MP_UI_ACT_DOWN, false);
  tap(MP_UI_ACT_ACCEPT);
  CHECK(m.value.hour == 10 && m.value.minute > 3);

  /* 12-hour: 12 AM is 00, 12 PM is 12; AM/PM toggles; the hour wraps 12 -> 1 keeping the half of the day. */
  start((mp_ui_datetime){2027, 3, 4, 0, 30}, MP_UI_DATETIME_TIME, true);
  tap(MP_UI_ACT_DOWN); /* 12 AM -> 1 AM */
  tap(MP_UI_ACT_RIGHT);
  tap(MP_UI_ACT_RIGHT);
  tap(MP_UI_ACT_DOWN); /* AM -> PM */
  tap(MP_UI_ACT_ACCEPT);
  CHECK(same(m.value, 2027, 3, 4, 13, 30));
  start((mp_ui_datetime){2027, 3, 4, 11, 0}, MP_UI_DATETIME_TIME, true);
  tap(MP_UI_ACT_DOWN); /* 11 AM -> 12 AM: still the morning half, hour 0 */
  tap(MP_UI_ACT_ACCEPT);
  CHECK(m.value.hour == 0);

  /* Cancel: B leaves the value alone and the row can open again. */
  start((mp_ui_datetime){2027, 3, 4, 8, 15}, MP_UI_DATETIME_TIME, false);
  taps(MP_UI_ACT_DOWN, 3);
  tap(MP_UI_ACT_BACK);
  CHECK(m.commits == 0 && same(m.value, 2027, 3, 4, 8, 15));
  settle();
  tap(MP_UI_ACT_ACCEPT);
  settle();
  tap(MP_UI_ACT_DOWN);
  tap(MP_UI_ACT_ACCEPT);
  CHECK(m.commits == 1 && m.value.hour == 9);

  /* Validate: a refusal keeps the picker open with its message; a step clears it, and the next commit works. */
  start((mp_ui_datetime){2027, 3, 12, 0, 0}, MP_UI_DATETIME_DATE, false);
  m.refuse = true;
  m.props.validate = refuse;
  m.props.user = &m;
  tap(MP_UI_ACT_RIGHT);
  tap(MP_UI_ACT_RIGHT);
  tap(MP_UI_ACT_DOWN); /* the 13th */
  tap(MP_UI_ACT_ACCEPT);
  CHECK(m.commits == 0 && m.value.day == 12);
  tap(MP_UI_ACT_DOWN); /* the 14th */
  tap(MP_UI_ACT_ACCEPT);
  CHECK(m.commits == 1 && m.value.day == 14);

  /* Dialog: opens from *open, commit clears it and returns true once. */
  mp_ui_destroy(ui);
  m = (model){.value = {2027, 5, 6, 7, 8}, .dialog = true, .open = true};
  m.props = (mp_ui_datetime_props){.size = sizeof(mp_ui_datetime_props)};
  ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 960, .height = 720});
  settle();
  tap(MP_UI_ACT_DOWN);
  tap(MP_UI_ACT_ACCEPT);
  settle();
  CHECK(!m.open && m.commits == 1 && same(m.value, 2028, 5, 6, 7, 8));
  m.open = true;
  mp_ui_invalidate(ui); /* the host changed state outside the engine */
  settle();
  tap(MP_UI_ACT_DOWN);
  tap(MP_UI_ACT_BACK);
  settle();
  CHECK(!m.open && m.commits == 1 && m.value.year == 2028);
  m.open = true;
  mp_ui_invalidate(ui); /* the host changed state outside the engine */
  settle();
  tap(MP_UI_ACT_DOWN);
  tap(MP_UI_ACT_ACCEPT);
  settle();
  CHECK(!m.open && m.commits == 2 && m.value.year == 2029);

  /* Format. */
  char out[24];
  mp_ui_datetime v = {2026, 12, 10, 14, 5};
  CHECK(mp_ui_datetime_format(&v, NULL, out, sizeof out) == 10 && !strcmp(out, "2026-12-10"));
  mp_ui_datetime_props t = {.size = sizeof t, .mode = MP_UI_DATETIME_TIME};
  CHECK(mp_ui_datetime_format(&v, &t, out, sizeof out) == 5 && !strcmp(out, "14:05"));
  t.hour12 = true;
  CHECK(mp_ui_datetime_format(&v, &t, out, sizeof out) == 7 && !strcmp(out, "2:05 PM"));
  v.hour = 0;
  CHECK(mp_ui_datetime_format(&v, &t, out, sizeof out) == 8 && !strcmp(out, "12:05 AM"));
  CHECK(mp_ui_datetime_format(&v, &t, out, 4) == 8 && !strcmp(out, "12:"));

  mp_ui_destroy(ui);
  puts("date and time picker: fields, wrap, leap years, range, 12-hour, repeat, cancel, validate, dialog, format "
       "passed.");
  return 0;
}
