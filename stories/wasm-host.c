/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* 2.16.0: the stories as a browser module (Emscripten, cross/wasm32-emscripten.ini), for the live Storybook. One story
 * is open at a time. It opens in the state its picture shows (settled, script run), then runs live: the page steps it
 * with its own clock, passes button actions, and copies the frame when it changed.
 *
 *   story_count()                 number of stories
 *   story_info(i)                 JSON of story i (id, component, name, summary, width, height, script)
 *   story_open(id)                0, or -1 (no such story, or no engine)
 *   story_open_before_script(id)  the same, stopped before the story's script, for a page that plays it
 *   story_script()                JSON of the script's steps: [{"kind", "button", "action", "ms"}, ...]
 *   story_script_step(i)          runs step i on the open story as the script would (it settles after a press);
 *                                 0, or -1
 *   story_width(), story_height()
 *   story_step(now_ms)            runs the open story to the page's clock; ms until it needs a step again, -1 = idle
 *   story_input(action, down, now_ms)  a button (mp_ui_action) pressed or released
 *   story_settle()                runs the open story until it is idle in its own time, as a script's press does (the
 *                                 page's frozen-time mode); the page's clock then goes on from there
 *   story_set_arg(name, value)    sets one of the story's inputs (story.h; the Storybook controls): before
 *                                 story_open it applies from the first frame, as mp-ui-stories render NAME=VALUE;
 *                                 after it, the story is declared again at its next step. 0, or -1
 *                                 One module instance runs one story: the inputs and the story's static state start
 *                                 fresh only in a new instance.
 *   story_args()                  JSON of the inputs the open story asks for
 *   story_frame()                 RGBA bytes of the frame (width x height x 4), repainted when something changed
 *   story_frame_changed()         1 when the last story_frame() repainted anything
 *   story_issues()                JSON of the layout check and the engine error
 *
 * Events go to Module.onStoryEvent(kind, name, detail) when the page sets it: "result" for what the story reports
 * (story.h results), "press" for every button pressed, with what took it: the element the engine routed the press
 * to and its legend, else where focus moved, else nothing. That reads the engine's routing state (src/internal.h):
 * this host links the library statically and is built with it, so it needs no public API for it.
 *
 * Times are doubles in milliseconds, so no 64-bit integer crosses into JavaScript. */
#include "story-run.h"

#include "internal.h"

#include <emscripten/emscripten.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static mp_story_ctx live;
static bool opened;
static uint64_t start_us;      /* the engine's clock when the story opened */
static double start_ms = -1;   /* the page's clock at its first step */
static uint32_t *argb;
static uint8_t *rgba;
static bool repainted, painted; /* painted: the buffer holds a frame, else its contents are unknown (age 0) */
static uint32_t painted_frames;  /* mp_ui_stats.frames at the last render: the buffer's age is the steps since */
static char json[16384]; /* JSON answers: a long script lists a few dozen steps */

static uint64_t engine_time(double now_ms) {
  if (start_ms < 0)
    start_ms = now_ms;
  double ms = now_ms - start_ms;
  uint64_t now = start_us + (uint64_t)(ms > 0 ? ms * 1000.0 : 0);
  if (now < live.now) { /* the engine ran ahead (story_settle): the page's clock goes on from there */
    start_us += live.now - now;
    now = live.now;
  }
  return now;
}

/* JSON string body into json at *at (quotes, backslashes and control characters escaped). */
static void put_string(size_t *at, const char *s) {
  for (; s && *s && *at + 8 < sizeof json; ++s) {
    unsigned char ch = (unsigned char)*s;
    if (ch == '"' || ch == '\\')
      *at += (size_t)snprintf(json + *at, sizeof json - *at, "\\%c", ch);
    else if (ch < 0x20)
      *at += (size_t)snprintf(json + *at, sizeof json - *at, "\\u%04x", ch);
    else
      json[(*at)++] = (char)ch;
  }
  json[*at] = '\0';
}

static void put(size_t *at, const char *text) {
  int n = snprintf(json + *at, sizeof json - *at, "%s", text);
  *at += n > 0 && (size_t)n < sizeof json - *at ? (size_t)n : 0;
}

EM_JS(void, js_story_event, (const char *kind, const char *name, const char *detail), {
  if (Module.onStoryEvent)
    Module.onStoryEvent(UTF8ToString(kind), UTF8ToString(name), UTF8ToString(detail));
});

/* While a press is stepped its results wait, so the log reads press first, then what it caused. */
static bool holding;

static void on_result(const char *name, const char *detail) {
  if (!holding)
    js_story_event("result", name, detail);
}

static void release_results(void) {
  const mp_story_result *first;
  unsigned n = mp_story__actions(&first);
  for (unsigned i = 0; i < n; ++i)
    js_story_event("result", first[i].name, first[i].detail);
  holding = false;
}

/* "frame/list/row#3": the element's keys from below the story's own root. */
static void path_of(const mp_ui *ui, int32_t i, char *out, size_t size) {
  const char *parts[24];
  char numbers[24][12];
  int count = 0;
  for (int32_t k = i; k >= 0 && count < 24; k = ui->nodes[k].parent) {
    if (ui->nodes[k].parent < 0)
      break; /* the story's root box */
    parts[count] = ui->nodes[k].key[0] ? ui->nodes[k].key : "?";
    numbers[count][0] = '\0';
    if (ui->nodes[k].index)
      snprintf(numbers[count], sizeof numbers[count], "#%u", (unsigned)ui->nodes[k].index);
    ++count;
  }
  size_t at = 0;
  out[0] = '\0';
  for (int j = count - 1; j >= 0 && at + 1 < size; --j) {
    int n = snprintf(out + at, size - at, "%s%.*s%s", j == count - 1 ? "" : "/", 19, parts[j], numbers[j]);
    at += n > 0 ? (size_t)n : 0;
  }
}

static const char *const button_names[MP_UI_ACT_COUNT_] = {
    "", "Up", "Down", "Left", "Right", "Accept", "Back", "Y", "X", "Start", "L1", "R1", "Select", "L2", "R2"};

/* After a press was stepped: what took it. */
static void log_press(int action, mp_ui_id focus_before) {
  mp_ui *ui = live.ui;
  char path[160], detail[240];
  int32_t node = mp_ui__find_node(ui, ui->deliver_to);
  if (ui->deliver_to && node >= 0) {
    const char *legend = NULL;
    for (int h = 0; h < ui->handler_count; ++h)
      if (ui->handlers[h].node == node && ui->handlers[h].action == action)
        legend = ui->handlers[h].legend;
    path_of(ui, node, path, sizeof path);
    snprintf(detail, sizeof detail, "taken by %s%s%s%s", path, legend ? " (\"" : "", legend ? legend : "",
             legend ? "\")" : "");
  } else if (ui->deliver_to) { /* taken by an element that is gone now (a dialog that closed) */
    int32_t focus = mp_ui__find_node(ui, mp_ui_focused(ui));
    if (focus >= 0)
      path_of(ui, focus, path, sizeof path);
    snprintf(detail, sizeof detail, "taken by an element that closed%s%s", focus >= 0 ? "; focus back on " : "",
             focus >= 0 ? path : "");
  } else if (mp_ui_focused(ui) != focus_before && mp_ui__find_node(ui, mp_ui_focused(ui)) >= 0) {
    path_of(ui, mp_ui__find_node(ui, mp_ui_focused(ui)), path, sizeof path);
    snprintf(detail, sizeof detail, "focus moved to %s", path);
  } else
    snprintf(detail, sizeof detail, "not taken");
  js_story_event("press", button_names[action], detail);
}

EMSCRIPTEN_KEEPALIVE int story_count(void) {
  return (int)mp_story_count;
}

EMSCRIPTEN_KEEPALIVE const char *story_info(int i) {
  if (i < 0 || (unsigned)i >= mp_story_count)
    return "null";
  const mp_story *s = &mp_stories[i];
  size_t at = 0;
  char head[256];
  snprintf(head, sizeof head, "{\"id\": \"%s/%s\", \"component\": \"%s\", \"name\": \"%s\", \"summary\": \"",
           s->component, s->name, s->component, s->name);
  put(&at, head);
  put_string(&at, s->summary);
  snprintf(head, sizeof head, "\", \"width\": %d, \"height\": %d, \"script\": %s}", s->width, s->height,
           s->script ? "true" : "false");
  put(&at, head);
  return json;
}

static void close_story(void) {
  if (opened)
    mp_ui_destroy(live.ui);
  opened = false;
  free(argb);
  free(rgba);
  argb = NULL;
  rgba = NULL;
}

static mp_story_step script[512];
static unsigned script_count;

static int open_story(const char *id, bool run_script) {
  close_story();
  const mp_story *s = id ? mp_story__find(id) : NULL;
  mp_story__on_action = NULL; /* what the story reports while it settles and runs its script stays out of the log */
  script_count = 0;
  if (!s || (run_script ? mp_story__open(&live, s) : mp_story__open_before_script(&live, s)) != 0)
    return -1;
  script_count = mp_story__record(s, script, sizeof script / sizeof script[0]);
  if (script_count > sizeof script / sizeof script[0])
    script_count = sizeof script / sizeof script[0];
  mp_story__on_action = on_result;
  opened = true;
  start_us = live.now;
  start_ms = -1;
  painted = false;
  size_t n = (size_t)s->width * (size_t)s->height;
  argb = calloc(n, sizeof *argb);
  rgba = calloc(n, 4);
  if (!argb || !rgba) {
    close_story();
    return -1;
  }
  return 0;
}

EMSCRIPTEN_KEEPALIVE int story_open(const char *id) {
  return open_story(id, true);
}

EMSCRIPTEN_KEEPALIVE int story_open_before_script(const char *id) {
  return open_story(id, false);
}

EMSCRIPTEN_KEEPALIVE const char *story_script(void) {
  static const char *const kinds[] = {"press", "down", "up", "hold", "wait"};
  size_t at = 0;
  put(&at, "[");
  for (unsigned i = 0; i < script_count; ++i) {
    char part[128];
    unsigned a = script[i].action < MP_UI_ACT_COUNT_ ? script[i].action : 0;
    snprintf(part, sizeof part, "%s{\"kind\": \"%s\", \"button\": \"%s\", \"action\": %u, \"ms\": %u}", i ? ", " : "",
             kinds[script[i].kind < 5 ? script[i].kind : 4], a ? button_names[a] : "", a, script[i].ms);
    put(&at, part);
  }
  put(&at, "]");
  return json;
}

EMSCRIPTEN_KEEPALIVE int story_script_step(int i) {
  if (!opened || i < 0 || (unsigned)i >= script_count)
    return -1;
  const mp_story_step *step = &script[i];
  mp_ui_id focus_before = mp_ui_focused(live.ui);
  live.ui->deliver_to = 0;
  mp_story__actions_clear();
  holding = true;
  mp_story__do(&live, step);
  if (step->kind == MP_STORY_STEP_PRESS || step->kind == MP_STORY_STEP_DOWN || step->kind == MP_STORY_STEP_HOLD)
    log_press(step->action, focus_before);
  release_results();
  return 0;
}

EMSCRIPTEN_KEEPALIVE int story_width(void) {
  return opened ? live.story->width : 0;
}

EMSCRIPTEN_KEEPALIVE int story_height(void) {
  return opened ? live.story->height : 0;
}

EMSCRIPTEN_KEEPALIVE double story_step(double now_ms) {
  if (!opened)
    return -1;
  live.now = engine_time(now_ms);
  int64_t due = mp_ui_step(live.ui, mp_story__declare, (void *)live.story, live.now);
  return due == MP_UI_IDLE ? -1 : (double)due / 1000.0;
}

EMSCRIPTEN_KEEPALIVE int story_set_arg(const char *name, const char *value) {
  if (!name || !value || mp_story__set_arg(name, value) != 0)
    return -1;
  if (opened)
    mp_ui_invalidate(live.ui);
  return 0;
}

EMSCRIPTEN_KEEPALIVE const char *story_args(void) {
  return opened && mp_story__args_json(json, sizeof json) == 0 ? json : "[]";
}

EMSCRIPTEN_KEEPALIVE void story_settle(void) {
  if (opened)
    mp_story__settle(&live);
}

EMSCRIPTEN_KEEPALIVE void story_input(int action, int down, double now_ms) {
  if (!opened || action <= MP_UI_ACT_NONE || action >= MP_UI_ACT_COUNT_)
    return;
  live.now = engine_time(now_ms);
  mp_ui_id focus_before = mp_ui_focused(live.ui);
  live.ui->deliver_to = 0;
  mp_story__actions_clear(); /* the page's log keeps what was reported; the list holds this press's results */
  holding = true;
  mp_ui_input(live.ui, (mp_ui_action)action, down != 0, live.now);
  mp_ui_step(live.ui, mp_story__declare, (void *)live.story, live.now);
  if (down)
    log_press(action, focus_before);
  release_results();
}

EMSCRIPTEN_KEEPALIVE const uint8_t *story_frame(void) {
  repainted = false;
  if (!opened)
    return NULL;
  int w = live.story->width, h = live.story->height;
  /* A press or a settle runs many steps between two frames: the buffer is as old as all of them (an age of 1
   * would repaint only the last step's changes). */
  mp_ui_stats stats = {.size = sizeof stats};
  uint32_t frames = mp_ui_stats_get(live.ui, &stats) == 0 ? stats.frames : 0;
  uint32_t age = frames - painted_frames;
  mp_ui_target target = {.size = sizeof target, .pixels = argb, .width = w, .height = h, .stride = w,
                         .age = painted && frames ? (age ? age : 1u) : 0u};
  painted_frames = frames;
  mp_ui_rect rects[MP_UI_MAX_DAMAGE_RECTS];
  int n = mp_ui_render(live.ui, &target, rects, MP_UI_MAX_DAMAGE_RECTS);
  if (n <= 0)
    return rgba;
  painted = repainted = true;
  for (int r = 0; r < n; ++r) { /* ARGB words to the canvas's RGBA bytes, opaque, only where it changed */
    mp_ui_rect a = rects[r];
    for (int y = a.y < 0 ? 0 : a.y; y < a.y + a.h && y < h; ++y)
      for (int x = a.x < 0 ? 0 : a.x; x < a.x + a.w && x < w; ++x) {
        uint32_t p = argb[(size_t)y * (size_t)w + (size_t)x];
        uint8_t *o = rgba + ((size_t)y * (size_t)w + (size_t)x) * 4;
        o[0] = (uint8_t)(p >> 16);
        o[1] = (uint8_t)(p >> 8);
        o[2] = (uint8_t)p;
        o[3] = 255;
      }
  }
  return rgba;
}

EMSCRIPTEN_KEEPALIVE int story_frame_changed(void) {
  return repainted;
}

EMSCRIPTEN_KEEPALIVE const char *story_issues(void) {
  size_t at = 0;
  if (!opened)
    return "null";
  mp_ui_layout_issue issues[16];
  int n = mp_ui_layout_issues(live.ui, issues, 16);
  char part[160];
  snprintf(part, sizeof part, "{\"engine_error\": %d, \"issue_count\": %d, \"issues\": [", mp_ui_last_error(live.ui),
           n);
  put(&at, part);
  for (int i = 0; i < n && i < 16; ++i) {
    snprintf(part, sizeof part, "%s{\"kind\": %d, \"path\": \"", i ? ", " : "", issues[i].kind);
    put(&at, part);
    put_string(&at, issues[i].path);
    put(&at, "\"}");
  }
  put(&at, "]}");
  return json;
}
