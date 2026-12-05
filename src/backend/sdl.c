/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#include "sdl.h"

#include <SDL.h>
#include <stdio.h>

int mp_ui__sdl_show(const mp_ui__canvas *canvas, const char *title, int scale, int max_frames) {
  int result = -1;
  SDL_Window *window = NULL;
  SDL_Renderer *renderer = NULL;
  SDL_Texture *texture = NULL;
  if (scale < 1)
    scale = 1;
  if (SDL_Init(SDL_INIT_VIDEO) != 0) {
    fprintf(stderr, "mp-ui: SDL_Init failed: %s\n", SDL_GetError());
    return -1;
  }
  window = SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, canvas->width * scale,
                            canvas->height * scale, 0);
  if (window)
    renderer = SDL_CreateRenderer(window, -1, 0);
  if (renderer) {
    SDL_RenderSetLogicalSize(renderer, canvas->width, canvas->height);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
    texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, canvas->width,
                                canvas->height);
  }
  if (!texture) {
    fprintf(stderr, "mp-ui: SDL window setup failed: %s\n", SDL_GetError());
    goto out;
  }
  SDL_UpdateTexture(texture, NULL, canvas->pixels, canvas->stride * (int)sizeof(uint32_t));
  for (int frame = 0, running = 1, dirty = 1; running && (max_frames <= 0 || frame < max_frames); ++frame) {
    SDL_Event event;
    if (dirty) {
      SDL_RenderClear(renderer);
      SDL_RenderCopy(renderer, texture, NULL, NULL);
      SDL_RenderPresent(renderer);
      dirty = 0;
    }
    /* Idle: block until something happens (bounded only in smoke tests). */
    int got = max_frames > 0 ? SDL_WaitEventTimeout(&event, 10) : SDL_WaitEvent(&event);
    while (got) {
      if (event.type == SDL_QUIT || (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE))
        running = 0;
      else if (event.type == SDL_WINDOWEVENT)
        dirty = 1;
      got = SDL_PollEvent(&event);
    }
  }
  result = 0;
out:
  if (texture)
    SDL_DestroyTexture(texture);
  if (renderer)
    SDL_DestroyRenderer(renderer);
  if (window)
    SDL_DestroyWindow(window);
  SDL_Quit();
  return result;
}
