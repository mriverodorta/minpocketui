/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* 2.16.0: the stories as a browser module (Emscripten, cross/wasm32-emscripten.ini), for the live Storybook. One story
 * is open at a time. It opens in the state its picture shows (settled, script run), then runs live: the page steps it
 * with its own clock, passes button actions, and copies the frame when it changed.
 *
 *   story_count()                 number of stories
 *   story_info(i)                 JSON of story i (id, component, name, summary, width, height, script)
 *   story_open(id)                0, or -1 (no such story, or no engine)
 *   story_width(), story_height()
 *   story_step(now_ms)            runs the open story to the page's clock; ms until it needs a step again, -1 = idle
 *   story_input(action, down, now_ms)  a button (mp_ui_action) pressed or released
 *   story_settle()                runs the open story until it is idle in its own time, as a script's press does (the
 *                                 page's frozen-time mode); the page's clock then goes on from there
 *   story_set_arg(name, value)    sets one of the story's inputs (story.h; the Storybook controls) and declares
 *                                 the story again at its next step; 0, or -1
 *   story_args()                  JSON of the inputs the open story asks for
 *   story_frame()                 RGBA bytes of the frame (width x height x 4), repainted when something changed
 *   story_frame_changed()         1 when the last story_frame() repainted anything
 *   story_issues()                JSON of the layout check and the engine error
 *
 * Times are doubles in milliseconds, so no 64-bit integer crosses into JavaScript. */
#include "story-run.h"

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
static bool repainted, painted; /* painted: the buffer holds a frame (age 1), else unknown (age 0) */
static char json[4096];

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

EMSCRIPTEN_KEEPALIVE int story_open(const char *id) {
  close_story();
  const mp_story *s = id ? mp_story__find(id) : NULL;
  mp_story__args_clear();
  if (!s || mp_story__open(&live, s) != 0)
    return -1;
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
  if (!opened || !name || !value || mp_story__set_arg(name, value) != 0)
    return -1;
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
  mp_ui_input(live.ui, (mp_ui_action)action, down != 0, live.now);
  mp_ui_step(live.ui, mp_story__declare, (void *)live.story, live.now);
}

EMSCRIPTEN_KEEPALIVE const uint8_t *story_frame(void) {
  repainted = false;
  if (!opened)
    return NULL;
  int w = live.story->width, h = live.story->height;
  mp_ui_target target = {.size = sizeof target, .pixels = argb, .width = w, .height = h, .stride = w, .age = painted ? 1u : 0u};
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
