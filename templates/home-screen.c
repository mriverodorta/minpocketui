/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Template T12, Home: the launcher home. A rail at the left, the focused game over its art (title, facts,
 * description), and sections of carousels below. Used by: MinPocket Home (today drawn by OS code; moving it onto this
 * template is its own task). Built from mp_ui_nav_rail, mp_ui_backdrop_art (curved mask), text, and one mp_ui_shelf
 * per section in a column that scrolls the focused section to the top (MP_UI_SCROLL_Y_START).
 * Rules: the top shows the game focused in whichever section holds focus; Up and Down move between sections, Left from
 * the first card opens the rail. The title ends in dots after two lines, the facts after one, the description after
 * four. With no games, one help card with the SD card icon and "Roms folder" (2.17.0) so focus never falls onto the
 * rail.
 * Copy this file into a screen, rename home_screen() and its model, fill sections, games and card(); keep the frame.
 * The stories at the end are its usual state, a section, the rail, the worst case and the empty Home: keep them
 * passing (mp-ui-stories check). */
#include "story.h"

#include <stdio.h>

enum { HOME_SECTIONS = 4 };

typedef struct home_game {
  const char *title, *facts, *about;
  const mp_ui_image *art; /* NULL = not available yet */
} home_game;

typedef struct home_screen {
  const char *const *sections; /* section titles */
  unsigned section_count;      /* at most HOME_SECTIONS; 0 = no games */
  unsigned cards;              /* cards per section */
  /* the game at a section's card; the screen's data */
  const home_game *(*game)(const struct home_screen *h, unsigned section, unsigned card);
  /* the screen's state */
  unsigned focus[HOME_SECTIONS], help;
  unsigned active; /* the section holding focus: the top shows its focused game */
  unsigned rail;
  bool started;
} home_screen;

typedef struct home_section {
  home_screen *h;
  unsigned index;
} home_section;

static void home_card(mp_ui *ui, const mp_ui_shelf_card *c, void *user) {
  const home_section *s = user;
  const home_game *g = s->h->game(s->h, s->index, c->index);
  mp_ui_shelf_card_view(ui, c, &(mp_ui_shelf_card_props){.size = sizeof(mp_ui_shelf_card_props), .image = g->art,
                                                         .caption = g->title});
}

static void home_help_card(mp_ui *ui, const mp_ui_shelf_card *c, void *user) {
  (void)user;
  mp_ui_shelf_card_view(ui, c, &(mp_ui_shelf_card_props){.size = sizeof(mp_ui_shelf_card_props),
                                                         .caption = "How to add games", .icon = MP_UI_ICON_SD_CARD,
                                                         .label = "Roms folder"});
}

static const mp_ui_nav_item home_rail[] = {{"Search", MP_UI_ICON_SEARCH, MP_UI_GLYPH_X},
                                           {"Home", MP_UI_ICON_HOME, MP_UI_GLYPH_A},
                                           {"Library", MP_UI_ICON_BOOK_OPEN, MP_UI_GLYPH_L},
                                           {"Favorites", MP_UI_ICON_STAR, MP_UI_GLYPH_R},
                                           {"Collections", MP_UI_ICON_ALBUM, MP_UI_GLYPH_Y},
                                           {"Apps", MP_UI_ICON_GRID, MP_UI_GLYPH_SELECT},
                                           {"Settings", MP_UI_ICON_SLIDERS, MP_UI_GLYPH_START}};

static void home_screen_view(mp_ui *ui, home_screen *h) {
  bool empty = h->section_count == 0;
  const home_game *top = empty ? NULL : h->game(h, h->active, h->focus[h->active]);
  const mp_ui_style title = {.size = sizeof(mp_ui_style), .type = MP_UI_T_XL, .lines = 2,
                             .overflow = MP_UI_OVERFLOW_ELLIPSIS};
  const mp_ui_style facts = {.size = sizeof(mp_ui_style), .type = MP_UI_T_SM, .fg = MP_UI_C_INFO, .lines = 1,
                             .overflow = MP_UI_OVERFLOW_ELLIPSIS};
  const mp_ui_style about = {.size = sizeof(mp_ui_style), .type = MP_UI_T_SM, .lines = 4,
                             .overflow = MP_UI_OVERFLOW_ELLIPSIS, .w = MP_UI_PCT(85)};
  MP_UI_STACK(ui, "home", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG) {
    if (top && top->art)
      mp_ui_backdrop_art(ui, "art", &(mp_ui_backdrop_art_props){.size = sizeof(mp_ui_backdrop_art_props),
                                                                .image = top->art, .mask = MP_UI_MASK_CURVE,
                                                                .mask_left = 25, .mask_inset = 4});
    mp_ui_id first = 0;
    MP_UI_COL(ui, "content", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .pl = MP_UI_SP_16, .pt = MP_UI_SP_12,
              .gap = MP_UI_SP_6) {
      MP_UI_COL(ui, "top", .w = MP_UI_GROW(1), .gap = MP_UI_SP_2, .pr = MP_UI_SP_16) {
        mp_ui_text(ui, "title", top ? top->title : "No games yet", &title);
        if (top)
          mp_ui_text(ui, "facts", top->facts, &facts);
        mp_ui_text(ui, "about", top ? top->about : "Add games to the Roms folder of your SD card.", &about);
      }
      MP_UI_COL(ui, "sections", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .scroll = MP_UI_SCROLL_Y_START,
                .gap = MP_UI_SP_4) {
        static home_section data[HOME_SECTIONS];
        for (unsigned s = 0; s < h->section_count && s < HOME_SECTIONS; ++s) {
          char key[16];
          snprintf(key, sizeof key, "section%u", s);
          if (s != h->active && mp_ui_has_focus(ui, mp_ui_id_of(ui, key, 0), true)) {
            h->active = s;
            mp_ui_invalidate(ui); /* the top follows the section that took focus */
          }
          MP_UI_COL(ui, key, .w = MP_UI_GROW(1), .gap = MP_UI_SP_2) {
            mp_ui_text(ui, "heading", h->sections[s], &(mp_ui_style){.size = sizeof(mp_ui_style), .type = MP_UI_T_MD});
            if (s == 0)
              first = mp_ui_id_of(ui, "shelf", 0);
            data[s] = (home_section){h, s};
            mp_ui_shelf(ui, "shelf", h->cards, &h->focus[s], home_card, &data[s],
                        &(mp_ui_shelf_props){.size = sizeof(mp_ui_shelf_props), .accept = "Play"});
          }
        }
        if (empty) {
          first = mp_ui_id_of(ui, "help", 0);
          mp_ui_shelf(ui, "help", 1, &h->help, home_help_card, NULL,
                      &(mp_ui_shelf_props){.size = sizeof(mp_ui_shelf_props), .accept = "Open"});
        }
      }
    }
    mp_ui_nav_rail(ui, "rail", &h->rail, home_rail, 7,
                   &(mp_ui_nav_rail_props){.size = sizeof(mp_ui_nav_rail_props), .content = first});
    if (!h->started) {
      if (first)
        mp_ui_focus(ui, first);
      h->started = true;
    }
  }
}

/* ---- Stories: the usual state, a section, the rail, the worst case and the empty Home ---- */

static uint32_t art_pixels[4][96 * 72];
static mp_ui_image art_images[4];

static const mp_ui_image *art(unsigned index) {
  static const uint32_t a[4] = {0x00406ad0u, 0x00308a58u, 0x00c08a30u, 0x007a4fc0u};
  static const uint32_t b[4] = {0x00c08a30u, 0x00206070u, 0x00803a30u, 0x00d0a0e0u};
  unsigned k = index % 4;
  if (!art_images[k].pixels) {
    for (int i = 0; i < 96 * 72; ++i)
      art_pixels[k][i] = (i % 96 + i / 96) % 16 < 8 ? a[k] : b[k];
    art_images[k] = (mp_ui_image){sizeof(mp_ui_image), art_pixels[k], 96, 72, 96, 1, 1};
  }
  return &art_images[k];
}

static const char *const sections[] = {"Continue playing", "Recently added", "Game Boy Advance", "Favorites"};
static const char *const names[] = {"Harbor Lights", "Pixel Orchard", "Moon Garden", "Deep Caves", "Sky Post",
                                    "Rally Fields", "Tiny Kingdoms", "Paper Pilots"};

static const home_game *usual_game(const home_screen *h, unsigned section, unsigned card) {
  (void)h;
  static home_game g;
  unsigned n = card + (section % 2) * 2;
  g = (home_game){names[n % 8], "2024 / Game Boy Advance / Puzzle",
                  "Light the lanterns of a sleepy harbour town before the storm arrives.", art(n)};
  return &g;
}

static const home_game *worst_game(const home_screen *h, unsigned section, unsigned card) {
  (void)h;
  static home_game g;
  unsigned n = card + (section % 2) * 2;
  g = (home_game){n % 2 == 0 ? "Harbor Lights - Director's Cut and the Complete Collection of Lantern Stories and Extras"
                             : names[n % 8],
                  "2026 / Game Boy Advance / Role-playing / Example Works / 1-4 players",
                  "A very long description that goes on for several lines to fill the space the layout gives it, "
                  "with long unbroken words such as Extraordinarilywidewarriorsandkingdoms, and more sentences after "
                  "that which must never push the sections off the screen.",
                  n % 3 == 1 ? NULL : art(n)};
  return &g;
}

MP_STORY(mp_ui_shelf, tpl_home, 960, 720, "Template T12 Home: rail, the focused game over its art, sections of carousels") {
  static home_screen h = {.sections = sections, .section_count = 4, .cards = 8, .game = usual_game, .rail = 1};
  home_screen_view(ui, &h);
}
MP_STORY_SCRIPT(mp_ui_shelf, tpl_home) { mp_story_press(story, MP_UI_ACT_RIGHT); }

MP_STORY(mp_ui_shelf, tpl_home_section, 960, 720, "Template T12 Home: Down twice, the Game Boy Advance section scrolled to the top") {
  static home_screen h = {.sections = sections, .section_count = 4, .cards = 8, .game = usual_game, .rail = 1};
  home_screen_view(ui, &h);
}
MP_STORY_SCRIPT(mp_ui_shelf, tpl_home_section) {
  mp_story_press(story, MP_UI_ACT_DOWN);
  mp_story_press(story, MP_UI_ACT_DOWN);
  mp_story_press(story, MP_UI_ACT_RIGHT);
}

MP_STORY(mp_ui_shelf, tpl_home_rail, 960, 720, "Template T12 Home: Left opens the rail over the page") {
  static home_screen h = {.sections = sections, .section_count = 4, .cards = 8, .game = usual_game, .rail = 1};
  home_screen_view(ui, &h);
}
MP_STORY_SCRIPT(mp_ui_shelf, tpl_home_rail) { mp_story_press(story, MP_UI_ACT_LEFT); }

MP_STORY(mp_ui_shelf, tpl_home_worst, 960, 720, "Template T12 worst case: longest title, facts and description, 500 cards, missing pictures") {
  static home_screen h = {.sections = sections, .section_count = 4, .cards = 500, .game = worst_game, .rail = 1};
  home_screen_view(ui, &h);
}
MP_STORY_SCRIPT(mp_ui_shelf, tpl_home_worst) {
  for (int i = 0; i < 3; i++)
    mp_story_press(story, MP_UI_ACT_RIGHT);
}

MP_STORY(mp_ui_shelf, tpl_home_empty, 960, 720, "Template T12 empty: no games yet, the help card") {
  static home_screen h = {.sections = sections, .rail = 1};
  home_screen_view(ui, &h);
}
