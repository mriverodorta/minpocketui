/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* mp-ui-stories: lists, renders and layout-checks the component stories (story.h).
 *
 *   mp-ui-stories list                     JSON: every story
 *   mp-ui-stories render ID OUT.ppm        renders one story (ID = component/name); JSON: its layout issues
 *   mp-ui-stories render-all DIR           every story to DIR/<component>--<name>.ppm; JSON: all results
 *   mp-ui-stories check [ID...]            renders them (all by default); exit 1 when one has a layout issue or an
 *                                          engine error
 *
 * A story renders at its own size with the default theme. It settles (motion and deferred work finish), runs its
 * script if it has one, and settles again before the layout check and the picture. */
#include "story.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAX_ISSUES = 16 };

struct mp_story_ctx {
  mp_ui *ui;
  const mp_story *story;
  uint64_t now;
};

typedef struct result {
  int error;
  int issue_count;
  mp_ui_layout_issue issues[MAX_ISSUES];
} result;

static void declare(mp_ui *ui, void *user) {
  const mp_story *story = user;
  MP_UI_COL(ui, "story", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG) {
    story->declare(ui, NULL);
  }
}

static void step_to(mp_story_ctx *c, uint64_t now) {
  c->now = now;
  mp_ui_step(c->ui, declare, (void *)c->story, c->now);
}

/* Steps until the engine is idle (or 3 s of motion), as the golden tests settle a scene. */
static void settle(mp_story_ctx *c) {
  int64_t due = mp_ui_step(c->ui, declare, (void *)c->story, c->now);
  for (int i = 0; i < 300 && due != MP_UI_IDLE && due < 500000; ++i) {
    c->now += (uint64_t)(due > 0 ? due : 1);
    due = mp_ui_step(c->ui, declare, (void *)c->story, c->now);
  }
}

void mp_story_down(mp_story_ctx *c, mp_ui_action action) {
  c->now += 1000;
  mp_ui_input(c->ui, action, true, c->now);
  step_to(c, c->now);
}

void mp_story_up(mp_story_ctx *c, mp_ui_action action) {
  c->now += 1000;
  mp_ui_input(c->ui, action, false, c->now);
  step_to(c, c->now);
  settle(c);
}

void mp_story_press(mp_story_ctx *c, mp_ui_action action) {
  mp_story_down(c, action);
  mp_story_up(c, action);
}

void mp_story_hold(mp_story_ctx *c, mp_ui_action action, unsigned ms) {
  mp_story_down(c, action);
  uint64_t end = c->now + (uint64_t)ms * 1000u;
  while (c->now < end)
    step_to(c, c->now + 10000 < end ? c->now + 10000 : end);
  mp_story_up(c, action);
}

void mp_story_wait(mp_story_ctx *c, unsigned ms) {
  uint64_t end = c->now + (uint64_t)ms * 1000u;
  while (c->now < end)
    step_to(c, c->now + 33333 < end ? c->now + 33333 : end);
  settle(c);
}

mp_ui *mp_story_ui(mp_story_ctx *c) {
  return c->ui;
}

static const mp_story *find(const char *id) {
  for (unsigned i = 0; i < mp_story_count; ++i) {
    size_t n = strlen(mp_stories[i].component);
    if (!strncmp(id, mp_stories[i].component, n) && id[n] == '/' && !strcmp(id + n + 1, mp_stories[i].name))
      return &mp_stories[i];
  }
  return NULL;
}

static int write_ppm(const char *path, const uint32_t *pixels, int w, int h) {
  FILE *f = fopen(path, "wb");
  if (!f)
    return -1;
  int ok = fprintf(f, "P6\n%d %d\n255\n", w, h) > 0;
  for (size_t i = 0; ok && i < (size_t)w * (size_t)h; ++i) {
    unsigned char rgb[3] = {(unsigned char)(pixels[i] >> 16), (unsigned char)(pixels[i] >> 8),
                            (unsigned char)pixels[i]};
    ok = fwrite(rgb, 1, 3, f) == 3;
  }
  return fclose(f) == 0 && ok ? 0 : -1;
}

/* Renders one story; writes the picture when path is set. Returns 0, or -1 when it could not run at all. */
static int run(const mp_story *story, const char *path, result *r) {
  memset(r, 0, sizeof *r);
  mp_story_ctx c = {.story = story, .now = 1000000};
  c.ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = story->width, .height = story->height});
  if (!c.ui)
    return -1;
  settle(&c);
  if (story->script) {
    story->script(&c);
    settle(&c);
  }
  r->error = mp_ui_last_error(c.ui);
  r->issue_count = mp_ui_layout_issues(c.ui, r->issues, MAX_ISSUES);
  int status = 0;
  if (path) {
    uint32_t *pixels = calloc((size_t)story->width * (size_t)story->height, sizeof *pixels);
    mp_ui_target target = {.size = sizeof target, .pixels = pixels, .width = story->width, .height = story->height,
                           .stride = story->width};
    status = pixels && mp_ui_render(c.ui, &target, NULL, 0) >= 0 &&
                     write_ppm(path, pixels, story->width, story->height) == 0
                 ? 0
                 : -1;
    free(pixels);
  }
  mp_ui_destroy(c.ui);
  return status;
}

static void json_string(const char *s) {
  putchar('"');
  for (; *s; ++s) {
    unsigned char ch = (unsigned char)*s;
    if (ch == '"' || ch == '\\')
      printf("\\%c", ch);
    else if (ch == '\n')
      fputs("\\n", stdout);
    else if (ch < 0x20)
      printf("\\u%04x", ch);
    else
      putchar(ch);
  }
  putchar('"');
}

static const char *kind_name(int kind) {
  return kind == MP_UI_LAYOUT_OUTSIDE_PARENT   ? "outside-parent"
         : kind == MP_UI_LAYOUT_OUTSIDE_SCREEN ? "outside-screen"
         : kind == MP_UI_LAYOUT_OVERLAP        ? "overlap"
         : kind == MP_UI_LAYOUT_ICON_TEXT      ? "icon-text"
         : kind == MP_UI_LAYOUT_TEXT_CUT       ? "text-cut"
                                               : "unknown";
}

static void json_story(const mp_story *s) {
  fputs("{\"id\": ", stdout);
  printf("\"%s/%s\", \"component\": \"%s\", \"name\": \"%s\", \"summary\": ", s->component, s->name, s->component,
         s->name);
  json_string(s->summary);
  printf(", \"width\": %d, \"height\": %d, \"script\": %s, \"file\": ", s->width, s->height,
         s->script ? "true" : "false");
  json_string(s->file);
  printf(", \"line\": %d}", s->line);
}

static void json_result(const mp_story *s, const result *r, int status) {
  printf("{\"id\": \"%s/%s\", \"ok\": %s, \"engine_error\": %d, \"issue_count\": %d, \"issues\": [", s->component,
         s->name, status == 0 && !r->error && !r->issue_count ? "true" : "false", r->error, r->issue_count);
  for (int i = 0; i < r->issue_count && i < MAX_ISSUES; ++i) {
    const mp_ui_layout_issue *x = &r->issues[i];
    printf("%s{\"kind\": \"%s\", \"path\": ", i ? ", " : "", kind_name(x->kind));
    json_string(x->path);
    printf(", \"box\": [%d, %d, %d, %d], \"room\": [%d, %d, %d, %d]}", x->box.x, x->box.y, x->box.w, x->box.h,
           x->room.x, x->room.y, x->room.w, x->room.h);
  }
  fputs("]}", stdout);
}

static int check(const mp_story *s) {
  result r;
  int status = run(s, NULL, &r);
  if (status == 0 && !r.error && !r.issue_count) {
    printf("ok   %s/%s\n", s->component, s->name);
    return 0;
  }
  printf("FAIL %s/%s (%s:%d)%s", s->component, s->name, s->file, s->line, status ? " could not run" : "");
  if (r.error)
    printf(" engine error %d", r.error);
  putchar('\n');
  for (int i = 0; i < r.issue_count && i < MAX_ISSUES; ++i)
    printf("  %s %s box %d,%d %dx%d room %d,%d %dx%d\n", kind_name(r.issues[i].kind), r.issues[i].path,
           r.issues[i].box.x, r.issues[i].box.y, r.issues[i].box.w, r.issues[i].box.h, r.issues[i].room.x,
           r.issues[i].room.y, r.issues[i].room.w, r.issues[i].room.h);
  return 1;
}

int main(int argc, char **argv) {
  const char *cmd = argc > 1 ? argv[1] : "";
  if (!strcmp(cmd, "list") && argc == 2) {
    fputs("[", stdout);
    for (unsigned i = 0; i < mp_story_count; ++i) {
      fputs(i ? ",\n " : "\n ", stdout);
      json_story(&mp_stories[i]);
    }
    fputs("\n]\n", stdout);
    return 0;
  }
  if (!strcmp(cmd, "render") && argc == 4) {
    const mp_story *s = find(argv[2]);
    if (!s) {
      fprintf(stderr, "mp-ui-stories: no story %s\n", argv[2]);
      return 2;
    }
    result r;
    int status = run(s, argv[3], &r);
    json_result(s, &r, status);
    putchar('\n');
    return status ? 1 : 0;
  }
  if (!strcmp(cmd, "render-all") && argc == 3) {
    int failed = 0;
    fputs("[", stdout);
    for (unsigned i = 0; i < mp_story_count; ++i) {
      const mp_story *s = &mp_stories[i];
      char path[1024];
      snprintf(path, sizeof path, "%s/%s--%s.ppm", argv[2], s->component, s->name);
      result r;
      int status = run(s, path, &r);
      failed |= status != 0;
      fputs(i ? ",\n " : "\n ", stdout);
      json_result(s, &r, status);
    }
    fputs("\n]\n", stdout);
    return failed;
  }
  if (!strcmp(cmd, "check")) {
    int failed = 0;
    if (argc == 2)
      for (unsigned i = 0; i < mp_story_count; ++i)
        failed |= check(&mp_stories[i]);
    for (int i = 2; i < argc; ++i) {
      const mp_story *s = find(argv[i]);
      if (!s) {
        fprintf(stderr, "mp-ui-stories: no story %s\n", argv[i]);
        return 2;
      }
      failed |= check(s);
    }
    printf("%u stories, %s\n", argc == 2 ? mp_story_count : (unsigned)(argc - 2), failed ? "FAILED" : "all ok");
    return failed;
  }
  fprintf(stderr, "usage: mp-ui-stories list | render ID OUT.ppm | render-all DIR | check [ID...]\n");
  return 2;
}
