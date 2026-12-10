/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* mp-ui-settings: the example settings screen in a desktop window, or
 * driven by a list of actions and written to a PPM file with --headless.
 *
 *   mp-ui-settings [--scale N] [--frames N] [--reduced-motion]
 *   mp-ui-settings --headless OUT.ppm [--actions down,accept,right,...] [--orientation 0|90|180|270]
 *
 * Keys: arrows, Enter (accept), Backspace/Escape (back), I (info),
 * X (secondary), M (menu). The window closes when BACK leaves the screen. */
#include "screen.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/canvas.h"
#ifdef MP_UI_HAVE_SDL
#include <SDL.h>
#endif

static const struct {
  const char *name;
  mp_ui_action action;
} action_names[] = {{"up", MP_UI_ACT_UP},         {"down", MP_UI_ACT_DOWN},       {"left", MP_UI_ACT_LEFT},
                    {"right", MP_UI_ACT_RIGHT},   {"accept", MP_UI_ACT_ACCEPT},   {"back", MP_UI_ACT_BACK},
                    {"info", MP_UI_ACT_INFO},     {"secondary", MP_UI_ACT_SECONDARY}, {"menu", MP_UI_ACT_MENU},
                    {"select", MP_UI_ACT_SELECT}, {"l2", MP_UI_ACT_L2},           {"r2", MP_UI_ACT_R2},
                    {"l1", MP_UI_ACT_PAGE_PREV},  {"r1", MP_UI_ACT_PAGE_NEXT}};

static mp_ui_action parse_action(const char *name, size_t len) {
  for (size_t i = 0; i < sizeof(action_names) / sizeof(action_names[0]); ++i)
    if (strlen(action_names[i].name) == len && !strncmp(action_names[i].name, name, len))
      return action_names[i].action;
  return MP_UI_ACT_NONE;
}

/* Feeds each action as a press and release, letting motion settle between them. */
static int run_headless(mp_ui *ui, settings_model *m, const char *actions, const char *out, int degrees) {
  uint64_t now = 0;
  mp_ui_step(ui, settings_declare, m, now);
  for (const char *p = actions; p && *p;) {
    size_t len = strcspn(p, ",");
    mp_ui_action action = parse_action(p, len);
    if (action == MP_UI_ACT_NONE) {
      fprintf(stderr, "mp-ui-settings: unknown action '%.*s'\n", (int)len, p);
      return 2;
    }
    now += 500000;
    mp_ui_input(ui, action, true, now);
    mp_ui_input(ui, action, false, now);
    mp_ui_step(ui, settings_declare, m, now);
    p += len + (p[len] == ',');
  }
  for (int i = 0; i < 62; ++i) /* a pretend update, when one was started, stands at 62 % in the picture */
    settings_tick(ui, m);
  now += 1000000;
  mp_ui_step(ui, settings_declare, m, now);
  /* The PPM shows the buffer as stored: rotated when an orientation is given. */
  uint32_t orientation = (uint32_t)(degrees / 90);
  bool turned = orientation == MP_UI_ORIENT_90 || orientation == MP_UI_ORIENT_270;
  int bw = turned ? SETTINGS_HEIGHT : SETTINGS_WIDTH, bh = turned ? SETTINGS_WIDTH : SETTINGS_HEIGHT;
  mp_ui__canvas canvas;
  if (mp_ui_last_error(ui) != 0 || mp_ui__canvas_init(&canvas, bw, bh) != 0)
    return 1;
  mp_ui_target target = {.size = sizeof(mp_ui_target), .pixels = canvas.pixels, .width = bw, .height = bh,
                         .age = 0, .orientation = orientation};
  int status = mp_ui_render(ui, &target, NULL, 0) == 1 ? mp_ui__ppm_write(&canvas, out) : -1;
  mp_ui__canvas_free(&canvas);
  return status == 0 ? 0 : 1;
}

#ifdef MP_UI_HAVE_SDL
static mp_ui_action key_action(SDL_Keycode key) {
  switch (key) {
  case SDLK_UP: return MP_UI_ACT_UP;
  case SDLK_DOWN: return MP_UI_ACT_DOWN;
  case SDLK_LEFT: return MP_UI_ACT_LEFT;
  case SDLK_RIGHT: return MP_UI_ACT_RIGHT;
  case SDLK_RETURN: return MP_UI_ACT_ACCEPT;
  case SDLK_BACKSPACE:
  case SDLK_ESCAPE: return MP_UI_ACT_BACK;
  case SDLK_i: return MP_UI_ACT_INFO;
  case SDLK_x: return MP_UI_ACT_SECONDARY;
  case SDLK_m: return MP_UI_ACT_MENU;
  case SDLK_TAB: return MP_UI_ACT_SELECT;
  case SDLK_q: return MP_UI_ACT_PAGE_PREV;
  case SDLK_e: return MP_UI_ACT_PAGE_NEXT;
  case SDLK_1: return MP_UI_ACT_L2;
  case SDLK_SPACE: return MP_UI_ACT_R2;
  default: return MP_UI_ACT_NONE;
  }
}

/* Sleeps in SDL until input or the next frame mp_ui_step() asks for. */
static int run_window(mp_ui *ui, settings_model *m, int scale, int max_frames) {
  if (SDL_Init(SDL_INIT_VIDEO) != 0) {
    fprintf(stderr, "mp-ui-settings: SDL_Init failed: %s\n", SDL_GetError());
    return 1;
  }
  int status = 1;
  uint32_t *pixels = calloc((size_t)SETTINGS_WIDTH * SETTINGS_HEIGHT, sizeof(uint32_t));
  SDL_Window *window = SDL_CreateWindow("MinPocket UI settings", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                        SETTINGS_WIDTH * scale, SETTINGS_HEIGHT * scale, 0);
  SDL_Renderer *renderer = window ? SDL_CreateRenderer(window, -1, 0) : NULL;
  SDL_Texture *texture = renderer ? SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
                                                      SETTINGS_WIDTH, SETTINGS_HEIGHT)
                                  : NULL;
  if (!pixels || !texture) {
    fprintf(stderr, "mp-ui-settings: window setup failed: %s\n", SDL_GetError());
    goto out;
  }
  SDL_RenderSetLogicalSize(renderer, SETTINGS_WIDTH, SETTINGS_HEIGHT);
  mp_ui_target target = {.size = sizeof(mp_ui_target), .pixels = pixels, .width = SETTINGS_WIDTH,
                         .height = SETTINGS_HEIGHT, .stride = SETTINGS_WIDTH, .age = 0};
  for (int frame = 0; !m->quit && (max_frames <= 0 || frame < max_frames); ++frame) {
    uint64_t now = SDL_GetTicks64() * 1000u;
    int64_t wait = mp_ui_step(ui, settings_declare, m, now);
    if (mp_ui_render(ui, &target, NULL, 0) > 0) {
      SDL_UpdateTexture(texture, NULL, pixels, SETTINGS_WIDTH * (int)sizeof(uint32_t));
      SDL_RenderClear(renderer);
      SDL_RenderCopy(renderer, texture, NULL, NULL);
      SDL_RenderPresent(renderer);
    }
    target.age = 1;
    int timeout = wait == MP_UI_IDLE ? -1 : (int)((wait + 999) / 1000);
    if (m->updating && m->update_percent < 100 && (timeout < 0 || timeout > 33))
      timeout = 33;
    settings_tick(ui, m);
    if (max_frames > 0)
      timeout = 10;
    SDL_Event event;
    int got = timeout < 0 ? SDL_WaitEvent(&event) : SDL_WaitEventTimeout(&event, timeout);
    for (; got; got = SDL_PollEvent(&event)) {
      if (event.type == SDL_QUIT)
        m->quit = true;
      else if (event.type == SDL_WINDOWEVENT)
        target.age = 0;
      else if ((event.type == SDL_KEYDOWN && !event.key.repeat) || event.type == SDL_KEYUP) {
        mp_ui_action action = key_action(event.key.keysym.sym);
        if (action != MP_UI_ACT_NONE)
          mp_ui_input(ui, action, event.type == SDL_KEYDOWN, SDL_GetTicks64() * 1000u);
      }
    }
  }
  status = 0;
out:
  if (texture)
    SDL_DestroyTexture(texture);
  if (renderer)
    SDL_DestroyRenderer(renderer);
  if (window)
    SDL_DestroyWindow(window);
  free(pixels);
  SDL_Quit();
  return status;
}
#endif

int main(int argc, char **argv) {
  const char *headless = NULL, *actions = NULL;
  int scale = 1, frames = 0, degrees = 0;
  bool reduced = false;
  for (int i = 1; i < argc; ++i) {
    if (!strcmp(argv[i], "--headless") && i + 1 < argc)
      headless = argv[++i];
    else if (!strcmp(argv[i], "--actions") && i + 1 < argc)
      actions = argv[++i];
    else if (!strcmp(argv[i], "--scale") && i + 1 < argc)
      scale = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--frames") && i + 1 < argc)
      frames = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--orientation") && i + 1 < argc)
      degrees = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--reduced-motion"))
      reduced = true;
    else {
      fprintf(stderr,
              "usage: %s [--scale N] [--frames N] [--reduced-motion]\n"
              "       %s --headless OUT.ppm [--actions down,accept,...] [--orientation 0|90|180|270]\n",
              argv[0], argv[0]);
      return 2;
    }
  }
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = SETTINGS_WIDTH,
                                           .height = SETTINGS_HEIGHT});
  if (!ui)
    return 1;
  mp_ui_set_reduced_motion(ui, reduced);
  settings_model model;
  settings_init(&model);
  int status;
  if (headless) {
    status = degrees % 90 || degrees < 0 || degrees > 270 ? 2 : run_headless(ui, &model, actions, headless, degrees);
  } else {
#ifdef MP_UI_HAVE_SDL
    status = run_window(ui, &model, scale < 1 ? 1 : scale, frames);
#else
    (void)scale;
    (void)frames;
    fprintf(stderr, "mp-ui-settings: built without SDL; use --headless OUT.ppm\n");
    status = 1;
#endif
  }
  mp_ui_destroy(ui);
  return status;
}
