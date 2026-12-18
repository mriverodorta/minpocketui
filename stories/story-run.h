/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* The story driver shared by the native runner (runner.c) and the browser host (wasm-host.c): a story runs in its own
 * engine at its own size, settles, runs its script and settles again. */
#ifndef MINPOCKET_UI_STORY_RUN_H
#define MINPOCKET_UI_STORY_RUN_H

#include "story.h"

#include <stddef.h>

/* One input step of a script (story.h), as mp_story__record lists it. */
enum { MP_STORY_STEP_PRESS, MP_STORY_STEP_DOWN, MP_STORY_STEP_UP, MP_STORY_STEP_HOLD, MP_STORY_STEP_WAIT };
typedef struct mp_story_step {
  uint8_t kind, action; /* MP_STORY_STEP_*, mp_ui_action (none for a wait) */
  unsigned ms;          /* a hold's or a wait's length */
} mp_story_step;

struct mp_story_ctx {
  mp_ui *ui;
  const mp_story *story;
  uint64_t now; /* the engine's clock, microseconds */
  /* While recording (mp_story__record) the script's input is listed here instead of run. */
  mp_story_step *steps;
  unsigned step_count, step_capacity;
};

/* The story inside a root "story" box (BG, FG), as every story is declared. */
void mp_story__declare(mp_ui *ui, void *story);
void mp_story__step_to(mp_story_ctx *c, uint64_t now);
/* Steps until the engine is idle (or 3 s of motion), as the golden tests settle a scene. */
void mp_story__settle(mp_story_ctx *c);
/* Creates the engine, settles, runs the script and settles: the state the story's picture shows. 0, or -1. */
int mp_story__open(mp_story_ctx *c, const mp_story *story);
/* As mp_story__open, but stops before the script: the state a live page plays the script from. */
int mp_story__open_before_script(mp_story_ctx *c, const mp_story *story);
/* The script's input steps, in order, without running them (loops unrolled): their count (more than max when they
 * did not all fit), 0 without a script. */
unsigned mp_story__record(const mp_story *story, mp_story_step *out, unsigned max);
/* Runs one step on an open story, as the script would. */
void mp_story__do(mp_story_ctx *c, const mp_story_step *step);
const mp_story *mp_story__find(const char *id);

/* The open story's inputs (story.h). clear forgets them all (before a story opens); set gives one a value, also
 * before the story first asks for it. Values are text: "true"/"false", a number, or a choice's label or index. */
void mp_story__args_clear(void);
int mp_story__set_arg(const char *name, const char *value);
/* The inputs the story asked for, as a JSON array, into out (0, or -1 when it does not fit). */
int mp_story__args_json(char *out, size_t size);

/* Results (story.h): the last MP_STORY_MAX_ACTIONS reported since the story opened, oldest first, and a hook the
 * browser host sets to see each one as it comes. */
enum { MP_STORY_MAX_ACTIONS = 32 };
typedef struct mp_story_result {
  char name[48];
  char detail[80];
} mp_story_result;
extern void (*mp_story__on_action)(const char *name, const char *detail);
void mp_story__actions_clear(void);
unsigned mp_story__actions(const mp_story_result **first); /* count; *first is the oldest */

#endif
