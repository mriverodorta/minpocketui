/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#include "story-run.h"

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

int mp_story__open(mp_story_ctx *c, const mp_story *story) {
  memset(c, 0, sizeof *c);
  c->story = story;
  c->now = 1000000;
  c->ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = story->width, .height = story->height});
  if (!c->ui)
    return -1;
  mp_story__settle(c);
  if (story->script) {
    story->script(c);
    mp_story__settle(c);
  }
  return 0;
}

void mp_story_down(mp_story_ctx *c, mp_ui_action action) {
  c->now += 1000;
  mp_ui_input(c->ui, action, true, c->now);
  mp_story__step_to(c, c->now);
}

void mp_story_up(mp_story_ctx *c, mp_ui_action action) {
  c->now += 1000;
  mp_ui_input(c->ui, action, false, c->now);
  mp_story__step_to(c, c->now);
  mp_story__settle(c);
}

void mp_story_press(mp_story_ctx *c, mp_ui_action action) {
  mp_story_down(c, action);
  mp_story_up(c, action);
}

void mp_story_hold(mp_story_ctx *c, mp_ui_action action, unsigned ms) {
  mp_story_down(c, action);
  uint64_t end = c->now + (uint64_t)ms * 1000u;
  while (c->now < end)
    mp_story__step_to(c, c->now + 10000 < end ? c->now + 10000 : end);
  mp_story_up(c, action);
}

void mp_story_wait(mp_story_ctx *c, unsigned ms) {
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
