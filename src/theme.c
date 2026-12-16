/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#include "internal.h"

#include <errno.h>
#include <string.h>

/* Public enums start at 1 (0 = unset); the generated tables start at 0. */
_Static_assert(MP_UI_C_COUNT_ - 1 == MP_UI__COLOR_COUNT, "colour roles out of sync with tokens.json");
_Static_assert(MP_UI_SP_COUNT_ - 1 == MP_UI__SPACE_COUNT, "space steps out of sync with tokens.json");
_Static_assert(MP_UI_T_COUNT_ - 1 == MP_UI__TYPE_COUNT, "type steps out of sync with tokens.json");
_Static_assert(MP_UI_R_COUNT_ - 1 == MP_UI__RADIUS_COUNT, "radius steps out of sync with tokens.json");
_Static_assert(MP_UI_B_COUNT_ - 1 == MP_UI__BORDER_COUNT, "border steps out of sync with tokens.json");
_Static_assert(MP_UI_SZ_COUNT_ - 1 == MP_UI__SIZE_COUNT, "sizes out of sync with tokens.json");
_Static_assert(MP_UI_DUR_COUNT_ - 1 == MP_UI__DURATION_COUNT, "durations out of sync with tokens.json");
_Static_assert(MP_UI_SPRING_COUNT_ - 1 == MP_UI__SPRING_COUNT, "springs out of sync with tokens.json");

static mp_ui_theme default_theme;
static int default_ready;

const mp_ui_theme *mp_ui_theme_default(void) {
  /* Plain copies of constant tables: idempotent, so a race only repeats them. */
  if (!default_ready) {
    mp_ui_theme t;
    memset(&t, 0, sizeof(t));
    memcpy(t.color, mp_ui__default_color, sizeof(t.color));
    memcpy(t.space, mp_ui__default_space, sizeof(t.space));
    memcpy(t.radius, mp_ui__default_radius, sizeof(t.radius));
    memcpy(t.type_scale, mp_ui__default_type_scale, sizeof(t.type_scale));
    memcpy(t.border, mp_ui__default_border, sizeof(t.border));
    memcpy(t.duration_ms, mp_ui__default_duration_ms, sizeof(t.duration_ms));
    memcpy(t.size, mp_ui__default_size, sizeof(t.size));
    memcpy(t.spring_ms, mp_ui__default_spring_duration_ms, sizeof(t.spring_ms));
    memcpy(t.spring_bounce, mp_ui__default_spring_bounce_permille, sizeof(t.spring_bounce));
    t.is_default = true;
    default_theme = t;
    default_ready = 1;
  }
  return &default_theme;
}

mp_ui_theme *mp_ui_theme_load(const char *path, int *error) {
  (void)path;
  if (error)
    *error = ENOSYS;
  return NULL;
}

void mp_ui_theme_free(mp_ui_theme *theme) {
  if (theme && !theme->is_default) {
    /* Nothing can be loaded yet; loaded themes will be freed here. */
  }
}

#define LOOKUP(table, count, token) ((token) >= 1 && (unsigned)(token) <= (count) ? (table)[(token)-1] : 0)

uint32_t mp_ui_theme_color(const mp_ui_theme *theme, mp_ui_color role) {
  return theme ? LOOKUP(theme->color, MP_UI__COLOR_COUNT, role) : 0;
}
int mp_ui_theme_space(const mp_ui_theme *theme, mp_ui_space step) {
  return theme ? LOOKUP(theme->space, MP_UI__SPACE_COUNT, step) : 0;
}
int mp_ui_theme_size(const mp_ui_theme *theme, mp_ui_size size) {
  return theme ? LOOKUP(theme->size, MP_UI__SIZE_COUNT, size) : 0;
}
int mp_ui_theme_type_scale(const mp_ui_theme *theme, mp_ui_type type) {
  return theme ? LOOKUP(theme->type_scale, MP_UI__TYPE_COUNT, type) : 0;
}
int mp_ui_theme_duration_ms(const mp_ui_theme *theme, mp_ui_duration duration) {
  return theme ? LOOKUP(theme->duration_ms, MP_UI__DURATION_COUNT, duration) : 0;
}

int mp_ui_theme_spring(const mp_ui_theme *theme, mp_ui_spring spring, int *duration_ms, int *bounce_permille) {
  if (!theme || (int)spring < 1 || (int)spring > (int)MP_UI__SPRING_COUNT)
    return -1;
  if (duration_ms)
    *duration_ms = theme->spring_ms[spring - 1];
  if (bounce_permille)
    *bounce_permille = theme->spring_bounce[spring - 1];
  return 0;
}

int mp_ui__space_px(const mp_ui *ui, uint8_t token) {
  return LOOKUP(ui->theme->space, MP_UI__SPACE_COUNT, token) * ui->scale;
}
int mp_ui__size_px(const mp_ui *ui, uint8_t token) {
  return LOOKUP(ui->theme->size, MP_UI__SIZE_COUNT, token) * ui->scale;
}
int mp_ui__border_px(const mp_ui *ui, uint8_t token) {
  return LOOKUP(ui->theme->border, MP_UI__BORDER_COUNT, token) * ui->scale;
}
int mp_ui__radius_px(const mp_ui *ui, uint8_t token) {
  int r = LOOKUP(ui->theme->radius, MP_UI__RADIUS_COUNT, token);
  return r >= 0xffff ? 0xffff : r * ui->scale;
}
int mp_ui__type_scale(const mp_ui *ui, uint8_t token) {
  int s = LOOKUP(ui->theme->type_scale, MP_UI__TYPE_COUNT, token ? token : MP_UI_T_MD);
  return (s ? s : 1) * ui->scale;
}
uint32_t mp_ui__color(const mp_ui *ui, uint8_t token) { return LOOKUP(ui->theme->color, MP_UI__COLOR_COUNT, token); }
uint32_t mp_ui_role_color(const mp_ui *ui, mp_ui_color role) { return ui ? mp_ui__color(ui, (uint8_t)role) | 0xff000000u : 0; }
