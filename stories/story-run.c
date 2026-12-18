/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#include "story-run.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void mp_story__declare(mp_ui *ui, void *user) {
  const mp_story *story = user;
  MP_UI_COL(ui, "story", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG) {
    story->declare(ui, NULL);
  }
}

void mp_story__step_to(mp_story_ctx *c, uint64_t now) {
  c->now = now;
  mp_ui_step(c->ui, mp_story__declare, (void *)c->story, c->now);
}

void mp_story__settle(mp_story_ctx *c) {
  int64_t due = mp_ui_step(c->ui, mp_story__declare, (void *)c->story, c->now);
  for (int i = 0; i < 300 && due != MP_UI_IDLE && due < 500000; ++i) {
    c->now += (uint64_t)(due > 0 ? due : 1);
    due = mp_ui_step(c->ui, mp_story__declare, (void *)c->story, c->now);
  }
}

int mp_story__open_before_script(mp_story_ctx *c, const mp_story *story) {
  memset(c, 0, sizeof *c);
  mp_story__actions_clear();
  c->story = story;
  c->now = 1000000;
  c->ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = story->width, .height = story->height});
  if (!c->ui)
    return -1;
  mp_story__settle(c);
  return 0;
}

int mp_story__open(mp_story_ctx *c, const mp_story *story) {
  if (mp_story__open_before_script(c, story) != 0)
    return -1;
  if (story->script) {
    story->script(c);
    mp_story__settle(c);
  }
  return 0;
}

/* While recording: lists the step and returns true (the caller then does nothing). */
static bool recorded(mp_story_ctx *c, uint8_t kind, mp_ui_action action, unsigned ms) {
  if (!c->steps)
    return false;
  if (c->step_count < c->step_capacity)
    c->steps[c->step_count] = (mp_story_step){.kind = kind, .action = (uint8_t)action, .ms = ms};
  ++c->step_count;
  return true;
}

unsigned mp_story__record(const mp_story *story, mp_story_step *out, unsigned max) {
  if (!story->script)
    return 0;
  mp_story_ctx c = {.story = story, .steps = out, .step_capacity = max};
  story->script(&c);
  return c.step_count;
}

void mp_story__do(mp_story_ctx *c, const mp_story_step *step) {
  mp_ui_action action = (mp_ui_action)step->action;
  switch (step->kind) {
  case MP_STORY_STEP_PRESS: mp_story_press(c, action); break;
  case MP_STORY_STEP_DOWN: mp_story_down(c, action); break;
  case MP_STORY_STEP_UP: mp_story_up(c, action); break;
  case MP_STORY_STEP_HOLD: mp_story_hold(c, action, step->ms); break;
  default: mp_story_wait(c, step->ms); break;
  }
}

void mp_story_down(mp_story_ctx *c, mp_ui_action action) {
  if (recorded(c, MP_STORY_STEP_DOWN, action, 0))
    return;
  c->now += 1000;
  mp_ui_input(c->ui, action, true, c->now);
  mp_story__step_to(c, c->now);
}

void mp_story_up(mp_story_ctx *c, mp_ui_action action) {
  if (recorded(c, MP_STORY_STEP_UP, action, 0))
    return;
  c->now += 1000;
  mp_ui_input(c->ui, action, false, c->now);
  mp_story__step_to(c, c->now);
  mp_story__settle(c);
}

void mp_story_press(mp_story_ctx *c, mp_ui_action action) {
  if (recorded(c, MP_STORY_STEP_PRESS, action, 0))
    return;
  mp_story_down(c, action);
  mp_story_up(c, action);
}

void mp_story_hold(mp_story_ctx *c, mp_ui_action action, unsigned ms) {
  if (recorded(c, MP_STORY_STEP_HOLD, action, ms))
    return;
  mp_story_down(c, action);
  uint64_t end = c->now + (uint64_t)ms * 1000u;
  while (c->now < end)
    mp_story__step_to(c, c->now + 10000 < end ? c->now + 10000 : end);
  mp_story_up(c, action);
}

void mp_story_wait(mp_story_ctx *c, unsigned ms) {
  if (recorded(c, MP_STORY_STEP_WAIT, MP_UI_ACT_NONE, ms))
    return;
  uint64_t end = c->now + (uint64_t)ms * 1000u;
  while (c->now < end)
    mp_story__step_to(c, c->now + 33333 < end ? c->now + 33333 : end);
  mp_story__settle(c);
}

mp_ui *mp_story_ui(mp_story_ctx *c) {
  return c->ui;
}

const mp_story *mp_story__find(const char *id) {
  for (unsigned i = 0; i < mp_story_count; ++i) {
    size_t n = strlen(mp_stories[i].component);
    if (!strncmp(id, mp_stories[i].component, n) && id[n] == '/' && !strcmp(id + n + 1, mp_stories[i].name))
      return &mp_stories[i];
  }
  return NULL;
}

/* ---- inputs (story.h) ---- */

enum { ARG_NONE, ARG_TEXT, ARG_BOOL, ARG_INT, ARG_CHOICE };

typedef struct story_arg {
  char name[32];
  int type;              /* ARG_NONE: set before the story asked for it */
  const char *fallback;  /* ARG_TEXT */
  int number, min, max;  /* the default (bool, int, choice) and an int's range */
  const char *options;   /* ARG_CHOICE */
  bool set;
  char value[256];
} story_arg;

static story_arg args[MP_STORY_MAX_ARGS];
static unsigned arg_count;

void mp_story__args_clear(void) {
  memset(args, 0, sizeof args);
  arg_count = 0;
}

static story_arg *arg_named(const char *name, bool create) {
  for (unsigned i = 0; i < arg_count; ++i)
    if (!strcmp(args[i].name, name))
      return &args[i];
  if (!create || arg_count == MP_STORY_MAX_ARGS || strlen(name) >= sizeof args[0].name)
    return NULL;
  story_arg *a = &args[arg_count++];
  strcpy(a->name, name);
  return a;
}

int mp_story__set_arg(const char *name, const char *value) {
  story_arg *a = arg_named(name, true);
  if (!a || strlen(value) >= sizeof a->value)
    return -1;
  strcpy(a->value, value);
  a->set = true;
  return 0;
}

static story_arg *asked(const char *name, int type) {
  story_arg *a = arg_named(name, true);
  if (a && a->type != ARG_NONE && a->type != type)
    return NULL; /* one name, two kinds: the default wins */
  if (a)
    a->type = type;
  return a;
}

const char *mp_story_text(const char *name, const char *fallback) {
  story_arg *a = asked(name, ARG_TEXT);
  if (!a)
    return fallback;
  a->fallback = fallback;
  return a->set ? a->value : fallback;
}

bool mp_story_bool(const char *name, bool fallback) {
  story_arg *a = asked(name, ARG_BOOL);
  if (!a)
    return fallback;
  a->number = fallback;
  return a->set ? !strcmp(a->value, "true") || !strcmp(a->value, "1") : fallback;
}

int mp_story_int(const char *name, int fallback, int min, int max) {
  story_arg *a = asked(name, ARG_INT);
  if (!a)
    return fallback;
  a->number = fallback;
  a->min = min;
  a->max = max;
  if (!a->set)
    return fallback;
  long v = strtol(a->value, NULL, 10);
  return v < min ? min : v > max ? max : (int)v;
}

/* The index of label in "a|b|c", or -1. */
static int option_index(const char *options, const char *label) {
  size_t n = strlen(label);
  int i = 0;
  for (const char *p = options; *p; ++i) {
    const char *end = strchr(p, '|');
    size_t len = end ? (size_t)(end - p) : strlen(p);
    if (len == n && !strncmp(p, label, n))
      return i;
    if (!end)
      break;
    p = end + 1;
  }
  return -1;
}

int mp_story_choice(const char *name, int fallback, const char *options) {
  story_arg *a = asked(name, ARG_CHOICE);
  if (!a)
    return fallback;
  a->number = fallback;
  a->options = options;
  if (!a->set)
    return fallback;
  int i = option_index(options, a->value);
  if (i < 0 && a->value[0] >= '0' && a->value[0] <= '9')
    i = atoi(a->value);
  int count = 1;
  for (const char *p = options; *p; ++p)
    count += *p == '|';
  return i >= 0 && i < count ? i : fallback;
}

/* Appends to out at *at; false once it does not fit. */
static bool add(char *out, size_t size, size_t *at, const char *text, bool quoted) {
  if (quoted && !add(out, size, at, "\"", false))
    return false;
  for (const char *p = text; *p; ++p) {
    unsigned char ch = (unsigned char)*p;
    char esc[8] = {(char)ch, 0};
    if (quoted && (ch == '"' || ch == '\\'))
      snprintf(esc, sizeof esc, "\\%c", ch);
    else if (quoted && ch < 0x20)
      snprintf(esc, sizeof esc, "\\u%04x", ch);
    size_t n = strlen(esc);
    if (*at + n + 1 >= size)
      return false;
    memcpy(out + *at, esc, n);
    *at += n;
  }
  out[*at] = '\0';
  return !quoted || add(out, size, at, "\"", false);
}

int mp_story__args_json(char *out, size_t size) {
  size_t at = 0;
  bool ok = size > 0 && add(out, size, &at, "[", false);
  static const char *kinds[] = {"", "text", "bool", "int", "choice"};
  for (unsigned i = 0, n = 0; ok && i < arg_count; ++i) {
    const story_arg *a = &args[i];
    if (a->type == ARG_NONE)
      continue;
    char part[96];
    ok = add(out, size, &at, n++ ? ", {\"name\": " : "{\"name\": ", false) && add(out, size, &at, a->name, true);
    snprintf(part, sizeof part, ", \"type\": \"%s\", \"default\": ", kinds[a->type]);
    ok = ok && add(out, size, &at, part, false);
    if (a->type == ARG_TEXT)
      ok = ok && add(out, size, &at, a->fallback ? a->fallback : "", true);
    else {
      snprintf(part, sizeof part, a->type == ARG_BOOL ? (a->number ? "true" : "false") : "%d", a->number);
      ok = ok && add(out, size, &at, part, false);
    }
    if (a->type == ARG_INT) {
      snprintf(part, sizeof part, ", \"min\": %d, \"max\": %d", a->min, a->max);
      ok = ok && add(out, size, &at, part, false);
    }
    if (a->type == ARG_CHOICE) {
      ok = ok && add(out, size, &at, ", \"options\": [", false);
      for (const char *p = a->options, *end; ok && p; p = end ? end + 1 : NULL) {
        end = strchr(p, '|');
        char label[64];
        size_t len = end ? (size_t)(end - p) : strlen(p);
        snprintf(label, sizeof label, "%.*s", (int)(len < sizeof label ? len : sizeof label - 1), p);
        ok = add(out, size, &at, p == a->options ? "" : ", ", false) && add(out, size, &at, label, true);
      }
      ok = ok && add(out, size, &at, "]", false);
    }
    ok = ok && add(out, size, &at, "}", false);
  }
  ok = ok && add(out, size, &at, "]", false);
  return ok ? 0 : -1;
}

/* ---- results (story.h) ---- */

void (*mp_story__on_action)(const char *name, const char *detail);
static mp_story_result results[MP_STORY_MAX_ACTIONS];
static unsigned result_count;

void mp_story__actions_clear(void) {
  result_count = 0;
}

unsigned mp_story__actions(const mp_story_result **first) {
  *first = results;
  return result_count;
}

static void report(const char *name, const char *detail) {
  if (result_count == MP_STORY_MAX_ACTIONS) { /* keep the latest */
    memmove(results, results + 1, sizeof results - sizeof results[0]);
    --result_count;
  }
  mp_story_result *r = &results[result_count++];
  snprintf(r->name, sizeof r->name, "%s", name ? name : "");
  snprintf(r->detail, sizeof r->detail, "%s", detail ? detail : "");
  if (mp_story__on_action)
    mp_story__on_action(r->name, r->detail);
}

void mp_story_action(const char *name, const char *format, ...) {
  char detail[80] = "";
  if (format) {
    va_list list;
    va_start(list, format);
    vsnprintf(detail, sizeof detail, format, list);
    va_end(list);
  }
  report(name, detail);
}

bool mp_story_took(const char *name, bool result) {
  if (result)
    report(name, "");
  return result;
}

int mp_story_event(const char *name, int event, const char *labels) {
  if (event <= 0)
    return event;
  char label[32];
  const char *p = labels ? labels : "";
  for (int i = 1; i < event && p; ++i) {
    p = strchr(p, '|');
    p = p ? p + 1 : NULL;
  }
  if (p && *p) {
    const char *end = strchr(p, '|');
    size_t len = end ? (size_t)(end - p) : strlen(p);
    snprintf(label, sizeof label, "%.*s", (int)(len < sizeof label ? len : sizeof label - 1), p);
  } else
    snprintf(label, sizeof label, "%d", event);
  report(name, label);
  return event;
}
