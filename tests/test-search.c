/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Search (2.7.0, MP_UI_FEATURE_SEARCH): the floating keyboard edits the screen's text live and reports Start and B;
 * the media list declares only the rows in view, wraps Up/Down, pages and accepts; the search input is drawn. */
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

static char text[8];
static bool shown = true;
static int events[5];
static unsigned count = 1000, focused, calls, lowest, highest, accepted;
static mp_ui_id list_id, input_id;
static bool focus_list;

static void row(mp_ui *ui, unsigned index, mp_ui_media_row *r, void *user) {
  (void)ui, (void)user;
  calls++;
  if (index < lowest)
    lowest = index;
  if (index > highest)
    highest = index;
  r->title = index % 2 ? "Short" : "A title long enough to need a second line on a banner row of the list";
  r->detail = "Detail";
  r->brief = "GBA / 2002";
  r->heading = index % 3 ? NULL : "A heading\nwith a second line far too long to fit beside the large thumbnail of a row";
}

static void declare(mp_ui *ui, void *user) {
  (void)user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG) {
    input_id = mp_ui_id_of(ui, "input", 0);
    mp_ui_search_input(ui, "input", text,
                       &(mp_ui_search_input_props){.size = sizeof(mp_ui_search_input_props), .active = shown,
                                                   .count = (int)count, .placeholder = "Search"});
    list_id = mp_ui_id_of(ui, "list", 0);
    if (mp_ui_media_list(ui, "list", count, &focused, row, NULL,
                         &(mp_ui_media_list_props){.size = sizeof(mp_ui_media_list_props), .accept = "Play",
                                                   .pages = MP_UI_LIST_PAGES_SHOULDERS}))
      accepted++;
    int e = mp_ui_keyboard(ui, "keyboard", &shown, text, sizeof(text), NULL);
    events[e]++;
    if (e == MP_UI_KEYBOARD_CONFIRMED || focus_list)
      mp_ui_focus(ui, list_id);
    focus_list = false;
  }
}

static uint64_t now = 1000000;

static void step(mp_ui *ui, int n) {
  for (int i = 0; i < n; ++i)
    mp_ui_step(ui, declare, NULL, now += 33333);
}

static void press(mp_ui *ui, mp_ui_action a) {
  mp_ui_input(ui, a, true, now += 1000);
  mp_ui_step(ui, declare, NULL, now);
  mp_ui_input(ui, a, false, now += 1000);
  mp_ui_step(ui, declare, NULL, now);
}

int main(void) {
  CHECK(mp_ui_has(MP_UI_FEATURE_SEARCH));
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 960, .height = 720});
  CHECK(ui);
  step(ui, 10);

  /* The keyboard holds focus: A types the focused key (q) into the screen's buffer at once, X deletes it. */
  press(ui, MP_UI_ACT_ACCEPT);
  step(ui, 2);
  CHECK(!strcmp(text, "q") && events[MP_UI_KEYBOARD_CHANGED] == 1);
  press(ui, MP_UI_ACT_SECONDARY);
  CHECK(!text[0] && events[MP_UI_KEYBOARD_CHANGED] == 2);
  /* The buffer holds 7 bytes: an eighth letter is refused. */
  for (int i = 0; i < 9; ++i)
    press(ui, MP_UI_ACT_ACCEPT);
  step(ui, 2);
  CHECK(strlen(text) == 7);
  /* The screen changes its text: the keyboard takes it and edits at its end. */
  strcpy(text, "ab");
  mp_ui_invalidate(ui);
  step(ui, 2);
  press(ui, MP_UI_ACT_SECONDARY);
  CHECK(!strcmp(text, "a"));
  /* L2 does nothing here (no text focus), so A still types. */
  press(ui, MP_UI_ACT_L2);
  step(ui, 12);
  press(ui, MP_UI_ACT_ACCEPT);
  step(ui, 2);
  CHECK(!strcmp(text, "aq"));

  /* Start: confirmed, hidden, and the screen focuses its list in the same declaration. */
  press(ui, MP_UI_ACT_MENU);
  CHECK(events[MP_UI_KEYBOARD_CONFIRMED] == 1 && !shown);
  step(ui, 20);
  CHECK(mp_ui_focused(ui) == list_id);

  /* Only the rows in view are declared, from the first. */
  calls = 0, lowest = ~0u, highest = 0;
  mp_ui_invalidate(ui);
  step(ui, 1);
  CHECK(calls > 0 && calls <= 8 && lowest == 0 && highest < 8);
  /* Up on the first row wraps to the last; Down there wraps to the first. */
  press(ui, MP_UI_ACT_UP);
  CHECK(focused == count - 1);
  step(ui, 10);
  calls = 0, lowest = ~0u, highest = 0;
  mp_ui_invalidate(ui);
  step(ui, 1);
  CHECK(lowest > count - 9 && highest == count - 1 && calls <= 8);
  press(ui, MP_UI_ACT_DOWN);
  CHECK(focused == 0);
  press(ui, MP_UI_ACT_PAGE_NEXT);
  CHECK(focused >= 3 && focused <= 6);
  press(ui, MP_UI_ACT_ACCEPT);
  CHECK(accepted == 1);

  /* B on the keyboard: cancelled, the text kept, focus back where it was. */
  shown = true;
  mp_ui_invalidate(ui);
  step(ui, 10);
  CHECK(mp_ui_focused(ui) != list_id);
  press(ui, MP_UI_ACT_BACK);
  CHECK(events[MP_UI_KEYBOARD_CANCELLED] == 1 && !shown && !strcmp(text, "aq"));
  step(ui, 20);
  CHECK(mp_ui_focused(ui) == list_id);

  /* An empty list keeps *focused at 0 and asks for no rows. */
  count = 0;
  focused = 5;
  calls = 0;
  mp_ui_invalidate(ui);
  step(ui, 2);
  CHECK(focused == 0 && calls == 0);
  mp_ui_rect box;
  CHECK(mp_ui_element_box(ui, input_id, &box) == 0 && box.h == 64);
  mp_ui_destroy(ui);
  printf("search: ok\n");
  return 0;
}
