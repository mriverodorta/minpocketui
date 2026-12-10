/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* The example settings screen, separate from any host: declare it with
 * mp_ui_step(ui, settings_declare, &model, now_us). Synthetic data only. */
#ifndef MP_UI_EXAMPLE_SETTINGS_SCREEN_H
#define MP_UI_EXAMPLE_SETTINGS_SCREEN_H

#include <minpocket/ui/ui.h>

enum { SETTINGS_WIDTH = 960, SETTINGS_HEIGHT = 720 };

typedef struct settings_model {
  unsigned category;
  int brightness;   /* 5..100 % */
  int refresh_hz;   /* 60 or 120 */
  int screen_off_s; /* 0 = never */
  bool dim_first;
  char display_name[32]; /* edited with a TextField */
  bool auto_time;        /* System: set the time automatically */
  bool clock_24h;
  mp_ui_datetime now;    /* System: edited with the date and time pickers (2.4.0) */
  bool updating;         /* System: the progress view of a pretend update (2.5.0) */
  int update_percent;
  bool confirm_reset;
  bool quit; /* BACK on the rail */
} settings_model;

void settings_init(settings_model *model);
void settings_declare(mp_ui *ui, void *model);
/* Moves the pretend update on by one percent while it runs (call it about 30 times a second). */
void settings_tick(mp_ui *ui, settings_model *model);

#endif
