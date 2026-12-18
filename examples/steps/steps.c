/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* mp-ui-steps: a first-run sequence built from the 2.10.0 step page and choice cards (proposal 0017) with the 2.9.0
 * step dots (proposal 0015). A loading page shows busy dots under its title; A starts. Wi-Fi is a list whose
 * out-of-range network is disabled and skipped (2.10.0, proposal 0016); Date and time has settings rows whose Date and
 * Time rows are disabled while the time is set automatically, and a last row with the legend "Next"; Updates is a
 * centred page; Where to run has two choice cards, the second disabled; the last page has no step dots.
 *
 *   mp-ui-steps --headless OUT.ppm [--reduced-motion] [--actions accept,back,up,down,left,right,...]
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
  unsigned page, network, card;
  bool automatic;
} model;

static const char *const networks[] = {"Home", "Office (out of range)", "Cafe", "Library"};
static bool network_enabled(unsigned index, void *user) {
  (void)user;
  return index != 1;
}
static void network_row(mp_ui *ui, unsigned index, void *user) {
  (void)user;
  mp_ui_list_item(ui, &(mp_ui_list_item_props){.size = sizeof(mp_ui_list_item_props), .icon = MP_UI_ICON_WIFI,
                                               .title = networks[index], .detail = index == 1 ? NULL : "Secured",
                                               .disabled = index == 1});
}

static void declare(mp_ui *ui, void *user) {
  model *m = user;
  unsigned page = m->page;
  bool steps = page > 0 && page < PAGES - 1;
  mp_ui_step_page_props p = {.size = sizeof p, .steps = steps ? STEPS : 0, .step = (uint8_t)(page - 1),
                             .back = page > 0 ? "Back" : NULL};
  static const mp_ui_step_line time_line[] = {{"Getting the time from the network", MP_UI_T_SM, MP_UI_C_FG}};
  static const mp_ui_step_line update_lines[] = {{"No update available", MP_UI_T_MD, MP_UI_C_FG},
                                                 {"MinPocket is up to date", MP_UI_T_SM, MP_UI_C_INFO}};
  static const mp_ui_step_line done_lines[] = {{"MinPocket is ready on this card", MP_UI_T_SM, MP_UI_C_INFO}};
  switch (page) {
  case 0: p.title = pages[0], p.busy = true, p.accept = "Start"; break;
  case 1: p.title = pages[1], p.icon = MP_UI_ICON_WIFI, p.body = true; break;
  case 2:
    p.title = pages[2], p.icon = MP_UI_ICON_CLOCK, p.body = true;
    if (m->automatic)
      p.busy = true, p.lines = time_line, p.line_count = 1;
    break;
  case 3: /* 2.13.0: the check is a UI 2 icon, drawn large in the success colour */
    p.title = pages[3], p.picture_icon = MP_UI_ICON_CHECK, p.picture_tone = MP_UI_C_SUCCESS, p.lines = update_lines,
    p.line_count = 2, p.accept = "Next";
    break;
  case 4: p.title = pages[4], p.icon = MP_UI_ICON_GAMEPAD, p.body = true; break;
  default: p.title = pages[PAGES - 1], p.lines = done_lines, p.line_count = 1; break;
  }
  bool next = false;
  char key[16];
  snprintf(key, sizeof key, "page%u", page % 10u); /* a key per page: each starts on its own first item */
  mp_ui_step_event ev = mp_ui_step_page_begin(ui, key, &p);
  if (page == 1) {
    next = mp_ui_list(ui, "networks", 4, &m->network, network_row, NULL,
                      &(mp_ui_list_props){.size = sizeof(mp_ui_list_props), .accept = "Join",
                                          .enabled = network_enabled});
  } else if (page == 2) {
    MP_UI_COL(ui, "rows", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
      mp_ui_switch_row(ui, "auto", "Set time automatically", &m->automatic, NULL);
      const mp_ui_row_props fixed = {.size = sizeof fixed, .disabled = m->automatic};
      mp_ui_nav_row(ui, "date", "Date", "2026-12-17", &fixed);
      mp_ui_nav_row(ui, "time", "Time", "10:04 PM", &fixed);
      next = mp_ui_nav_row(ui, "next", "Next", NULL,
                           &(mp_ui_row_props){.size = sizeof(mp_ui_row_props), .accept = "Next"});
    }
  } else if (page == 4) {
    static const mp_ui_choice_card cards[] = {
        {.icon = MP_UI_ICON_SD_CARD, .title = "Run from card", .lines = {"Stay on the SD card", "Device unchanged"},
         .tag = "Recommended"},
        {.icon = MP_UI_ICON_HANDHELD, .title = "Install", .lines = {"Copy to the device", "Backup first"},
         .tag = "Coming soon", .disabled = true}};
    next = mp_ui_choice_cards(ui, "cards", cards, 2, &m->card, NULL);
  }
  mp_ui_step_page_end(ui);
  if ((next || ev == MP_UI_STEP_ACCEPT) && page < PAGES - 1)
    m->page++, mp_ui_invalidate(ui);
  if (ev == MP_UI_STEP_BACK && page > 0)
    m->page--, mp_ui_invalidate(ui);
}

static mp_ui_action parse_action(const char *p, size_t len) {
  static const struct { const char *name; mp_ui_action action; } names[] = {
      {"accept", MP_UI_ACT_ACCEPT}, {"back", MP_UI_ACT_BACK}, {"up", MP_UI_ACT_UP},
      {"down", MP_UI_ACT_DOWN},     {"left", MP_UI_ACT_LEFT}, {"right", MP_UI_ACT_RIGHT}};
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
    fprintf(stderr, "usage: %s --headless OUT.ppm [--reduced-motion] [--actions accept,back,up,down,left,right,...]\n", argv[0]);
    return 2;
  }
  static model m = {.automatic = true};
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
