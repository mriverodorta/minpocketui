/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* mp-ui-steps: a first-run style sequence with the 2.9.0 step dots (proposal 0015). A loading page shows busy dots
 * under its title; A starts, then four pages show step dots bottom left, left of the legend bar (B Back, A Next), and
 * a last page has no dots. The pages are placeholders; a real wizard puts its own content in the middle.
 *
 *   mp-ui-steps --headless OUT.ppm [--reduced-motion] [--actions accept,back,...]
 *
 * It writes the last frame to OUT.ppm and prints the page it ends on. */
#include <minpocket/ui/ui.h>

#include <stdio.h>
#include <string.h>

#include "core/canvas.h"

enum { WIDTH = 960, HEIGHT = 720 };

static const char *const pages[] = {"First-time setup", "Wi-Fi", "Date and time", "Updates", "Where to run",
                                    "You're all set"};
enum { PAGES = sizeof pages / sizeof *pages, STEPS = PAGES - 2 };

typedef struct model {
  unsigned page;
} model;

static void declare(mp_ui *ui, void *user) {
  model *m = user;
  bool loading = m->page == 0, steps = m->page > 0 && m->page < PAGES - 1;
  MP_UI_COL(ui, "screen", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .focus = MP_UI_FOCUSABLE) {
    if (m->page > 0)
      mp_ui_handles(ui, MP_UI_ACT_BACK, "Back");
    if (m->page < PAGES - 1)
      mp_ui_handles(ui, MP_UI_ACT_ACCEPT, loading ? "Start" : "Next");
    if (mp_ui_took(ui, MP_UI_ACT_ACCEPT) && m->page < PAGES - 1)
      m->page++, mp_ui_invalidate(ui);
    if (mp_ui_took(ui, MP_UI_ACT_BACK) && m->page > 0)
      m->page--, mp_ui_invalidate(ui);
    MP_UI_COL(ui, "middle", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .gap = MP_UI_SP_4, .align = MP_UI_ALIGN_CENTER,
              .justify = MP_UI_ALIGN_CENTER) {
      mp_ui_text(ui, "title", pages[m->page], &(mp_ui_style){.type = MP_UI_T_LG});
      if (loading)
        mp_ui_step_dots(ui, "busy",
                        &(mp_ui_step_dots_props){.size = sizeof(mp_ui_step_dots_props),
                                                 .mode = MP_UI_STEP_DOTS_BUSY});
    }
    /* The footer: the dots on the left, the legends on the right, on one line. */
    MP_UI_ROW(ui, "footer", .w = MP_UI_GROW(1), .px = MP_UI_SP_12, .pb = MP_UI_SP_8, .align = MP_UI_ALIGN_CENTER) {
      if (steps)
        mp_ui_step_dots(ui, "steps",
                        &(mp_ui_step_dots_props){.size = sizeof(mp_ui_step_dots_props), .count = STEPS,
                                                 .current = (uint8_t)(m->page - 1)});
      mp_ui_open(ui, "space", 0, &(mp_ui_style){.w = MP_UI_GROW(1)});
      mp_ui_close(ui);
      mp_ui_legend_bar(ui, "legend", NULL);
    }
  }
}

static mp_ui_action parse_action(const char *p, size_t len) {
  static const struct { const char *name; mp_ui_action action; } names[] = {
      {"accept", MP_UI_ACT_ACCEPT}, {"back", MP_UI_ACT_BACK}};
  for (size_t i = 0; i < sizeof names / sizeof *names; ++i)
    if (strlen(names[i].name) == len && !strncmp(p, names[i].name, len))
      return names[i].action;
  return MP_UI_ACT_NONE;
}

int main(int argc, char **argv) {
  const char *out = NULL, *actions_list = NULL;
  bool reduced = false;
  for (int i = 1; i < argc; ++i) {
    if (!strcmp(argv[i], "--headless") && i + 1 < argc)
      out = argv[++i];
    else if (!strcmp(argv[i], "--actions") && i + 1 < argc)
      actions_list = argv[++i];
    else if (!strcmp(argv[i], "--reduced-motion"))
      reduced = true;
    else
      return 2;
  }
  if (!out) {
    fprintf(stderr, "usage: %s --headless OUT.ppm [--reduced-motion] [--actions accept,back,...]\n", argv[0]);
    return 2;
  }
  static model m;
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = WIDTH, .height = HEIGHT});
  if (!ui)
    return 1;
  mp_ui_set_reduced_motion(ui, reduced);
  uint64_t now = 0;
  for (int k = 0; k < 4; ++k)
    mp_ui_step(ui, declare, &m, now += 100000);
  for (const char *p = actions_list; p && *p;) {
    size_t len = strcspn(p, ",");
    mp_ui_action action = parse_action(p, len);
    if (action == MP_UI_ACT_NONE) {
      fprintf(stderr, "mp-ui-steps: unknown action '%.*s'\n", (int)len, p);
      return 2;
    }
    now += 500000;
    mp_ui_input(ui, action, true, now);
    mp_ui_step(ui, declare, &m, now);
    mp_ui_input(ui, action, false, now += 1000);
    for (int k = 0; k < 4; ++k)
      mp_ui_step(ui, declare, &m, now += 100000);
    p += len + (p[len] == ',');
  }
  mp_ui_step(ui, declare, &m, now += 1000000);
  mp_ui__canvas canvas;
  int status = 1;
  if (!mp_ui_last_error(ui) && !mp_ui__canvas_init(&canvas, WIDTH, HEIGHT)) {
    mp_ui_target target = {.size = sizeof(mp_ui_target), .pixels = canvas.pixels, .width = WIDTH, .height = HEIGHT};
    status = mp_ui_render(ui, &target, NULL, 0) == 1 && !mp_ui__ppm_write(&canvas, out) ? 0 : 1;
    mp_ui__canvas_free(&canvas);
  }
  printf("page %u: %s\n", m.page, pages[m.page]);
  mp_ui_destroy(ui);
  return status;
}
