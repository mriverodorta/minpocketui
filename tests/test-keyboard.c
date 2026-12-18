/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* TextField and its Keyboard through the public API: typing, accents on a held A, suggestions, X delete with repeat,
 * R2 space, L/R layouts, the PIN pad, text focus, selection with copy and paste, validate, cancel, help and the
 * release of hold gestures without host timers. */
#include <minpocket/ui/ui.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);                                         \
      return 1;                                                                                                        \
    }                                                                                                                  \
  } while (0)

typedef struct model {
  char text[64];
  uint8_t kind;
  int commits;
  bool reject; /* validate refuses "bad" */
  bool select_all; /* the field opens with its text selected */
} model;

static const char *validate(void *user, const char *text) {
  model *m = user;
  return m->reject && !strcmp(text, "bad") ? "Not allowed" : NULL;
}

static void declare(mp_ui *ui, void *user) {
  model *m = user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG) {
    if (mp_ui_text_field(ui, "name", "Name", m->text, sizeof(m->text),
                         &(mp_ui_text_field_props){.size = sizeof(mp_ui_text_field_props), .kind = m->kind,
                                                   .validate = validate, .user = m, .select_all = m->select_all}))
      m->commits++;
  }
}

static uint64_t now = 1000000;
static mp_ui *ui;
static model m;

static void step(uint64_t advance_us) {
  now += advance_us;
  mp_ui_step(ui, declare, &m, now);
}

static void down(mp_ui_action a) {
  now += 1000;
  mp_ui_input(ui, a, true, now);
  mp_ui_step(ui, declare, &m, now);
}

static void up(mp_ui_action a) {
  now += 1000;
  mp_ui_input(ui, a, false, now);
  mp_ui_step(ui, declare, &m, now);
}

static void tap(mp_ui_action a) {
  down(a);
  up(a);
}

/* Holds a button for ms milliseconds, stepping when the engine asks to. */
static void hold(mp_ui_action a, unsigned ms) {
  down(a);
  uint64_t end = now + (uint64_t)ms * 1000u;
  while (now < end) {
    int64_t due = mp_ui_step(ui, declare, &m, now);
    uint64_t wait = due >= 0 && due < 10000 ? (uint64_t)due + 1 : 10000;
    now = now + wait < end ? now + wait : end;
    mp_ui_step(ui, declare, &m, now);
  }
  up(a);
}

static void settle(void) {
  for (int i = 0; i < 20; ++i)
    step(33333);
}

static void open_field(const char *text, uint8_t kind) {
  snprintf(m.text, sizeof(m.text), "%s", text);
  m.kind = kind;
  tap(MP_UI_ACT_ACCEPT);
  settle();
}

static int typing(void) {
  m = (model){0};
  ui = mp_ui_create(&(mp_ui_config){.width = 960, .height = 720});
  CHECK(ui);
  settle();
  /* q (no accents) types on press; the suggestions then take the first direction, a second one moves. */
  open_field("", MP_UI_TEXT_PLAIN);
  tap(MP_UI_ACT_ACCEPT);
  tap(MP_UI_ACT_RIGHT); /* highlights a suggestion */
  tap(MP_UI_ACT_RIGHT); /* within 280 ms: moves to w */
  tap(MP_UI_ACT_ACCEPT);
  tap(MP_UI_ACT_R2);
  tap(MP_UI_ACT_MENU);
  CHECK(m.commits == 1 && !strcmp(m.text, "qw "));
  /* a: a tap types it when A is released; held, its accents open; Right and A take the second one. */
  open_field("", MP_UI_TEXT_PLAIN);
  tap(MP_UI_ACT_DOWN); /* a */
  tap(MP_UI_ACT_ACCEPT);
  step(600000);
  CHECK(m.commits == 1);
  hold(MP_UI_ACT_ACCEPT, 450);
  tap(MP_UI_ACT_RIGHT);
  tap(MP_UI_ACT_ACCEPT);
  tap(MP_UI_ACT_MENU);
  CHECK(m.commits == 2 && !strcmp(m.text, "a\xc3\xa0")); /* "aà" */
  /* X deletes one character; held, it repeats after 375 ms every 65 ms. */
  open_field("abcdefghij", MP_UI_TEXT_PLAIN);
  tap(MP_UI_ACT_SECONDARY);
  hold(MP_UI_ACT_SECONDARY, 375 + 65 * 2 + 20); /* press, then 375, 440 and 505 ms */
  tap(MP_UI_ACT_MENU);
  CHECK(m.commits == 3 && !strcmp(m.text, "abcde"));
  /* L/R cycle the layouts: R once is upper case, twice numbers (7 at the first key); L from lower case is symbols. */
  open_field("", MP_UI_TEXT_PLAIN);
  tap(MP_UI_ACT_PAGE_NEXT);
  tap(MP_UI_ACT_ACCEPT);
  tap(MP_UI_ACT_PAGE_NEXT);
  tap(MP_UI_ACT_ACCEPT);
  tap(MP_UI_ACT_PAGE_PREV);
  tap(MP_UI_ACT_PAGE_PREV);
  tap(MP_UI_ACT_PAGE_PREV);
  tap(MP_UI_ACT_ACCEPT);
  tap(MP_UI_ACT_MENU);
  CHECK(m.commits == 4 && !strcmp(m.text, "Q7!"));
  /* B cancels: the text is unchanged and nothing is committed. */
  open_field("keep", MP_UI_TEXT_PLAIN);
  tap(MP_UI_ACT_ACCEPT);
  tap(MP_UI_ACT_BACK);
  settle();
  CHECK(m.commits == 4 && !strcmp(m.text, "keep"));
  /* The row has focus again: Accept reopens the keyboard. */
  open_field("keep", MP_UI_TEXT_PLAIN);
  tap(MP_UI_ACT_MENU);
  CHECK(m.commits == 5 && !strcmp(m.text, "keep"));
  mp_ui_destroy(ui);
  return 0;
}

static int pin_and_validate(void) {
  m = (model){0};
  ui = mp_ui_create(&(mp_ui_config){.width = 960, .height = 720});
  CHECK(ui);
  settle();
  /* The PIN pad: 7, R2 (no space), L (no layout change), 7 again. */
  open_field("12", MP_UI_TEXT_PIN);
  tap(MP_UI_ACT_ACCEPT);
  tap(MP_UI_ACT_R2);
  tap(MP_UI_ACT_PAGE_NEXT);
  tap(MP_UI_ACT_ACCEPT);
  tap(MP_UI_ACT_MENU);
  CHECK(m.commits == 1 && !strcmp(m.text, "1277"));
  /* validate keeps the keyboard open with its message; a fix then commits. */
  m.reject = true;
  open_field("bad", MP_UI_TEXT_PLAIN);
  tap(MP_UI_ACT_MENU);
  CHECK(m.commits == 1 && !strcmp(m.text, "bad"));
  tap(MP_UI_ACT_SECONDARY); /* "ba" */
  tap(MP_UI_ACT_MENU);
  CHECK(m.commits == 2 && !strcmp(m.text, "ba"));
  mp_ui_destroy(ui);
  return 0;
}

/* 2.14.1: a field that opens with its whole text selected (a device name) draws the selection as tall as its text,
 * inside the field: no layout issue. */
static int opens_selected(void) {
  m = (model){.select_all = true};
  ui = mp_ui_create(&(mp_ui_config){.width = 960, .height = 720});
  CHECK(ui);
  settle();
  open_field("a-device-name-of-sixty-three-letters-digits-and-hyphens-0123456", MP_UI_TEXT_PLAIN);
  CHECK(mp_ui_layout_issues(ui, NULL, 0) == 0);
  mp_ui_destroy(ui);
  ui = NULL;
  return 0;
}

static int selection(void) {
  m = (model){0};
  ui = mp_ui_create(&(mp_ui_config){.width = 960, .height = 720});
  CHECK(ui);
  settle();
  /* L2 tap: text focus; Left moves the cursor; X there deletes a word. */
  open_field("one two", MP_UI_TEXT_PLAIN);
  tap(MP_UI_ACT_L2);
  tap(MP_UI_ACT_LEFT);
  step(400000);
  tap(MP_UI_ACT_LEFT);
  step(400000);
  tap(MP_UI_ACT_LEFT); /* before "two" */
  step(400000);
  tap(MP_UI_ACT_SECONDARY); /* deletes "one " */
  tap(MP_UI_ACT_MENU);
  CHECK(m.commits == 1 && !strcmp(m.text, "two"));
  /* L2 held: select two characters with Left, A copies; released, the cursor goes to the end; held again, B pastes. */
  open_field("abc", MP_UI_TEXT_PLAIN);
  down(MP_UI_ACT_L2);
  step(350000);
  tap(MP_UI_ACT_LEFT);
  tap(MP_UI_ACT_LEFT);
  tap(MP_UI_ACT_ACCEPT); /* copies "bc" */
  up(MP_UI_ACT_L2);
  down(MP_UI_ACT_L2);
  step(350000);
  tap(MP_UI_ACT_BACK); /* pastes at the cursor */
  up(MP_UI_ACT_L2); /* back to the keys */
  tap(MP_UI_ACT_MENU);
  CHECK(m.commits == 2 && !strcmp(m.text, "abcbc"));
  /* The clipboard outlives the keyboard: paste into another opening; Y cuts. */
  open_field("xy", MP_UI_TEXT_PLAIN);
  down(MP_UI_ACT_L2);
  step(350000);
  tap(MP_UI_ACT_BACK);
  tap(MP_UI_ACT_LEFT);
  tap(MP_UI_ACT_INFO); /* cuts "c" */
  up(MP_UI_ACT_L2);
  tap(MP_UI_ACT_MENU);
  CHECK(m.commits == 3 && !strcmp(m.text, "xyb"));
  /* Select opens the help; while it is open, A types nothing and B closes it. */
  open_field("", MP_UI_TEXT_PASSWORD);
  tap(MP_UI_ACT_SELECT);
  tap(MP_UI_ACT_RIGHT);
  tap(MP_UI_ACT_ACCEPT);
  tap(MP_UI_ACT_BACK);
  tap(MP_UI_ACT_ACCEPT); /* q */
  hold(MP_UI_ACT_SELECT, 400); /* reveal, then hide: no help */
  tap(MP_UI_ACT_ACCEPT);
  tap(MP_UI_ACT_MENU);
  CHECK(m.commits == 4 && !strcmp(m.text, "qq"));
  mp_ui_destroy(ui);
  return 0;
}

/* Renders every state once (and under ASan, reads nothing freed). */
static int rendering(void) {
  m = (model){0};
  ui = mp_ui_create(&(mp_ui_config){.width = 960, .height = 720});
  uint32_t *pixels = calloc(960 * 720, sizeof(*pixels));
  CHECK(ui && pixels);
  mp_ui_target target = {.size = sizeof(target), .pixels = pixels, .width = 960, .height = 720, .stride = 960};
  settle();
  open_field("hello world, a long line of text that scrolls past the end of the box", MP_UI_TEXT_PLAIN);
  CHECK(mp_ui_render(ui, &target, NULL, 0) >= 0);
  tap(MP_UI_ACT_ACCEPT);
  CHECK(mp_ui_render(ui, &target, NULL, 0) >= 0); /* suggestions */
  tap(MP_UI_ACT_DOWN);
  tap(MP_UI_ACT_DOWN);
  hold(MP_UI_ACT_ACCEPT, 450);
  CHECK(mp_ui_render(ui, &target, NULL, 0) >= 0); /* accent picker */
  tap(MP_UI_ACT_BACK);
  down(MP_UI_ACT_L2);
  step(350000);
  tap(MP_UI_ACT_LEFT);
  CHECK(mp_ui_render(ui, &target, NULL, 0) >= 0); /* selection */
  up(MP_UI_ACT_L2);
  for (int page = 0; page < 5; ++page) {
    if (page == 0)
      tap(MP_UI_ACT_SELECT);
    else
      tap(MP_UI_ACT_RIGHT);
    settle();
    CHECK(mp_ui_render(ui, &target, NULL, 0) >= 0);
  }
  tap(MP_UI_ACT_BACK);
  tap(MP_UI_ACT_BACK);
  settle();
  CHECK(mp_ui_render(ui, &target, NULL, 0) >= 0);
  CHECK(mp_ui_last_error(ui) == 0);
  free(pixels);
  mp_ui_destroy(ui);
  return 0;
}

int main(void) {
  CHECK(mp_ui_has(MP_UI_FEATURE_TEXT_INPUT));
  if (typing() || pin_and_validate() || opens_selected() || selection() || rendering())
    return 1;
  puts("keyboard: typing, accents, suggestions, delete repeat, layouts, PIN, validate, cancel, selection, clipboard, "
       "help and reveal passed");
  return 0;
}
