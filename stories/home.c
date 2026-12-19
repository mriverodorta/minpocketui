/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Home pieces: Shelf (with its default card) and NavRail, as a launcher home screen lays them out. */
#include "story.h"

#include <stdio.h>

/* Four synthetic 48x36 card pictures (diagonal bands), made on first use. */
static uint32_t art_pixels[4][48 * 36];
static mp_ui_image art_images[4];

static const mp_ui_image *art(unsigned index) {
  static const uint32_t a[4] = {0x00406ad0u, 0x00308a58u, 0x00c08a30u, 0x007a4fc0u};
  static const uint32_t b[4] = {0x00c08a30u, 0x00206070u, 0x00803a30u, 0x00d0a0e0u};
  unsigned k = index % 4;
  if (!art_images[k].pixels) {
    for (int i = 0; i < 48 * 36; ++i)
      art_pixels[k][i] = (i % 48 + i / 48) % 12 < 6 ? a[k] : b[k];
    art_images[k] = (mp_ui_image){sizeof(mp_ui_image), art_pixels[k], 48, 36, 48, 1, 1};
  }
  return &art_images[k];
}

static const char *const titles[] = {"Harbor Lights", "Pixel Orchard", "Moon Garden", "Deep Caves", "Sky Post",
                                     "Rally Fields", "Tiny Kingdoms", "Paper Pilots"};

static void game_card(mp_ui *ui, const mp_ui_shelf_card *card, void *user) {
  (void)user;
  mp_ui_shelf_card_view(ui, card,
                        &(mp_ui_shelf_card_props){.size = sizeof(mp_ui_shelf_card_props), .image = art(card->index),
                                                  .caption = titles[card->index % 8]});
}

static void bare_card(mp_ui *ui, const mp_ui_shelf_card *card, void *user) {
  (void)user;
  mp_ui_shelf_card_view(ui, card,
                        &(mp_ui_shelf_card_props){.size = sizeof(mp_ui_shelf_card_props),
                                                  .caption = titles[card->index % 8]});
}

static void long_card(mp_ui *ui, const mp_ui_shelf_card *card, void *user) {
  (void)user;
  static const char *const long_titles[] = {
      "Harbor Lights - Director's Cut and the Complete Collection of Lantern Stories and Extras",
      "Pixel Orchard"};
  mp_ui_shelf_card_view(ui, card,
                        &(mp_ui_shelf_card_props){.size = sizeof(mp_ui_shelf_card_props), .image = art(card->index),
                                                  .caption = long_titles[card->index % 2]});
}

/* The shelf at the bottom of a home screen, focus on it from the first frame. */
static void shelf_home(mp_ui *ui, unsigned count, unsigned *focused, mp_ui_shelf_card_fn card,
                       const mp_ui_shelf_props *props, bool *focus_done) {
  MP_UI_COL(ui, "content", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .pl = MP_UI_SP_12, .pb = MP_UI_SP_8,
            .justify = MP_UI_ALIGN_END, .gap = MP_UI_SP_3) {
    mp_ui_text(ui, "title", "Recently played", &(mp_ui_style){.size = sizeof(mp_ui_style), .type = MP_UI_T_XL});
    mp_ui_shelf(ui, "games", count, focused, card, NULL, props);
    if (!*focus_done) {
      mp_ui_focus(ui, mp_ui_id_of(ui, "games", 0));
      *focus_done = true;
    }
  }
}

MP_STORY(mp_ui_shelf, default, 960, 720, "A shelf of eight cards: the first focused, grown and framed, the others with their captions") {
  static unsigned focused;
  static bool done;
  shelf_home(ui, 8, &focused, game_card,
             &(mp_ui_shelf_props){.size = sizeof(mp_ui_shelf_props), .accept = "Play"}, &done);
}

MP_STORY(mp_ui_shelf, scrolled, 960, 720, "Focus moved to the sixth card: the row scrolls and cards at the left edge are cut by it") {
  static unsigned focused;
  static bool done;
  shelf_home(ui, 8, &focused, game_card,
             &(mp_ui_shelf_props){.size = sizeof(mp_ui_shelf_props), .accept = "Play"}, &done);
}
MP_STORY_SCRIPT(mp_ui_shelf, scrolled) {
  for (unsigned i = 0; i < 5; ++i)
    mp_story_press(story, MP_UI_ACT_RIGHT);
}

MP_STORY(mp_ui_shelf, carousel, 960, 720, "A wrapping carousel with the focused card centred, after one step Left from the first card") {
  static unsigned focused;
  static bool done;
  shelf_home(ui, 8, &focused, game_card,
             &(mp_ui_shelf_props){.size = sizeof(mp_ui_shelf_props), .accept = "Play", .scroll = MP_UI_SHELF_CENTER,
                                  .wrap = true}, &done);
}
MP_STORY_SCRIPT(mp_ui_shelf, carousel) { mp_story_press(story, MP_UI_ACT_LEFT); }

MP_STORY(mp_ui_shelf_card_view, longest, 960, 720, "A caption far too long for the card is cut after two lines (focus on the second card so the first shows its caption)") {
  static unsigned focused;
  static bool done;
  shelf_home(ui, 2, &focused, long_card,
             &(mp_ui_shelf_props){.size = sizeof(mp_ui_shelf_props), .accept = "Play"}, &done);
}

MP_STORY_SCRIPT(mp_ui_shelf_card_view, longest) { mp_story_press(story, MP_UI_ACT_RIGHT); }

static void long_word_card(mp_ui *ui, const mp_ui_shelf_card *card, void *user) {
  (void)user;
  static const char *const titles_long_word[] = {"001 Legend of the Extraordinarily Long Game Title", "Sky Post",
                                                 "Supercalifragilisticexpialidocious Adventures"};
  mp_ui_shelf_card_view(ui, card,
                        &(mp_ui_shelf_card_props){.size = sizeof(mp_ui_shelf_card_props), .image = art(card->index),
                                                  .caption = titles_long_word[card->index % 3]});
}

MP_STORY(mp_ui_shelf_card_view, long_word, 960, 720, "Captions with a word wider than the card wrap at the card and end in dots (2.18.1)") {
  static unsigned focused;
  static bool done;
  shelf_home(ui, 3, &focused, long_word_card,
             &(mp_ui_shelf_props){.size = sizeof(mp_ui_shelf_props), .accept = "Play"}, &done);
}

MP_STORY_SCRIPT(mp_ui_shelf_card_view, long_word) { mp_story_press(story, MP_UI_ACT_RIGHT); }

MP_STORY(mp_ui_shelf_card_view, no_picture, 960, 720, "Cards whose pictures are not available yet: the placeholder with the caption") {
  static unsigned focused;
  static bool done;
  shelf_home(ui, 4, &focused, bare_card,
             &(mp_ui_shelf_props){.size = sizeof(mp_ui_shelf_props), .accept = "Play"}, &done);
}

static void help_card(mp_ui *ui, const mp_ui_shelf_card *card, void *user) {
  const char *label = user;
  mp_ui_shelf_card_view(ui, card,
                        &(mp_ui_shelf_card_props){.size = sizeof(mp_ui_shelf_card_props),
                                                  .caption = "How to add games", .icon = MP_UI_ICON_SD_CARD,
                                                  .label = label});
}

static void help_home(mp_ui *ui, const char *label, unsigned *focused, bool *done) {
  MP_UI_COL(ui, "content", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .pl = MP_UI_SP_12, .pb = MP_UI_SP_8,
            .justify = MP_UI_ALIGN_END, .gap = MP_UI_SP_3) {
    mp_ui_text(ui, "title", "No games yet", &(mp_ui_style){.size = sizeof(mp_ui_style), .type = MP_UI_T_XL});
    mp_ui_shelf(ui, "help", 1, focused, help_card, (void *)label,
                &(mp_ui_shelf_props){.size = sizeof(mp_ui_shelf_props), .accept = "Open"});
    if (!*done) {
      mp_ui_focus(ui, mp_ui_id_of(ui, "help", 0));
      *done = true;
    }
  }
}

MP_STORY(mp_ui_shelf_card_view, icon, 960, 720, "An icon and a label in place of the picture: the empty Home's one card (2.17.0)") {
  static unsigned focused;
  static bool done;
  help_home(ui, "Roms folder", &focused, &done);
}

MP_STORY(mp_ui_shelf_card_view, icon_longest, 960, 720, "A label too long for the card ends in dots under the icon (2.17.0)") {
  static unsigned focused;
  static bool done;
  help_home(ui, "The Roms folder at the top of the SD card", &focused, &done);
}

/* ---- NavRail ---- */

static const mp_ui_nav_item rail_items[] = {{"Search", MP_UI_ICON_SEARCH, MP_UI_GLYPH_X},
                                            {"Library", MP_UI_ICON_HOME, MP_UI_GLYPH_A},
                                            {"Gallery", MP_UI_ICON_ALBUM, MP_UI_GLYPH_L},
                                            {"Files", MP_UI_ICON_FOLDER, MP_UI_GLYPH_Y},
                                            {"Achievements and trophies of every system", MP_UI_ICON_STAR, MP_UI_GLYPH_R},
                                            {"Settings", MP_UI_ICON_SLIDERS, MP_UI_GLYPH_START}};

static void rail_home(mp_ui *ui, unsigned *selected, unsigned *focused, bool shortcuts, bool *focus_done) {
  MP_UI_STACK(ui, "home", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG) {
    mp_ui_id shelf = 0;
    MP_UI_COL(ui, "content", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .pl = MP_UI_SP_12, .pb = MP_UI_SP_8,
              .justify = MP_UI_ALIGN_END, .gap = MP_UI_SP_3) {
      mp_ui_text(ui, "title", "Library", &(mp_ui_style){.size = sizeof(mp_ui_style), .type = MP_UI_T_XL});
      shelf = mp_ui_id_of(ui, "games", 0);
      mp_ui_shelf(ui, "games", 8, focused, game_card, NULL, &(mp_ui_shelf_props){.size = sizeof(mp_ui_shelf_props)});
    }
    mp_ui_nav_rail(ui, "rail", selected, rail_items, 6,
                   &(mp_ui_nav_rail_props){.size = sizeof(mp_ui_nav_rail_props), .content = shelf,
                                           .show_shortcuts = shortcuts});
    if (!*focus_done) {
      mp_ui_focus(ui, shelf);
      *focus_done = true;
    }
  }
}

MP_STORY(mp_ui_nav_rail, closed, 960, 720, "The closed rail: a strip of icons at the left of the screen, the second item selected, the shelf has focus") {
  static unsigned selected = 1, focused;
  static bool done;
  rail_home(ui, &selected, &focused, false, &done);
}

MP_STORY(mp_ui_nav_rail, open, 960, 720, "Focus moved left onto the rail: it opens into a drawer with labels over the content; a long label is cut") {
  static unsigned selected = 1, focused;
  static bool done;
  rail_home(ui, &selected, &focused, false, &done);
}
MP_STORY_SCRIPT(mp_ui_nav_rail, open) {
  mp_story_press(story, MP_UI_ACT_LEFT);
  mp_story_press(story, MP_UI_ACT_DOWN);
}

MP_STORY(mp_ui_nav_rail, shortcuts, 960, 720, "The shortcut legend while a menu button is held: each item's button glyph beside its icon") {
  static unsigned selected = 1, focused;
  static bool done;
  rail_home(ui, &selected, &focused, true, &done);
}
