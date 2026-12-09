/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* The template on a desktop, with no device: it steps the screen with simulated buttons, checks what happened and,
 * given a directory, writes each state as a PPM image. Only the public UI 2 API is used, so this file is also the
 * pattern for a host-side test of your own app. Run: mp-ui-app-template-preview [OUT_DIR] */
#include "view.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

enum { WIDTH = 960, HEIGHT = 720 };

typedef struct preview {
  mp_ui *ui;
  template_model model;
  uint32_t *pixels;
  uint64_t now_us;
  const char *dir;
} preview;

/* Steps until the screen settles (animations end), rendering every frame like a host would. */
static void settle(preview *p)
{
  mp_ui_target target = {.size = sizeof(mp_ui_target), .pixels = p->pixels, .width = WIDTH, .height = HEIGHT,
                         .age = 1};
  for (int frame = 0; frame < 200; ++frame) {
    int64_t wait = mp_ui_step(p->ui, template_declare, &p->model, p->now_us);
    mp_ui_render(p->ui, &target, NULL, 0);
    if (wait == MP_UI_IDLE)
      return;
    p->now_us += wait > 0 ? (uint64_t)wait : 1;
  }
}

/* A short press: down and up at once, as a tap on the device (a held direction would repeat). */
static void press(preview *p, mp_ui_action action)
{
  p->now_us += 200000;
  mp_ui_input(p->ui, action, true, p->now_us);
  mp_ui_input(p->ui, action, false, p->now_us);
  settle(p);
}

static int save(const preview *p, const char *name)
{
  if (!p->dir)
    return 0;
  char path[512];
  snprintf(path, sizeof(path), "%s/%s.ppm", p->dir, name);
  FILE *f = fopen(path, "wb");
  if (!f)
    return -1;
  fprintf(f, "P6\n%d %d\n255\n", WIDTH, HEIGHT);
  for (int i = 0; i < WIDTH * HEIGHT; ++i) {
    unsigned char rgb[3] = {(unsigned char)(p->pixels[i] >> 16), (unsigned char)(p->pixels[i] >> 8),
                            (unsigned char)p->pixels[i]};
    fwrite(rgb, 1, 3, f);
  }
  return fclose(f);
}

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      fprintf(stderr, "app-template: %s:%d: %s\n", __FILE__, __LINE__, #cond);                                       \
      return 1;                                                                                                        \
    }                                                                                                                  \
  } while (0)

int main(int argc, char **argv)
{
  preview p = {.dir = argc > 1 ? argv[1] : NULL, .now_us = 1000000};
  template_init(&p.model);
  p.pixels = calloc((size_t)WIDTH * HEIGHT, sizeof(uint32_t));
  p.ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = WIDTH, .height = HEIGHT});
  CHECK(p.pixels && p.ui);
  unsigned start = p.model.count;

  settle(&p);
  CHECK(mp_ui_last_error(p.ui) == 0);
  CHECK(save(&p, "1-list") == 0);

  press(&p, MP_UI_ACT_DOWN);
  CHECK(p.model.focused == 1);

  press(&p, MP_UI_ACT_ACCEPT); /* Open: the info dialog */
  CHECK(p.model.about_open);
  CHECK(save(&p, "2-about") == 0);
  press(&p, MP_UI_ACT_BACK); /* closes the dialog, not the app */
  CHECK(!p.model.about_open && !p.model.leave);

  press(&p, MP_UI_ACT_SECONDARY); /* Remove: the confirm dialog */
  CHECK(p.model.remove_open);
  CHECK(save(&p, "3-remove") == 0);
  press(&p, MP_UI_ACT_RIGHT); /* from Cancel to Remove */
  press(&p, MP_UI_ACT_ACCEPT);
  CHECK(!p.model.remove_open && p.model.count == start - 1);
  CHECK(save(&p, "4-removed") == 0);

  press(&p, MP_UI_ACT_BACK); /* Back on the screen leaves */
  CHECK(p.model.leave);
  CHECK(mp_ui_last_error(p.ui) == 0);

  mp_ui_destroy(p.ui);
  free(p.pixels);
  printf("app-template: list, Open dialog, Remove dialog and Back passed\n");
  return 0;
}
