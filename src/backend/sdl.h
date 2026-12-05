/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Internal SDL2 desktop backend (stub): presents a finished canvas in a
 * window. The real backend interface (damage, layers, input) comes with the
 * engine; this only proves the desktop path builds and runs. */
#ifndef MP_UI_INTERNAL_SDL_H
#define MP_UI_INTERNAL_SDL_H

#include "../core/canvas.h"

/* Opens a window of canvas size times scale and shows the canvas until the
 * window is closed or Escape is pressed. The loop sleeps in SDL_WaitEvent
 * while nothing happens. With max_frames > 0 it returns after that many loop
 * iterations (smoke tests). Returns 0 on success. */
int mp_ui__sdl_show(const mp_ui__canvas *canvas, const char *title, int scale, int max_frames);

#endif
