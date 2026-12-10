/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Settings components driven with actions through the public API: rail,
 * page, slider, select, switch, navigation rows and their dialogs. */
#include <minpocket/ui/ui.h>

#include <stdio.h>

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);                                         \
      return 1;                                                                                                        \
    }                                                                                                                  \
  } while (0)

typedef struct model {
  unsigned category;
  int brightness, rate;
  bool dim, confirm, reset_done;
  int opened;
  bool list;
  mp_ui_id rail, page, rows[4];
} model;

static const mp_ui_rail_item items[] = {{"Display", MP_UI_ICON_MONITOR, "Screen settings"},
                                        {"Sound", MP_UI_ICON_VOLUME, NULL}};
static const mp_ui_choice rates[] = {{"60 Hz", 60}, {"90 Hz", 90}, {"120 Hz", 120}};

static void declare(mp_ui *ui, void *user) {
  model *m = user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM) {
    MP_UI_ROW(ui, "main", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
      m->page = mp_ui_id_of(ui, "page", 0);
      m->rail = mp_ui_id_of(ui, "rail", 0);
      mp_ui_rail_with(ui, "rail", &m->category, items, 2, m->page, &(mp_ui_rail_props){.list = m->list});
      MP_UI_PAGE(ui, "page", m->rail, .title = "Display") {
        mp_ui_slider_row(ui, "brightness", "Brightness", &m->brightness, 0, 100, 10, NULL);
        m->rows[0] = mp_ui_id_of(ui, "brightness", 0);
        mp_ui_select_row(ui, "rate", "Refresh rate", &m->rate, rates, 3, NULL);
        m->rows[1] = mp_ui_id_of(ui, "rate", 0);
        mp_ui_switch_row(ui, "dim", "Dim", &m->dim, NULL);
        m->rows[2] = mp_ui_id_of(ui, "dim", 0);
        if (mp_ui_nav_row(ui, "reset", "Reset", NULL, NULL)) {
          m->opened++;
          m->confirm = true;
        }
        m->rows[3] = mp_ui_id_of(ui, "reset", 0);
        if (mp_ui_confirm_dialog(ui, "confirm", &m->confirm, "Reset?", "Restores the defaults.", "Reset"))
          m->reset_done = true;
      }
    }
    mp_ui_legend_bar(ui, "legend", NULL);
  }
}

static uint64_t now = 1000000;

static void press(mp_ui *ui, model *m, mp_ui_action action) {
  now += 200000; /* settle the motion between presses */
  mp_ui_input(ui, action, true, now);
  mp_ui_input(ui, action, false, now);
  mp_ui_step(ui, declare, m, now);
}

int main(void) {
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.width = 960, .height = 600});
  CHECK(ui);
  model m = {.brightness = 50, .rate = 60};
  mp_ui_step(ui, declare, &m, now);
  CHECK(mp_ui_last_error(ui) == 0);
  CHECK(mp_ui_has_focus(ui, m.rail, true)); /* starts on the selected category */

  CHECK(mp_ui_has(MP_UI_FEATURE_RAIL_LIST));
  m.list = true; /* the list layout keeps the same focus and selection behaviour */
  mp_ui_invalidate(ui);
  mp_ui_step(ui, declare, &m, now);
  press(ui, &m, MP_UI_ACT_DOWN); /* selection follows focus */
  CHECK(m.category == 1);
  press(ui, &m, MP_UI_ACT_UP);
  CHECK(m.category == 0);
  press(ui, &m, MP_UI_ACT_ACCEPT); /* Open: into the page */
  CHECK(mp_ui_has_focus(ui, m.rows[0], false));

  /* Slider: LEFT/RIGHT step; ACCEPT edits in a dialog applied with its second button. */
  press(ui, &m, MP_UI_ACT_RIGHT);
  CHECK(m.brightness == 60);
  press(ui, &m, MP_UI_ACT_ACCEPT);
  CHECK(!mp_ui_has_focus(ui, m.rows[0], false) && mp_ui_has_focus(ui, m.rows[0], true));
  press(ui, &m, MP_UI_ACT_RIGHT);
  press(ui, &m, MP_UI_ACT_RIGHT);
  CHECK(m.brightness == 60); /* not applied yet */
  press(ui, &m, MP_UI_ACT_DOWN); /* Cancel -> Apply */
  press(ui, &m, MP_UI_ACT_ACCEPT);
  CHECK(m.brightness == 80 && mp_ui_has_focus(ui, m.rows[0], false));
  press(ui, &m, MP_UI_ACT_ACCEPT);
  press(ui, &m, MP_UI_ACT_LEFT);
  press(ui, &m, MP_UI_ACT_BACK); /* cancelled */
  CHECK(m.brightness == 80 && mp_ui_has_focus(ui, m.rows[0], false));

  /* Select: LEFT/RIGHT cycle; ACCEPT opens the choices on the current value. */
  press(ui, &m, MP_UI_ACT_DOWN);
  CHECK(mp_ui_has_focus(ui, m.rows[1], false));
  press(ui, &m, MP_UI_ACT_LEFT);
  CHECK(m.rate == 120);
  press(ui, &m, MP_UI_ACT_ACCEPT);
  press(ui, &m, MP_UI_ACT_UP);
  press(ui, &m, MP_UI_ACT_ACCEPT);
  CHECK(m.rate == 90 && mp_ui_has_focus(ui, m.rows[1], false));

  /* Switch */
  press(ui, &m, MP_UI_ACT_DOWN);
  press(ui, &m, MP_UI_ACT_ACCEPT);
  CHECK(m.dim);
  press(ui, &m, MP_UI_ACT_LEFT);
  CHECK(!m.dim);
  press(ui, &m, MP_UI_ACT_RIGHT);
  CHECK(m.dim);

  /* Navigation row opening a confirmation: Cancel first, BACK cancels. */
  press(ui, &m, MP_UI_ACT_DOWN);
  press(ui, &m, MP_UI_ACT_ACCEPT);
  CHECK(m.opened == 1 && m.confirm);
  press(ui, &m, MP_UI_ACT_ACCEPT); /* on Cancel */
  CHECK(!m.confirm && !m.reset_done && mp_ui_has_focus(ui, m.rows[3], false));
  press(ui, &m, MP_UI_ACT_ACCEPT);
  press(ui, &m, MP_UI_ACT_RIGHT); /* Cancel -> Reset, by position */
  press(ui, &m, MP_UI_ACT_ACCEPT);
  CHECK(!m.confirm && m.reset_done);

  /* BACK from the page returns to the rail. */
  press(ui, &m, MP_UI_ACT_BACK);
  CHECK(mp_ui_has_focus(ui, m.rail, true));

  /* Rail info dialog: INFO opens it, any of BACK/ACCEPT/INFO closes it. */
  mp_ui_id item = mp_ui_focused(ui);
  press(ui, &m, MP_UI_ACT_INFO);
  CHECK(mp_ui_focused(ui) != item && mp_ui_has_focus(ui, m.rail, true));
  press(ui, &m, MP_UI_ACT_BACK);
  CHECK(mp_ui_focused(ui) == item && m.category == 0);
  CHECK(mp_ui_last_error(ui) == 0);
  mp_ui_destroy(ui);
  puts("components ok");
  return 0;
}
