/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* mp-ui-markup-preview: previews a theme's screens (docs/MARKUP.md) without the OS. It loads a document compiled by
 * tools/mp-ui-markup.py and declares it with placeholder content: every text binding shows its own name (an item's
 * with its index), every collection has COUNT items, images are grey tiles and the theme's colour roles come from
 * the engine theme. The host side of a real app is the same set of callbacks with real content.
 *
 *   mp-ui-markup-preview THEME.mpl --headless OUT.ppm [--screen NAME] [--count N] [--actions right,accept,back,...]
 *
 * It feeds the actions, writes the last frame to OUT.ppm and prints the shown screen and the last host action. */
#include <minpocket/ui/ui.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/canvas.h"

enum { WIDTH = 960, HEIGHT = 720 };

typedef struct preview {
  mp_ui_markup *markup;
  unsigned count;
  struct {
    char source[64];
    unsigned index;
  } selected[16];
  char text[32][96];
  unsigned next_text;
  char action[96];
} preview;

static uint32_t tile_pixels[64 * 48];
static const mp_ui_image tile = {sizeof(mp_ui_image), tile_pixels, 64, 48, 64, 1, 1};

static unsigned *selected_of(preview *p, const char *source) {
  for (unsigned i = 0; i < 16; ++i) {
    if (!strcmp(p->selected[i].source, source))
      return &p->selected[i].index;
    if (!p->selected[i].source[0]) {
      snprintf(p->selected[i].source, sizeof p->selected[i].source, "%s", source);
      return &p->selected[i].index;
    }
  }
  return NULL;
}

/* Bindings ending in image, background, art, logo or brand are pictures; visible/opacity bindings are true or opaque;
 * the rest are texts showing their name. */
static bool value(void *user, const char *binding, const char *source, unsigned index, mp_ui_markup_value *out) {
  preview *p = user;
  size_t n = strlen(binding);
  static const char *const pictures[] = {"image", "background", "art", "logo", "brand", "brandExpanded"};
  for (size_t i = 0; i < sizeof pictures / sizeof *pictures; ++i) {
    size_t k = strlen(pictures[i]);
    if (n >= k && !strcmp(binding + n - k, pictures[i])) {
      out->image = &tile;
      out->picture = 1;
      return true;
    }
  }
  if (!strcmp(binding, "item")) {
    out->action = "item.open";
    return true;
  }
  out->number = strstr(binding, "opacity") ? 255 : 1;
  char *text = p->text[p->next_text++ % 32];
  if (source)
    snprintf(text, sizeof p->text[0], "%s %u", binding, index);
  else
    snprintf(text, sizeof p->text[0], "%s", binding);
  out->text = text;
  return true;
}

static unsigned count(void *user, const char *source) {
  (void)source;
  return ((preview *)user)->count;
}

static unsigned selection(void *user, const char *source) {
  unsigned *s = selected_of(user, source);
  return s ? *s : 0;
}

static void select_item(void *user, const char *source, unsigned index) {
  unsigned *s = selected_of(user, source);
  if (s)
    *s = index;
}

static void action(void *user, const char *name, const char *source, unsigned index) {
  preview *p = user;
  if (source)
    snprintf(p->action, sizeof p->action, "%s %s %u", name, source, index);
  else
    snprintf(p->action, sizeof p->action, "%s", name);
}

static void declare(mp_ui *ui, void *user) {
  preview *p = user;
  mp_ui_markup_bindings b = {.size = sizeof b,
                             .user = p,
                             .value = value,
                             .count = count,
                             .selection = selection,
                             .select = select_item,
                             .action = action};
  mp_ui_markup_declare(ui, p->markup, &b);
}

static mp_ui_action parse_action(const char *name, size_t len) {
  static const struct {
    const char *name;
    mp_ui_action action;
  } names[] = {{"up", MP_UI_ACT_UP},     {"down", MP_UI_ACT_DOWN},     {"left", MP_UI_ACT_LEFT},
               {"right", MP_UI_ACT_RIGHT}, {"accept", MP_UI_ACT_ACCEPT}, {"back", MP_UI_ACT_BACK}};
  for (size_t i = 0; i < sizeof names / sizeof *names; ++i)
    if (strlen(names[i].name) == len && !strncmp(names[i].name, name, len))
      return names[i].action;
  return MP_UI_ACT_NONE;
}

int main(int argc, char **argv) {
  const char *out = NULL, *actions = NULL, *screen = NULL;
  preview p = {.count = 8};
  if (argc < 2) {
    fprintf(stderr, "usage: %s THEME.mpl --headless OUT.ppm [--screen NAME] [--count N] [--actions a,b,...]\n",
            argv[0]);
    return 2;
  }
  for (int i = 2; i < argc; ++i) {
    if (!strcmp(argv[i], "--headless") && i + 1 < argc)
      out = argv[++i];
    else if (!strcmp(argv[i], "--actions") && i + 1 < argc)
      actions = argv[++i];
    else if (!strcmp(argv[i], "--screen") && i + 1 < argc)
      screen = argv[++i];
    else if (!strcmp(argv[i], "--count") && i + 1 < argc)
      p.count = (unsigned)strtoul(argv[++i], NULL, 10);
    else
      return 2;
  }
  if (!out)
    return 2;
  static unsigned char data[MP_UI_MARKUP_MAX_BYTES + 1];
  FILE *f = fopen(argv[1], "rb");
  size_t bytes = f ? fread(data, 1, sizeof data, f) : 0;
  if (f)
    fclose(f);
  int error = 0;
  p.markup = mp_ui_markup_load(data, bytes, &error);
  if (!p.markup) {
    fprintf(stderr, "mp-ui-markup-preview: cannot load %s (error %d)\n", argv[1], error);
    return 1;
  }
  if (screen && mp_ui_markup_show(p.markup, screen)) {
    fprintf(stderr, "mp-ui-markup-preview: no screen '%s'\n", screen);
    return 2;
  }
  for (int i = 0; i < 64 * 48; ++i)
    /* mpui-lint: allow MPUI009 -- a grey stand-in for the tile art the markup binds: content, not UI */
    tile_pixels[i] = 0xff808890u;
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = WIDTH, .height = HEIGHT});
  if (!ui)
    return 1;
  uint64_t now = 0;
  mp_ui_step(ui, declare, &p, now);
  for (const char *a = actions; a && *a;) {
    size_t len = strcspn(a, ",");
    mp_ui_action act = parse_action(a, len);
    if (act == MP_UI_ACT_NONE) {
      fprintf(stderr, "mp-ui-markup-preview: unknown action '%.*s'\n", (int)len, a);
      return 2;
    }
    now += 500000;
    mp_ui_input(ui, act, true, now);
    mp_ui_input(ui, act, false, now);
    mp_ui_step(ui, declare, &p, now);
    a += len + (a[len] == ',');
  }
  /* settle motion and the focus of a newly shown screen */
  for (int i = 0; i < 400; ++i) {
    int64_t due = mp_ui_step(ui, declare, &p, now);
    if (due == MP_UI_IDLE)
      break;
    now += (uint64_t)(due > 0 ? due : 1);
  }
  mp_ui__canvas canvas;
  int status = 1;
  if (!mp_ui_last_error(ui) && !mp_ui__canvas_init(&canvas, WIDTH, HEIGHT)) {
    mp_ui_target target = {.size = sizeof(mp_ui_target), .pixels = canvas.pixels, .width = WIDTH, .height = HEIGHT};
    status = mp_ui_render(ui, &target, NULL, 0) == 1 && !mp_ui__ppm_write(&canvas, out) ? 0 : 1;
    mp_ui__canvas_free(&canvas);
  }
  printf("%s %s\n", mp_ui_markup_current_screen(p.markup), p.action[0] ? p.action : "-");
  mp_ui_destroy(ui);
  mp_ui_markup_free(p.markup);
  return status;
}
