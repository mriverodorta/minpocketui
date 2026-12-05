/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#include "canvas.h"

#include <stdio.h>
#include <stdlib.h>

int mp_ui__ppm_write(const mp_ui__canvas *canvas, const char *path) {
  FILE *file = fopen(path, "wb");
  if (!file)
    return -1;
  int ok = fprintf(file, "P6\n%d %d\n255\n", canvas->width, canvas->height) > 0;
  for (int y = 0; ok && y < canvas->height; ++y) {
    for (int x = 0; ok && x < canvas->width; ++x) {
      uint32_t p = canvas->pixels[(size_t)y * (size_t)canvas->stride + (size_t)x];
      unsigned char rgb[3] = {(unsigned char)(p >> 16), (unsigned char)(p >> 8), (unsigned char)p};
      ok = fwrite(rgb, 1, 3, file) == 3;
    }
  }
  return (fclose(file) == 0 && ok) ? 0 : -1;
}

int mp_ui__ppm_read(mp_ui__canvas *canvas, const char *path) {
  FILE *file = fopen(path, "rb");
  int width = 0, height = 0, max = 0;
  if (!file)
    return -1;
  if (fscanf(file, "P6 %d %d %d", &width, &height, &max) != 3 || max != 255 || fgetc(file) == EOF ||
      mp_ui__canvas_init(canvas, width, height) != 0) {
    fclose(file);
    return -1;
  }
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      unsigned char rgb[3];
      if (fread(rgb, 1, 3, file) != 3) {
        fclose(file);
        mp_ui__canvas_free(canvas);
        return -1;
      }
      canvas->pixels[(size_t)y * (size_t)width + (size_t)x] =
          0xff000000u | ((uint32_t)rgb[0] << 16) | ((uint32_t)rgb[1] << 8) | rgb[2];
    }
  }
  fclose(file);
  return 0;
}
