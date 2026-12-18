/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* mp-ui-charging: a charging screen built from the BatteryMeter (2.14.0), the tray's battery art at four times its
 * 48 px. While charging the bars step up from the current level; when the battery is too low the meter blinks in the
 * danger colour. The host owns that timing, as the OS does for the tray. Writes one PPM per frame to the directory
 * given (default "."): charging-0.ppm to charging-3.ppm, low-on.ppm and low-off.ppm. */
#include <minpocket/ui/ui.h>

#include <stdio.h>

enum { WIDTH = 960, HEIGHT = 720 };

typedef struct model {
  mp_ui_battery_meter_props meter; /* painted at render: kept here until the next declaration */
  const char *title, *status;
} model;

static void declare(mp_ui *ui, void *user) {
  model *m = user;
  MP_UI_COL(ui, "page", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .align = MP_UI_ALIGN_CENTER,
            .justify = MP_UI_ALIGN_CENTER, .gap = MP_UI_SP_4) {
    mp_ui_battery_meter(ui, "battery", &m->meter);
    mp_ui_text(ui, "title", m->title, &(mp_ui_style){.type = MP_UI_T_LG, .lines = 1});
    mp_ui_text(ui, "status", m->status, &(mp_ui_style){.type = MP_UI_T_SM, .fg = MP_UI_C_FG_MUTED, .lines = 1});
  }
}

static uint32_t pixels[WIDTH * HEIGHT];

static int frame(mp_ui *ui, model *m, uint64_t now_us, const char *dir, const char *name) {
  mp_ui_step(ui, declare, m, now_us);
  mp_ui_target target = {.size = sizeof target, .pixels = pixels, .width = WIDTH, .height = HEIGHT, .stride = WIDTH};
  if (mp_ui_render(ui, &target, NULL, 0) < 0)
    return 1;
  char path[512];
  snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
  FILE *f = fopen(path, "wb");
  if (!f)
    return 1;
  fprintf(f, "P6\n%d %d\n255\n", WIDTH, HEIGHT);
  for (int i = 0; i < WIDTH * HEIGHT; ++i) {
    unsigned char rgb[3] = {(unsigned char)(pixels[i] >> 16), (unsigned char)(pixels[i] >> 8), (unsigned char)pixels[i]};
    fwrite(rgb, 1, 3, f);
  }
  return fclose(f) != 0;
}

int main(int argc, char **argv) {
  const char *dir = argc > 1 ? argv[1] : ".";
  if (!mp_ui_has(MP_UI_FEATURE_BATTERY_METER)) {
    fputs("mp-ui-charging: this libminpocket-ui has no BatteryMeter (2.14.0 or later)\n", stderr);
    return 1;
  }
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = WIDTH, .height = HEIGHT});
  if (!ui)
    return 1;
  model m = {.title = "Charging", .status = "3.45 V - charging"};
  uint64_t now = 1000000;
  int failed = 0;
  char name[32];
  for (uint8_t level = 0; level < 4; ++level) { /* the charging steps */
    m.meter = (mp_ui_battery_meter_props){.size = sizeof m.meter, .level = level, .scale = 4};
    snprintf(name, sizeof name, "charging-%u", (unsigned)level);
    failed |= frame(ui, &m, now += 450000, dir, name);
  }
  m.title = "Battery too low to start";
  m.status = "3.31 V - plug in the charger";
  m.meter = (mp_ui_battery_meter_props){.size = sizeof m.meter, .level = 1, .state = MP_UI_STATUS_METER_ALERT,
                                        .scale = 4};
  failed |= frame(ui, &m, now += 600000, dir, "low-on");
  m.meter.state = MP_UI_STATUS_METER_BLANK; /* the off half of the blink keeps the meter's place */
  failed |= frame(ui, &m, now += 600000, dir, "low-off");
  mp_ui_destroy(ui);
  return failed;
}
