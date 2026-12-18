/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Shelf card icon (2.17.0, MP_UI_FEATURE_SHELF_ICON): a card with an icon draws it and its label in the tone colour
 * on the surface colour, where a card without one draws the empty picture; the label stays while the card grows
 * and a label too long for the card ends in dots (no layout issue). */
#include <minpocket/ui/ui.h>

#include <stdio.h>
#include <string.h>

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);                                         \
      return 1;                                                                                                        \
    }                                                                                                                  \
  } while (0)

enum { W = 640, H = 480 };
static uint16_t icon;
static const char *label;
static unsigned focused;
static uint32_t px[W * H];

static void card(mp_ui *ui, const mp_ui_shelf_card *c, void *user) {
  (void)user;
  mp_ui_shelf_card_view(ui, c,
                        &(mp_ui_shelf_card_props){.size = sizeof(mp_ui_shelf_card_props), .caption = "How to add games",
                                                  .icon = icon, .label = label});
}

static void declare(mp_ui *ui, void *user) {
  (void)user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .p = MP_UI_SP_8) {
    mp_ui_shelf(ui, "help", 1, &focused, card, NULL, &(mp_ui_shelf_props){.size = sizeof(mp_ui_shelf_props)});
    mp_ui_focus(ui, mp_ui_id_of(ui, "help", 0));
  }
}

/* Renders the scene settled and counts the card's pixels in the given colour. */
static int count_in(uint16_t with_icon, const char *with_label, uint32_t rgb, int *issues) {
  icon = with_icon;
  label = with_label;
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = W, .height = H});
  if (!ui)
    return -1;
  uint64_t now = 1000000;
  for (int i = 0; i < 60; ++i)
    mp_ui_step(ui, declare, NULL, now += 33333);
  mp_ui_target target = {.size = sizeof(mp_ui_target), .pixels = px, .width = W, .height = H, .age = 0};
  mp_ui_render(ui, &target, NULL, 0);
  *issues = mp_ui_layout_issues(ui, NULL, 0);
  int n = 0;
  for (int y = 0; y < 260; ++y)
    for (int x = 0; x < 320; ++x)
      n += (px[y * W + x] & 0xffffff) == rgb;
  mp_ui_destroy(ui);
  return n;
}

int main(void) {
  CHECK(mp_ui_has(MP_UI_FEATURE_SHELF_ICON));
  uint32_t info = mp_ui_theme_color(mp_ui_theme_default(), MP_UI_C_INFO) & 0xffffff;
  int issues = 0;
  int none = count_in(0, NULL, info, &issues);
  CHECK(none == 0 && issues == 0); /* no icon: the empty picture, nothing in the info colour */
  int bare = count_in(MP_UI_ICON_SD_CARD, NULL, info, &issues);
  CHECK(bare > 200 && issues == 0); /* the icon in the info colour (0 = MP_UI_C_INFO) */
  int labelled = count_in(MP_UI_ICON_SD_CARD, "Roms folder", info, &issues);
  CHECK(labelled > bare + 50 && issues == 0); /* its label too, while the card is grown */
  int longest = count_in(MP_UI_ICON_SD_CARD, "The Roms folder at the top of the SD card", info, &issues);
  CHECK(longest > bare + 50 && issues == 0); /* cut with dots, no layout issue */
  printf("shelf-icon ok: icon %d px, with label %d, longest %d\n", bare, labelled, longest);
  return 0;
}
