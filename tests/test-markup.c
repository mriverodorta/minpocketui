/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Markup (2.0.0-pre.16) through the public API with tests/markup/fixture.json compiled by tools/mp-ui-markup.py:
 * loading and its rejections, geometry from pixel props, the theme's colour roles and literal colours, bindings
 * (text, pictures, assets, visible/unless, focus:, component), the shelf and grid items, explicit navigation and
 * focus sizes, screen: and back with focus memory, host actions, fit_rows lists and empty collections. */
#include "markup-host.h"

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);                                        \
      return 1;                                                                                                        \
    }                                                                                                                  \
  } while (0)

enum { W = 640, H = 480 };

typedef struct scene {
  mp_ui_markup *markup;
  markup_host host;
} scene;

static void declare(mp_ui *ui, void *user) {
  scene *s = user;
  mp_ui_markup_bindings b = host_bindings(&s->host);
  mp_ui_markup_declare(ui, s->markup, &b);
}

static uint64_t now = 1000000;
static uint32_t pixels[W * H];

static void rest(mp_ui *ui, scene *s) {
  int64_t due = mp_ui_step(ui, declare, s, now);
  for (int i = 0; i < 200 && due != MP_UI_IDLE; ++i)
    due = mp_ui_step(ui, declare, s, now += (uint64_t)(due > 0 ? due : 1));
}

static void press(mp_ui *ui, scene *s, mp_ui_action action) {
  now += 200000;
  mp_ui_input(ui, action, true, now);
  mp_ui_input(ui, action, false, now);
  rest(ui, s);
}

static uint32_t px(mp_ui *ui, scene *s, int x, int y) {
  rest(ui, s);
  mp_ui_render(ui, &(mp_ui_target){.size = sizeof(mp_ui_target), .pixels = pixels, .width = W, .height = H}, NULL, 0);
  return pixels[y * W + x] & 0xffffffu;
}

static mp_ui_rect box_of(mp_ui *ui, const mp_ui_markup *m, const char *node) {
  mp_ui_rect r = {0, 0, 0, 0};
  mp_ui_id id = mp_ui_markup_element(m, node);
  if (id)
    mp_ui_element_box(ui, id, &r);
  return r;
}

static bool focused(mp_ui *ui, const mp_ui_markup *m, const char *node) {
  mp_ui_id id = mp_ui_markup_element(m, node);
  return id && mp_ui_has_focus(ui, id, true);
}

int main(int argc, char **argv) {
  if (argc != 2) {
    fprintf(stderr, "usage: %s FIXTURE.mpl\n", argv[0]);
    return 2;
  }
  host_images();
  CHECK(mp_ui_has(MP_UI_FEATURE_MARKUP));
  size_t bytes = 0;
  unsigned char *data = host_read(argv[1], &bytes);
  CHECK(data && bytes > 32);

  /* ---- loading ---- */
  CHECK(mp_ui_markup_validate(data, bytes) == 0);
  CHECK(mp_ui_markup_validate(data, 16) == EINVAL);
  CHECK(mp_ui_markup_validate(data, bytes - 1) == EINVAL);
  data[bytes - 2] ^= 1; /* in the string pool: the checksum no longer matches */
  CHECK(mp_ui_markup_validate(data, bytes) == EBADMSG);
  data[bytes - 2] ^= 1;
  data[0] = 'X';
  int error = 0;
  CHECK(!mp_ui_markup_load(data, bytes, &error) && error == EINVAL);
  data[0] = 'M';
  scene s = {.host = {.games = 11, .consoles = 5, .menu_items = 30}};
  s.markup = mp_ui_markup_load(data, bytes, &error);
  CHECK(s.markup && error == 0);
  free(data);
  CHECK(mp_ui_markup_identity(s.markup) == 9);
  CHECK(mp_ui_markup_screen_count(s.markup) == 4);
  CHECK(!strcmp(mp_ui_markup_screen_name(s.markup, 1), "menu"));
  CHECK(!strcmp(mp_ui_markup_current_screen(s.markup), "home"));
  CHECK(mp_ui_markup_show(s.markup, "nowhere") == -1);
  CHECK(mp_ui_markup_focus(s.markup, "title") == -1); /* not focusable */

  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = W, .height = H});
  CHECK(ui);

  /* ---- geometry, colours and bindings ---- */
  uint32_t bg = px(ui, &s, 300, 470);
  CHECK(mp_ui_last_error(ui) == 0);
  mp_ui_rect r = box_of(ui, s.markup, "rail");
  CHECK(r.x == 0 && r.y == 0 && r.w == 48 && r.h == 480);
  r = box_of(ui, s.markup, "details");
  r = box_of(ui, s.markup, "legend");
  CHECK(r.x == 540 && r.y == 480 - 30 - 32 && r.w == 90 && r.h == 32); /* anchor_y bottom: its bottom 30 px up */
  CHECK(px(ui, &s, 542, 420) == 0x000000);                       /* literal background */
  CHECK(px(ui, &s, 20, 300) == host_roles[1]);                    /* the rail in the theme's panel role */
  (void)bg;
  CHECK(s.host.components > 0); /* the component node was handed to the host */
  CHECK(mp_ui_markup_element(s.markup, "emptyNote") == 0); /* unless home.has_games */
  CHECK(mp_ui_markup_element(s.markup, "railLabel") == 0); /* visible only with focus in the rail */

  /* external pictures: the background art, the logo asset and the cards in view, with the host's handles */
  mp_ui_set_external_pictures(ui, true);
  mp_ui_invalidate(ui);
  rest(ui, &s);
  mp_ui_placed_picture pics[32];
  int count = mp_ui_pictures(ui, pics, 32);
  CHECK(count >= 5 && count <= 32);
  bool art = false, logo = false, card0 = false;
  for (int i = 0; i < count; ++i) {
    art |= pics[i].handle == 1 && pics[i].mask == MP_UI_MASK_CURVE && pics[i].mask_left == 25;
    uint32_t ms = 1;
    logo |= pics[i].handle == 2 && mp_ui_picture_motion(ui, pics[i].id, &ms) == 1; /* 2.20.0: "motion": "loop" */
    CHECK(pics[i].handle == 2 || mp_ui_picture_motion(ui, pics[i].id, &ms) == 0);
    card0 |= pics[i].handle == 100;
  }
  CHECK(art && logo && card0);
  mp_ui_set_external_pictures(ui, false);
  mp_ui_invalidate(ui);
  rest(ui, &s);

  /* ---- focus and navigation ---- */
  CHECK(focused(ui, s.markup, "games")); /* the screen's initial focus */
  CHECK(mp_ui_markup_focused_source(s.markup, ui) && !strcmp(mp_ui_markup_focused_source(s.markup, ui), "home.games"));
  CHECK(!mp_ui_markup_focused_source(NULL, ui) && !mp_ui_markup_focused_source(s.markup, NULL));
  press(ui, &s, MP_UI_ACT_RIGHT);
  CHECK(s.host.selected_game == 1);
  press(ui, &s, MP_UI_ACT_ACCEPT); /* item.action: the item's action goes to the host */
  CHECK(!strcmp(s.host.last_action, "launch") && !strcmp(s.host.last_source, "home.games") && s.host.last_index == 1);
  press(ui, &s, MP_UI_ACT_DOWN); /* explicit: games -> consoles */
  CHECK(focused(ui, s.markup, "consoles"));
  CHECK(!strcmp(mp_ui_markup_focused_source(s.markup, ui), "home.consoles"));
  press(ui, &s, MP_UI_ACT_RIGHT);
  press(ui, &s, MP_UI_ACT_RIGHT); /* item 2 is disabled: skipped */
  CHECK(s.host.selected_console == 3);
  press(ui, &s, MP_UI_ACT_RIGHT);
  press(ui, &s, MP_UI_ACT_RIGHT); /* at the end of a 5-item row without wrap: not taken */
  CHECK(s.host.selected_console == 4);
  press(ui, &s, MP_UI_ACT_UP); /* a grid row up first (4 columns: item 4 -> 0), as v1 */
  CHECK(s.host.selected_console == 0 && focused(ui, s.markup, "consoles"));
  press(ui, &s, MP_UI_ACT_UP); /* then explicit up: games */
  CHECK(focused(ui, s.markup, "games"));
  press(ui, &s, MP_UI_ACT_UP); /* 2.0.0-pre.21: no declared up: the shelf keeps focus, no spatial move */
  CHECK(focused(ui, s.markup, "games"));
  press(ui, &s, MP_UI_ACT_LEFT);
  CHECK(s.host.selected_game == 0);
  press(ui, &s, MP_UI_ACT_LEFT); /* first card: the shelf leaves Left; explicit left: rail */
  CHECK(focused(ui, s.markup, "rail"));
  { const char *rail = mp_ui_markup_focused_source(s.markup, ui); CHECK(!rail || strcmp(rail, "home.games")); }
  r = box_of(ui, s.markup, "rail");
  CHECK(r.w == 200); /* focus_width, eased */
  CHECK(mp_ui_markup_element(s.markup, "railLabel") != 0);
  press(ui, &s, MP_UI_ACT_UP); /* up: none */
  CHECK(focused(ui, s.markup, "rail"));
  CHECK(mp_ui_markup_focus_source(s.markup, "home.consoles") == 0 && mp_ui_markup_focus_source(s.markup, "nope") == -1);
  mp_ui_invalidate(ui);
  rest(ui, &s);
  CHECK(focused(ui, s.markup, "consoles"));
  CHECK(mp_ui_markup_focus(s.markup, "rail") == 0);
  mp_ui_invalidate(ui);
  rest(ui, &s);
  CHECK(focused(ui, s.markup, "rail"));
  press(ui, &s, MP_UI_ACT_RIGHT); /* `return` (2.0.0-pre.20): back to consoles, where focus came from, not games */
  CHECK(focused(ui, s.markup, "consoles"));
  CHECK(mp_ui_markup_focus(s.markup, "rail") == 0);
  mp_ui_invalidate(ui);
  rest(ui, &s);
  CHECK(focused(ui, s.markup, "rail"));

  /* ---- screens ---- */
  press(ui, &s, MP_UI_ACT_ACCEPT); /* screen:menu */
  CHECK(!strcmp(mp_ui_markup_current_screen(s.markup), "menu"));
  CHECK(focused(ui, s.markup, "menuList"));
  /* fit_rows: 32 px rows with a 4 px gap in what the title and footer leave */
  r = box_of(ui, s.markup, "menuList");
  unsigned rows = (unsigned)(r.h + 4) / 36;
  CHECK(rows >= 6 && rows <= 12);
  for (unsigned i = 0; i < 15; ++i)
    press(ui, &s, MP_UI_ACT_DOWN);
  CHECK(s.host.selected_menu == 15);
  r = box_of(ui, s.markup, "menuFooter");
  CHECK(r.h == 60 && r.y + r.h == H - 16); /* the list did not push the footer */
  /* the selected row is in view: its focus background shows in the list */
  bool lit = false;
  mp_ui_rect list = box_of(ui, s.markup, "menuList");
  for (int y = list.y; y < list.y + list.h && !lit; y += 2)
    lit = px(ui, &s, list.x + 4, y) == host_roles[5];
  CHECK(lit);
  /* 2.0.0-pre.21: Up/Down at a list's end wrap inside it (no declared target), and a held key keeps cycling */
  for (unsigned i = 0; i < 14; ++i)
    press(ui, &s, MP_UI_ACT_DOWN);
  CHECK(s.host.selected_menu == 29);
  press(ui, &s, MP_UI_ACT_DOWN);
  CHECK(s.host.selected_menu == 0 && focused(ui, s.markup, "menuList"));
  press(ui, &s, MP_UI_ACT_UP);
  CHECK(s.host.selected_menu == 29 && focused(ui, s.markup, "menuList"));
  press(ui, &s, MP_UI_ACT_DOWN);
  CHECK(s.host.selected_menu == 0);
  for (unsigned i = 0; i < 15; ++i)
    press(ui, &s, MP_UI_ACT_DOWN);
  CHECK(s.host.selected_menu == 15);
  press(ui, &s, MP_UI_ACT_BACK); /* back: home, focus back on the rail */
  CHECK(!strcmp(mp_ui_markup_current_screen(s.markup), "home"));
  CHECK(focused(ui, s.markup, "rail"));
  press(ui, &s, MP_UI_ACT_RIGHT); /* return: consoles held focus before the rail */
  CHECK(focused(ui, s.markup, "consoles"));
  CHECK(box_of(ui, s.markup, "rail").w == 48); /* eased back */

  /* ---- the host's screen actions (2.0.0-pre.25): open keeps the focused node, back returns to it ---- */
  CHECK(mp_ui_has(MP_UI_FEATURE_MARKUP_SCREENS));
  CHECK(mp_ui_markup_back(s.markup, ui) == -1); /* nothing to go back to */
  CHECK(mp_ui_markup_open(s.markup, ui, "nowhere") == -1);
  CHECK(mp_ui_markup_open(s.markup, ui, "menu") == 0);
  rest(ui, &s);
  CHECK(!strcmp(mp_ui_markup_current_screen(s.markup), "menu"));
  CHECK(focused(ui, s.markup, "menuList"));
  CHECK(mp_ui_markup_back(s.markup, ui) == 0);
  rest(ui, &s);
  CHECK(!strcmp(mp_ui_markup_current_screen(s.markup), "home"));
  CHECK(focused(ui, s.markup, "consoles"));
  CHECK(mp_ui_markup_open(s.markup, ui, "menu") == 0);
  rest(ui, &s);
  press(ui, &s, MP_UI_ACT_BACK); /* Back on the opened screen's node does the same */
  CHECK(!strcmp(mp_ui_markup_current_screen(s.markup), "home"));
  CHECK(focused(ui, s.markup, "consoles"));

  /* ---- host focus and screens, empty collections ---- */
  CHECK(mp_ui_markup_focus(s.markup, "consoles") == 0);
  mp_ui_invalidate(ui);
  rest(ui, &s);
  CHECK(focused(ui, s.markup, "consoles"));
  s.host.games = 0;
  mp_ui_invalidate(ui);
  rest(ui, &s);
  CHECK(mp_ui_markup_element(s.markup, "emptyNote") != 0);
  CHECK(mp_ui_markup_show(s.markup, "empty") == 0);
  mp_ui_invalidate(ui);
  rest(ui, &s);
  CHECK(mp_ui_markup_element(s.markup, "emptyList") != 0);
  CHECK(!focused(ui, s.markup, "emptyList")); /* an empty collection cannot hold focus */
  CHECK(mp_ui_last_error(ui) == 0);

  /* ---- 2.0.0-pre.18 options: reserve_lines, anchor last-line, opacity 0, layer, a wrapping carousel ---- */
  CHECK(mp_ui_has(MP_UI_FEATURE_MARKUP_OPTIONS));
  s.host.games = 11;
  s.host.selected_game = 0;
  CHECK(mp_ui_markup_show(s.markup, "options") == 0);
  mp_ui_invalidate(ui);
  rest(ui, &s);
  mp_ui_rect story = box_of(ui, s.markup, "story"), last = box_of(ui, s.markup, "lastLine");
  CHECK(last.h > 0 && story.h == 2 * last.h); /* no text, two lines kept; the last-line text is one line tall */
  CHECK(last.y == story.y + story.h);
  mp_ui_rect ghost = box_of(ui, s.markup, "ghost"), raised = box_of(ui, s.markup, "raised");
  CHECK(ghost.w == 40 && ghost.y == last.y + last.h); /* laid out */
  CHECK(px(ui, &s, ghost.x + 20, ghost.y + 10) != host_roles[4]); /* not drawn */
  CHECK(raised.y == ghost.y + 20 && px(ui, &s, raised.x + 20, raised.y + 10) == host_roles[4]);
  CHECK(focused(ui, s.markup, "slides"));
  press(ui, &s, MP_UI_ACT_LEFT); /* wrap: from the first game to the last */
  CHECK(s.host.selected_game == 10);
  press(ui, &s, MP_UI_ACT_RIGHT);
  CHECK(s.host.selected_game == 0);
  CHECK(mp_ui_last_error(ui) == 0);

  /* ---- 2.0.0-pre.22/23: on a fresh engine, one step lays the shelf and the focused card's outside frame out with
   * their boxes: a host that renders after one step shows the cards (pre.23) and a whole frame (pre.22) ---- */
  {
    mp_ui *fresh = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = W, .height = H});
    CHECK(fresh);
    CHECK(mp_ui_markup_show(s.markup, "home") == 0);
    CHECK(mp_ui_markup_focus(s.markup, "games") == 0);
    mp_ui_set_external_pictures(fresh, true);
    mp_ui_step(fresh, declare, &s, now);
    mp_ui_placed_picture placed[32];
    int shown = mp_ui_pictures(fresh, placed, 32), cards = 0;
    for (int i = 0; i < shown && i < 32; ++i)
      cards += placed[i].box.w == 150 || placed[i].box.w == 162; /* the shelf's cards (item 150x100, focused 108 %) */
    CHECK(cards >= 3);
    mp_ui_destroy(fresh);
  }

  mp_ui_destroy(ui);
  mp_ui_markup_free(s.markup);
  return 0;
}
