/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Layout check (2.11.0, MP_UI_FEATURE_LAYOUT_CHECK) and the step page's fixed frame: the worst case of a step page
 * (header, clock and date side by side, busy dots, status, twelve rows) keeps its footer fixed at the bottom of the
 * 960x720 screen while focus walks every row, each focused row in view and no layout issue at any step; and the check
 * reports content pushed out of a box, off the screen, or over a sibling; a list in a scrolling body keeps to the
 * body's room when a hint appears above it (2.12.0); text limited to a number of lines and cut without an ellipsis is
 * cut text, and a drawer of facts taller than it scrolls with Up and Down (2.17.0). */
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

enum { ROWS = 12 };
static int scene;
static mp_ui_id row_id[ROWS];

static bool keys = true;
static int text_mode; /* scene 5: 0 cut without an ellipsis, 1 with one, 2 clipped on purpose */
static uint8_t text_side; /* scene 7: the text's alignment */
static unsigned zone_focus = 12;
static void zone_row(mp_ui *ui, unsigned index, void *user) {
  (void)user;
  mp_ui_list_item(ui, &(mp_ui_list_item_props){.size = sizeof(mp_ui_list_item_props),
                                               .title = "America/Argentina/Buenos_Aires",
                                               .detail = index == 12 ? "Current" : NULL});
}

static void declare(mp_ui *ui, void *user) {
  (void)user;
  if (scene == 0) {
    static const mp_ui_step_line lines[] = {{"10:42 PM", MP_UI_T_MD, MP_UI_C_FG},
                                            {"2026-12-17", MP_UI_T_MD, MP_UI_C_INFO},
                                            {"Getting the time from the network", MP_UI_T_SM, MP_UI_C_FG_MUTED},
                                            {"Not connected: turn this off to set the time by hand", MP_UI_T_SM,
                                             MP_UI_C_FG_MUTED}};
    mp_ui_step_event ev;
    MP_UI_STEP_PAGE(ui, "page", ev, .title = "Date & time with a long title that does not fit the header",
                    .icon = MP_UI_ICON_GLOBE, .busy = true, .lines = lines, .line_count = 4, .lines_beside = 2,
                    .status = "Status line", .body = true, .steps = 4, .step = 1, .back = "Back", .info = "Help") {
      for (unsigned i = 0; i < ROWS; ++i) {
        char key[8];
        snprintf(key, sizeof key, "r%u", i);
        row_id[i] = mp_ui_id_of(ui, key, 0);
        mp_ui_nav_row(ui, key, "Row with a label", "and a long detail value", NULL);
      }
    }
    (void)ev;
  } else if (scene == 1) { /* a painted box of 100 px holding 200 px of rows: outside its parent */
    MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
      MP_UI_COL(ui, "panel", .w = MP_UI_PX(200), .h = MP_UI_PX(100), .bg = MP_UI_C_SURFACE) {
        for (unsigned i = 0; i < 5; ++i)
          mp_ui_open(ui, "row", i, &(mp_ui_style){.size = sizeof(mp_ui_style), .w = MP_UI_GROW(1), .h = MP_UI_PX(40),
                                                  .bg = MP_UI_C_FG}),
              mp_ui_close(ui);
      }
    }
  } else if (scene == 3) { /* a search list under a field: the legend comes back when the keyboard closes */
    MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .gap = MP_UI_SP_3,
              .pb = MP_UI_SP_8) {
      MP_UI_ROW(ui, "header", .w = MP_UI_GROW(1), .h = MP_UI_PX(52)) {}
      MP_UI_ROW(ui, "field", .w = MP_UI_GROW(1), .px = MP_UI_SP_6) {
        mp_ui_search_input(ui, "input", "",
                           &(mp_ui_search_input_props){.size = sizeof(mp_ui_search_input_props), .active = keys,
                                                       .count = 400});
      }
      MP_UI_COL(ui, "box", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .px = MP_UI_SP_6) {
        mp_ui_list(ui, "zones", 400, &zone_focus, zone_row, NULL,
                   &(mp_ui_list_props){.size = sizeof(mp_ui_list_props), .accept = "Choose"});
      }
      if (!keys)
        mp_ui_legend_bar(ui, "legend", NULL);
    }
  } else if (scene == 4) { /* 2.12.0: a list in the step page's scrolling body, an error appears above it */
    static const mp_ui_step_line error[] = {
        {"Could not join the network: the password was not accepted by the access point after several tries; check "
         "it and try again please now",
         MP_UI_T_MD, MP_UI_C_DANGER}};
    mp_ui_step_event ev;
    MP_UI_STEP_PAGE(ui, "page", ev, .title = "Wi-Fi", .icon = MP_UI_ICON_WIFI, .lines = error,
                    .line_count = keys ? 0 : 1, .body = true, .steps = 4, .step = 0, .back = "Back") {
      mp_ui_list(ui, "networks", 48, &zone_focus, zone_row, NULL,
                 &(mp_ui_list_props){.size = sizeof(mp_ui_list_props), .accept = "Select"});
    }
    (void)ev;
  } else if (scene == 5) { /* 2.17.0: a text of at most two lines holding four lines of words */
    MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
      MP_UI_COL(ui, "box", .w = MP_UI_PX(200)) {
        mp_ui_text(ui, "t", "Words that need four lines or more in a box this narrow, so two are not enough",
                   &(mp_ui_style){.size = sizeof(mp_ui_style), .lines = 2,
                                  .overflow = text_mode == 1 ? MP_UI_OVERFLOW_ELLIPSIS : MP_UI_OVERFLOW_CLIP,
                                  .clip = text_mode == 2});
      }
    }
  } else if (scene == 7) { /* 2.21.1: wrapped text with a word wider than its box, at each alignment */
    MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
      MP_UI_COL(ui, "box", .w = MP_UI_PX(560), .align = (uint8_t)text_side) {
        mp_ui_text(ui, "t", "Put the folder MinPocket-Backup/20261221-182214 back",
                   &(mp_ui_style){.size = sizeof(mp_ui_style), .type = MP_UI_T_SM, .lines = 6, .text_align = text_side,
                                  .overflow = text_mode ? MP_UI_OVERFLOW_ELLIPSIS : MP_UI_OVERFLOW_CLIP});
      }
    }
  } else if (scene == 6) { /* 2.17.0: a drawer of twenty facts, nothing in it takes focus */
    static bool open = true;
    MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
      if (mp_ui_drawer_begin(ui, "d", &open, NULL)) {
        for (unsigned i = 0; i < 20; ++i)
          mp_ui_info_field(ui, "field", i, "Note", "Saved on 6 Dec 2026 at 21:14, 14 minutes played");
        mp_ui_drawer_end(ui);
      }
    }
  } else { /* rows past the screen push a footer off it */
    MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
      for (unsigned i = 0; i < 20; ++i)
        mp_ui_open(ui, "row", i, &(mp_ui_style){.size = sizeof(mp_ui_style), .w = MP_UI_GROW(1), .h = MP_UI_PX(40),
                                                .bg = MP_UI_C_FG}),
            mp_ui_close(ui);
      MP_UI_ROW(ui, "footer", .w = MP_UI_GROW(1), .h = MP_UI_PX(40), .bg = MP_UI_C_SURFACE) {}
    }
  }
}

static void step(mp_ui *ui, uint64_t *now) {
  int64_t due = mp_ui_step(ui, declare, NULL, *now += 33333);
  for (int i = 0; i < 40 && due != MP_UI_IDLE && due < 400000; ++i)
    due = mp_ui_step(ui, declare, NULL, *now += (uint64_t)(due > 0 ? due : 1));
}

static int issues(mp_ui *ui, const char *when) {
  mp_ui_layout_issue list[8];
  int n = mp_ui_layout_issues(ui, list, 8);
  for (int i = 0; i < n && i < 8; ++i)
    fprintf(stderr, "%s: kind %u %s box %d,%d %dx%d\n", when, list[i].kind, list[i].path, list[i].box.x, list[i].box.y,
            list[i].box.w, list[i].box.h);
  return n;
}

int main(void) {
  CHECK(mp_ui_has(MP_UI_FEATURE_LAYOUT_CHECK));
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 960, .height = 720});
  CHECK(ui);
  uint64_t now = 1000000;
  for (int i = 0; i < 3; ++i)
    step(ui, &now);
  mp_ui_id page = mp_ui_id_of(ui, "page", 0);
  mp_ui_id footer = mp_ui_id_child(page, "footer", 0), middle = mp_ui_id_child(page, "middle", 0);
  mp_ui_id body = mp_ui_id_child(middle, "body", 0);
  mp_ui_rect foot0, mid, bod, r;
  CHECK(mp_ui_element_box(ui, footer, &foot0) == 0 && mp_ui_element_box(ui, body, &bod) == 0);
  CHECK(mp_ui_element_box(ui, middle, &mid) == 0);
  CHECK(foot0.y + foot0.h == 720 && mid.y + mid.h <= foot0.y); /* the footer at the bottom, nothing over it */
  CHECK(bod.h > 0 && bod.y + bod.h <= foot0.y);
  CHECK(issues(ui, "worst case") == 0);
  /* clock and date side by side: the date starts right of the clock, on the same row */
  mp_ui_id column = mp_ui_id_child(middle, "column", 0), beside = mp_ui_id_child(column, "beside", 0);
  mp_ui_rect clock, date;
  CHECK(mp_ui_element_box(ui, mp_ui_id_child(beside, "line", 0), &clock) == 0);
  CHECK(mp_ui_element_box(ui, mp_ui_id_child(beside, "line", 1), &date) == 0);
  CHECK(date.x >= clock.x + clock.w && date.y < clock.y + clock.h && clock.y < date.y + date.h);
  /* walk every row down and back up: the footer never moves, the focused row is always in the body, no issue */
  for (int pass = 0; pass < 2; ++pass)
    for (unsigned i = 0; i < ROWS; ++i) {
      unsigned want = pass == 0 ? i : ROWS - 1 - i;
      if (mp_ui_focused(ui) != row_id[want]) {
        int at = -1;
        for (unsigned k = 0; k < ROWS; ++k)
          if (mp_ui_focused(ui) == row_id[k])
            at = (int)k;
        fprintf(stderr, "pass %d: focus on row %d, want %u (page %d body %d middle %d)\n", pass, at, want,
                mp_ui_focused(ui) == page, mp_ui_focused(ui) == body, mp_ui_focused(ui) == middle);
      }
      CHECK(mp_ui_focused(ui) == row_id[want]);
      CHECK(mp_ui_element_box(ui, footer, &r) == 0 && r.y == foot0.y && r.h == foot0.h);
      CHECK(mp_ui_element_box(ui, row_id[want], &r) == 0 && r.y >= bod.y && r.y + r.h <= bod.y + bod.h);
      CHECK(issues(ui, "walk") == 0);
      if (i + 1 < ROWS) {
        mp_ui_action a = pass == 0 ? MP_UI_ACT_DOWN : MP_UI_ACT_UP;
        mp_ui_input(ui, a, true, now += 1000); /* a tap: released before the key repeats */
        mp_ui_step(ui, declare, NULL, now += 1000);
        mp_ui_input(ui, a, false, now += 1000);
        for (int k = 0; k < 10; ++k) /* let the scroll settle */
          step(ui, &now);
      }
    }
  mp_ui_destroy(ui);

  /* the check itself */
  mp_ui_layout_issue list[4];
  scene = 1;
  ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 960, .height = 720});
  step(ui, &now);
  int n = mp_ui_layout_issues(ui, list, 4);
  CHECK(n >= 1 && list[0].kind == MP_UI_LAYOUT_OUTSIDE_PARENT && list[0].size == sizeof list[0]);
  CHECK(strstr(list[0].path, "root/panel/row#") != NULL);
  mp_ui_destroy(ui);
  scene = 2;
  ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 960, .height = 720});
  step(ui, &now);
  n = mp_ui_layout_issues(ui, list, 4);
  CHECK(n == 1 && list[0].kind == MP_UI_LAYOUT_OUTSIDE_SCREEN && !strcmp(list[0].path, "root"));
  CHECK(mp_ui_layout_issues(ui, NULL, 0) == 1);
  mp_ui_destroy(ui);

  /* a list shrinks to the room left when a legend comes back under it, its focused row whole (2.11.0) */
  scene = 3;
  ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 960, .height = 720});
  for (int i = 0; i < 4; ++i)
    step(ui, &now);
  CHECK(issues(ui, "keyboard") == 0);
  keys = false;
  mp_ui_invalidate(ui);
  for (int i = 0; i < 4; ++i)
    step(ui, &now);
  CHECK(issues(ui, "results") == 0);
  mp_ui_id box = mp_ui_id_child(mp_ui_id_of(ui, "root", 0), "box", 0);
  mp_ui_id rows = mp_ui_id_child(mp_ui_id_child(box, "zones", 0), "rows", 0);
  mp_ui_rect area, here, legend;
  CHECK(mp_ui_element_box(ui, rows, &area) == 0);
  CHECK(mp_ui_element_box(ui, mp_ui_id_child(rows, "row", zone_focus), &here) == 0);
  CHECK(mp_ui_element_box(ui, mp_ui_id_child(mp_ui_id_of(ui, "root", 0), "legend", 0), &legend) == 0);
  if (!(here.y >= area.y && here.y + here.h <= area.y + area.h))
    fprintf(stderr, "focused row y %d h %d, rows y %d h %d\n", here.y, here.h, area.y, area.h);
  CHECK(here.y >= area.y && here.y + here.h <= area.y + area.h);
  CHECK(area.y + area.h <= legend.y && legend.y + legend.h <= 720);
  mp_ui_destroy(ui);
  /* a list in a scrolling body counts the rows that fit the body, not its own box: when an error appears above it,
   * its rows end inside the body, the focused row whole (2.12.0; a scrolling parent never compresses the list) */
  scene = 4;
  keys = true;
  zone_focus = 0;
  ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 960, .height = 720});
  for (int i = 0; i < 4; ++i)
    step(ui, &now);
  keys = false;
  mp_ui_invalidate(ui);
  step(ui, &now);
  page = mp_ui_id_of(ui, "page", 0);
  body = mp_ui_id_child(mp_ui_id_child(page, "middle", 0), "body", 0);
  mp_ui_rect list_box;
  CHECK(mp_ui_element_box(ui, body, &bod) == 0);
  CHECK(mp_ui_element_box(ui, mp_ui_id_child(body, "networks", 0), &list_box) == 0);
  if (list_box.y < bod.y || list_box.y + list_box.h > bod.y + bod.h)
    fprintf(stderr, "list y %d h %d, body y %d h %d\n", list_box.y, list_box.h, bod.y, bod.h);
  CHECK(list_box.y >= bod.y && list_box.y + list_box.h <= bod.y + bod.h);
  CHECK(issues(ui, "error") == 0);
  mp_ui_destroy(ui);

  /* 2.17.0: a text cut at its line limit is cut text, unless it ends in "..." or asks to be clipped */
  scene = 5;
  for (text_mode = 0; text_mode < 3; ++text_mode) {
    ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 960, .height = 720});
    step(ui, &now);
    n = mp_ui_layout_issues(ui, list, 4);
    if (text_mode == 0)
      CHECK(n == 1 && list[0].kind == MP_UI_LAYOUT_TEXT_CUT && !strcmp(list[0].path, "root/box/t"));
    else
      CHECK(n == 0);
    mp_ui_destroy(ui);
  }

  /* 2.17.0: Down scrolls the drawer's facts until the last is in view, never past it; Up goes back to the top */
  scene = 6;
  ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 960, .height = 720});
  for (int i = 0; i < 4; ++i)
    step(ui, &now);
  mp_ui_id content = mp_ui_id_child(
      mp_ui_id_child(
          mp_ui_id_child(mp_ui_id_child(mp_ui_id_child(mp_ui_id_of(ui, "root", 0), "d", 0), "room", 0), "panel", 0),
          "body", 0),
      "content", 0);
  mp_ui_rect view, first0, first, last;
  CHECK(mp_ui_element_box(ui, content, &view) == 0);
  CHECK(mp_ui_element_box(ui, mp_ui_id_child(content, "field", 0), &first0) == 0);
  CHECK(mp_ui_element_box(ui, mp_ui_id_child(content, "field", 19), &last) == 0 && last.y > view.y + view.h);
  for (int i = 0; i < 60; ++i) {
    mp_ui_input(ui, MP_UI_ACT_DOWN, true, now += 1000);
    mp_ui_input(ui, MP_UI_ACT_DOWN, false, now += 1000);
    step(ui, &now);
  }
  CHECK(mp_ui_element_box(ui, mp_ui_id_child(content, "field", 0), &first) == 0 && first.y < first0.y);
  CHECK(mp_ui_element_box(ui, mp_ui_id_child(content, "field", 19), &last) == 0);
  CHECK(last.y + last.h <= view.y + view.h && last.y + last.h > view.y + view.h - 40); /* the end, not past it */
  for (int i = 0; i < 60; ++i) {
    mp_ui_input(ui, MP_UI_ACT_UP, true, now += 1000);
    mp_ui_input(ui, MP_UI_ACT_UP, false, now += 1000);
    step(ui, &now);
  }
  CHECK(mp_ui_element_box(ui, mp_ui_id_child(content, "field", 0), &first) == 0 && first.y == first0.y);
  CHECK(issues(ui, "drawer") == 0);
  mp_ui_destroy(ui);
  /* 2.21.1: a word wider than the box: cut without an ellipsis it is reported whatever the alignment (centred lines
   * lost their first letters unseen), and with one nothing is */
  scene = 7;
  for (text_side = 0; text_side < 3; ++text_side)
    for (text_mode = 0; text_mode < 2; ++text_mode) {
      ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 960, .height = 720});
      step(ui, &now);
      n = mp_ui_layout_issues(ui, list, 4);
      if (n != !text_mode)
        fprintf(stderr, "wide word: align %u ellipsis %d: %d issues\n", text_side, text_mode, n);
      CHECK(n == !text_mode && (text_mode || list[0].kind == MP_UI_LAYOUT_TEXT_CUT));
      mp_ui_destroy(ui);
    }
  puts("layout-check ok");
  return 0;
}
