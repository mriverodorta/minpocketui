/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Choice cards (2.10.0, MP_UI_FEATURE_CHOICE_CARDS, proposal 0017): flexible cards (2.11.0) that share the row's
 * width equally and are all as tall as the tallest (2.21.1), Left/Right between enabled cards without wrapping, Accept on the focused card, a disabled card never
 * focused, a row with no enabled card not focusable, and the focused card drawn as the light block. */
#include <minpocket/ui/ui.h>

#include <stdio.h>

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);                                         \
      return 1;                                                                                                        \
    }                                                                                                                  \
  } while (0)

static mp_ui_choice_card cards[3] = {{.icon = MP_UI_ICON_SD_CARD, .title = "Card", .lines = {"Stay", NULL}},
                                     {.icon = MP_UI_ICON_HANDHELD, .title = "Install", .tag = "Soon", .disabled = true},
                                     {.icon = MP_UI_ICON_WIFI, .title = "Network"}};
static unsigned count = 2, at;
static int chosen;
static unsigned edge;
static mp_ui_id row;

static void declare(mp_ui *ui, void *user) {
  (void)user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .p = MP_UI_SP_12) {
    row = mp_ui_id_of(ui, "cards", 0);
    if (mp_ui_choice_cards(ui, "cards", cards, count, &at,
                           &(mp_ui_choice_cards_props){.size = sizeof(mp_ui_choice_cards_props), .edge = (uint16_t)edge}))
      chosen++;
  }
}

static void step(mp_ui *ui, uint64_t *now) {
  int64_t due = mp_ui_step(ui, declare, NULL, *now += 33333);
  for (int i = 0; i < 5 && due != MP_UI_IDLE && due < 100000; ++i)
    due = mp_ui_step(ui, declare, NULL, *now += (uint64_t)(due > 0 ? due : 1));
}

static void press(mp_ui *ui, mp_ui_action a, uint64_t *now) {
  mp_ui_input(ui, a, true, *now += 1000);
  step(ui, now);
  mp_ui_input(ui, a, false, *now += 1000);
  step(ui, now);
}

static int card_box(mp_ui *ui, unsigned i, mp_ui_rect *r) { return mp_ui_element_box(ui, mp_ui_id_child(row, "card", i), r); }

static uint32_t frame[960 * 720];
static uint32_t pixel_at(mp_ui *ui, int x, int y) {
  mp_ui_target t = {.size = sizeof t, .pixels = frame, .width = 960, .height = 720, .stride = 960};
  if (mp_ui_render(ui, &t, NULL, 0) < 0)
    return 0;
  return frame[y * 960 + x] & 0xffffffu;
}

int main(void) {
  CHECK(mp_ui_has(MP_UI_FEATURE_CHOICE_CARDS));
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 960, .height = 720});
  CHECK(ui);
  uint64_t now = 1000000;
  for (int i = 0; i < 3; ++i)
    step(ui, &now);
  CHECK(mp_ui_focused(ui) == row);
  /* two cards share the width (one gap between), the same size, side by side, inside the screen */
  mp_ui_rect a, b;
  CHECK(card_box(ui, 0, &a) == 0 && card_box(ui, 1, &b) == 0);
  CHECK(a.w == b.w && a.h == b.h && a.w > 400 && a.h > 100 && b.x > a.x + a.w && b.x + b.w <= 960);
  CHECK(mp_ui_layout_issues(ui, NULL, 0) == 0);
  /* the focused card is the light block, the disabled one the surface */
  const mp_ui_theme *theme = mp_ui_theme_default();
  CHECK(pixel_at(ui, a.x + 4, a.y + 4) == (mp_ui_theme_color(theme, MP_UI_C_FOCUS_BG) & 0xffffffu));
  CHECK(pixel_at(ui, b.x + 4, b.y + 4) == (mp_ui_theme_color(theme, MP_UI_C_SURFACE) & 0xffffffu));
  /* Right: the only other card is disabled, so it stays; Left at the start stays */
  press(ui, MP_UI_ACT_RIGHT, &now);
  CHECK(at == 0 && mp_ui_focused(ui) == row);
  press(ui, MP_UI_ACT_LEFT, &now);
  CHECK(at == 0);
  press(ui, MP_UI_ACT_ACCEPT, &now);
  CHECK(chosen == 1 && at == 0);
  /* three cards: smaller squares, Right passes the disabled one, no wrap at the end */
  count = 3;
  mp_ui_invalidate(ui);
  step(ui, &now);
  step(ui, &now);
  CHECK(card_box(ui, 0, &a) == 0 && card_box(ui, 2, &b) == 0 && a.w == b.w && a.w >= 250 && b.x + b.w <= 960);
  CHECK(mp_ui_layout_issues(ui, NULL, 0) == 0);
  press(ui, MP_UI_ACT_RIGHT, &now);
  CHECK(at == 2);
  press(ui, MP_UI_ACT_RIGHT, &now);
  CHECK(at == 2);
  press(ui, MP_UI_ACT_LEFT, &now);
  CHECK(at == 0);
  /* the focused card becomes disabled: the next enabled one */
  cards[0].disabled = true;
  mp_ui_invalidate(ui);
  step(ui, &now);
  CHECK(at == 2);
  /* none enabled: the row is not focusable */
  cards[2].disabled = true;
  mp_ui_invalidate(ui);
  step(ui, &now);
  CHECK(mp_ui_focused(ui) != row);
  press(ui, MP_UI_ACT_ACCEPT, &now);
  CHECK(chosen == 1);
  /* 2.21.1: cards with 0, 1 and 3 lines under the title share the tallest one's height and one title line; the row is
   * no taller than that card, and squares keep their side */
  cards[0] = (mp_ui_choice_card){.icon = MP_UI_ICON_SD_CARD, .title = "Card", .lines = {"Stay", "Same"}, .tag = "Best"};
  cards[1] = (mp_ui_choice_card){.icon = MP_UI_ICON_HANDHELD, .title = "Install", .lines = {"Copy", NULL}};
  cards[2] = (mp_ui_choice_card){.title = "Network"};
  for (unsigned i = 0; i < 3; ++i) { /* the full card in each place */
    mp_ui_choice_card full = cards[0];
    cards[0] = cards[i];
    cards[i] = full;
    mp_ui_rect c, all;
    mp_ui_invalidate(ui);
    step(ui, &now);
    step(ui, &now);
    CHECK(card_box(ui, 0, &a) == 0 && card_box(ui, 1, &b) == 0 && card_box(ui, 2, &c) == 0);
    CHECK(mp_ui_element_box(ui, row, &all) == 0);
    CHECK(a.h == b.h && b.h == c.h && a.y == b.y && b.y == c.y && all.h == a.h && a.h > 200 && a.h < 320);
    CHECK(mp_ui_layout_issues(ui, NULL, 0) == 0);
    cards[i] = cards[0];
    cards[0] = full;
  }
  mp_ui_rect ta, tb;
  mp_ui_invalidate(ui);
  step(ui, &now);
  step(ui, &now);
  mp_ui_id card0 = mp_ui_id_child(row, "card", 0), card1 = mp_ui_id_child(row, "card", 1);
  CHECK(mp_ui_element_box(ui, mp_ui_id_child(card0, "title", 0), &ta) == 0);
  CHECK(mp_ui_element_box(ui, mp_ui_id_child(card1, "title", 0), &tb) == 0 && ta.y == tb.y);
  edge = 270;
  mp_ui_invalidate(ui);
  step(ui, &now);
  step(ui, &now);
  CHECK(card_box(ui, 0, &a) == 0 && card_box(ui, 1, &b) == 0 && a.w == 270 && a.h == 270 && b.h == 270);
  mp_ui_destroy(ui);
  return 0;
}
