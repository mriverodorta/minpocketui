/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* mp-ui-search: a live search screen from the 2.7.0 components (proposal 0013): the floating keyboard edits the
 * query, the search input shows it with the result count, and the media list shows the matches as banner rows. The
 * library and its art are made up here (coloured squares); a real screen supplies box art and backdrops, and its own
 * matcher. This one keeps the titles whose letters appear in the query's order (case ignored) and marks them.
 *
 *   mp-ui-search --headless OUT.ppm [--type TEXT] [--matches] [--actions menu,down,accept,...]
 *
 * --type sets the query as the screen would (the keyboard takes it); --actions feeds buttons. It writes the last
 * frame to OUT.ppm and prints the query, the result count and the focused title (or "played: TITLE"). */
#include <minpocket/ui/ui.h>

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/canvas.h"

enum { WIDTH = 960, HEIGHT = 720, ART = 176, MAX_MATCH = 8 };

static const char *const library[] = {
    "Star Pilot Deluxe",  "Tiny Knight",         "The Lost Tower",     "Moon Garden: Bloom", "Pixel Racer Turbo",
    "Cavern Song of Tom", "Ocean Tales",         "Robot Repair Shop",  "Desert Train - Express", "Castle of Twelve Doors",
    "Tea Time Tactics",   "Frog and the Forest", "Night Market",       "Tower Defense Club",
    "A Very Long Title About a Small Hero Who Travels Across Seven Kingdoms to Find a Lost Song"};
enum { LIBRARY = sizeof library / sizeof *library };

typedef struct result {
  unsigned game;
  uint16_t match[MAX_MATCH][2];
  uint8_t matches;
} result;

typedef struct model {
  char query[128];
  bool typing, matches_shown;
  result results[LIBRARY];
  unsigned count, focused;
  const char *played;
} model;

static uint32_t art[4][ART * ART];
static mp_ui_image thumbs[4];

/* Letters of the query in order inside the title, case ignored; matched runs become ranges. */
static bool match(const char *title, const char *query, result *r) {
  r->matches = 0;
  unsigned at = 0;
  for (const char *q = query; *q; ++q) {
    if (*q == ' ')
      continue;
    while (title[at] && tolower((unsigned char)title[at]) != tolower((unsigned char)*q))
      ++at;
    if (!title[at])
      return false;
    if (r->matches && r->match[r->matches - 1][1] == at)
      r->match[r->matches - 1][1] = (uint16_t)(at + 1);
    else if (r->matches < MAX_MATCH)
      r->match[r->matches][0] = (uint16_t)at, r->match[r->matches][1] = (uint16_t)(at + 1), r->matches++;
    ++at;
  }
  return true;
}

static void search(model *m) {
  m->count = 0;
  if (!m->query[0])
    return;
  for (unsigned i = 0; i < LIBRARY; ++i)
    if (match(library[i], m->query, &m->results[m->count]))
      m->results[m->count++].game = i;
  m->focused = 0;
}

/* The focused row's heading: the title in two lines at its first ": " or " - " (the separator dropped), as MinPocket's
 * Home does; NULL leaves the list to wrap the title. The list copies the text before the next row is asked for. */
static const char *heading(const char *title) {
  static char out[160];
  const char *colon = strstr(title, ": "), *dash = strstr(title, " - ");
  const char *cut = colon && (!dash || colon < dash) ? colon : dash;
  if (!cut || (size_t)(cut - title) >= sizeof(out) - 2)
    return NULL;
  size_t n = (size_t)(cut - title);
  snprintf(out, sizeof(out), "%.*s\n%s", (int)n, title, cut + (cut == colon ? 2 : 3));
  return out;
}

static void row(mp_ui *ui, unsigned index, mp_ui_media_row *row, void *user) {
  (void)ui;
  model *m = user;
  static const mp_ui_media_tag device = {MP_UI_ICON_HANDHELD, MP_UI_C_ACCENT, "On device"};
  static const mp_ui_media_tag card = {MP_UI_ICON_SD_CARD, 0, "SD card"};
  const result *r = &m->results[index];
  row->title = library[r->game];
  row->heading = heading(library[r->game]);
  row->brief = r->game % 2 ? "GBA / 2024" : "SNES / 2025";
  row->detail = r->game % 2 ? "2024 / Example / Puzzle" : "2025 / Example / Adventure";
  row->tags = r->game % 3 ? &card : &device;
  row->tag_count = 1;
  row->thumb = r->game % 5 == 4 ? NULL : &thumbs[r->game % 4]; /* one in five has no art yet */
  row->backdrop = r->game % 5 == 4 ? NULL : &thumbs[(r->game + 1) % 4];
  row->matches = r->match;
  row->match_count = r->matches;
}

static void actions(mp_ui *ui, unsigned focused, void *user) {
  (void)focused;
  model *m = user;
  mp_ui_handles(ui, MP_UI_ACT_MENU, "Search");
  if (mp_ui_took(ui, MP_UI_ACT_MENU))
    m->typing = true; /* back to the keyboard, the query kept */
}

static void declare(mp_ui *ui, void *user) {
  model *m = user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .pb = MP_UI_SP_2, .bg = MP_UI_C_BG, .fg = MP_UI_C_FG) {
    MP_UI_ROW(ui, "header", .w = MP_UI_GROW(1), .h = MP_UI_PX(52), .pl = MP_UI_SP_6, .align = MP_UI_ALIGN_CENTER) {
      mp_ui_text(ui, "title", "Search", &(mp_ui_style){.size = sizeof(mp_ui_style), .type = MP_UI_T_MD});
    }
    MP_UI_COL(ui, "input-box", .w = MP_UI_GROW(1), .px = MP_UI_SP_6) {
      mp_ui_search_input(ui, "input", m->query,
                         &(mp_ui_search_input_props){.size = sizeof(mp_ui_search_input_props), .active = m->typing,
                                                     .count = (int)m->count});
    }
    MP_UI_COL(ui, "gap", .h = MP_UI_PX(10)) {}
    mp_ui_id list = mp_ui_id_of(ui, "results", 0);
    if (mp_ui_media_list(ui, "results", m->count, &m->focused, row, m,
                         &(mp_ui_media_list_props){
                             .size = sizeof(mp_ui_media_list_props), .accept = "Play", .actions = actions,
                             .actions_user = m, .show_matches = m->matches_shown,
                             .empty = &(mp_ui_empty_state_props){.size = sizeof(mp_ui_empty_state_props),
                                                                 .title = m->query[0] ? "No games found"
                                                                                      : "Type a game title"}}))
      m->played = library[m->results[m->focused].game];
    if (!m->typing)
      mp_ui_legend_bar(ui, "legend", NULL);
    int event = mp_ui_keyboard(ui, "keyboard", &m->typing, m->query, sizeof m->query,
                               &(mp_ui_keyboard_props){.size = sizeof(mp_ui_keyboard_props), .confirm = "Results"});
    if (event == MP_UI_KEYBOARD_CHANGED)
      search(m);
    if (event == MP_UI_KEYBOARD_CONFIRMED && m->count)
      mp_ui_focus(ui, list);
  }
}

static mp_ui_action parse_action(const char *name, size_t len) {
  static const struct {
    const char *name;
    mp_ui_action action;
  } names[] = {{"up", MP_UI_ACT_UP},     {"down", MP_UI_ACT_DOWN}, {"left", MP_UI_ACT_LEFT}, {"right", MP_UI_ACT_RIGHT},
               {"accept", MP_UI_ACT_ACCEPT}, {"back", MP_UI_ACT_BACK}, {"menu", MP_UI_ACT_MENU}, {"x", MP_UI_ACT_SECONDARY}};
  for (size_t i = 0; i < sizeof names / sizeof *names; ++i)
    if (strlen(names[i].name) == len && !strncmp(names[i].name, name, len))
      return names[i].action;
  return MP_UI_ACT_NONE;
}

int main(int argc, char **argv) {
  const char *out = NULL, *actions_list = NULL, *typed = NULL;
  static model m = {.typing = true};
  for (int i = 1; i < argc; ++i) {
    if (!strcmp(argv[i], "--headless") && i + 1 < argc)
      out = argv[++i];
    else if (!strcmp(argv[i], "--actions") && i + 1 < argc)
      actions_list = argv[++i];
    else if (!strcmp(argv[i], "--type") && i + 1 < argc)
      typed = argv[++i];
    else if (!strcmp(argv[i], "--matches"))
      m.matches_shown = true;
    else
      return 2;
  }
  if (!out) {
    fprintf(stderr, "usage: %s --headless OUT.ppm [--type TEXT] [--matches] [--actions a,b,...]\n", argv[0]);
    return 2;
  }
  static const uint32_t tint[4] = {0x3c8c50, 0x30407c, 0x806030, 0x7c3c3c};
  for (int k = 0; k < 4; ++k) {
    for (int i = 0; i < ART * ART; ++i)
      art[k][i] = 0xff000000u | (((i % ART) / 22 + (i / ART) / 22) % 2 ? tint[k] : (tint[k] >> 1) & 0x7f7f7fu);
    thumbs[k] = (mp_ui_image){.size = sizeof(mp_ui_image), .pixels = art[k], .width = ART, .height = ART,
                              .generation = 1, .opaque = 1};
  }
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = WIDTH, .height = HEIGHT});
  if (!ui)
    return 1;
  uint64_t now = 0;
  mp_ui_step(ui, declare, &m, now);
  if (typed) {
    snprintf(m.query, sizeof m.query, "%s", typed);
    search(&m);
    mp_ui_invalidate(ui);
  }
  for (int k = 0; k < 4; ++k)
    mp_ui_step(ui, declare, &m, now += 100000);
  for (const char *p = actions_list; p && *p;) {
    size_t len = strcspn(p, ",");
    mp_ui_action action = parse_action(p, len);
    if (action == MP_UI_ACT_NONE) {
      fprintf(stderr, "mp-ui-search: unknown action '%.*s'\n", (int)len, p);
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
  if (m.played)
    printf("query \"%s\", %u results, played: %s\n", m.query, m.count, m.played);
  else
    printf("query \"%s\", %u results, focused: %s\n", m.query, m.count,
           m.count ? library[m.results[m.focused].game] : "-");
  mp_ui_destroy(ui);
  return status;
}
