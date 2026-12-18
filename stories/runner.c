/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* mp-ui-stories: lists, renders and layout-checks the component stories (story.h).
 *
 *   mp-ui-stories list                     JSON: every story
 *   mp-ui-stories render ID OUT.ppm [NAME=VALUE...]  renders one story (ID = component/name), its inputs set
 *                                          (story.h); JSON: its layout issues
 *   mp-ui-stories args                     JSON: the inputs each story asks for (Storybook controls)
 * The render results also list what the story reported (story.h results) under "actions".
 *   mp-ui-stories render-all DIR           every story to DIR/<component>--<name>.ppm; JSON: all results
 *   mp-ui-stories check [ID...]            renders them (all by default); exit 1 when one has a layout issue or an
 *                                          engine error
 *
 * A story renders at its own size with the default theme. It settles (motion and deferred work finish), runs its
 * script if it has one, and settles again before the layout check and the picture. */
#include "story-run.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAX_ISSUES = 16 };

typedef struct result {
  int error;
  int issue_count;
  mp_ui_layout_issue issues[MAX_ISSUES];
} result;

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
static int run(const mp_story *story, const char *path, result *r, char **sets, int set_count) {
  memset(r, 0, sizeof *r);
  mp_story__args_clear();
  for (int i = 0; i < set_count; ++i) {
    char name[64];
    const char *eq = strchr(sets[i], '=');
    size_t len = eq ? (size_t)(eq - sets[i]) : 0;
    if (len > 0 && len < sizeof name) {
      memcpy(name, sets[i], len);
      name[len] = '\0';
    }
    if (len == 0 || len >= sizeof name || mp_story__set_arg(name, eq + 1) != 0) {
      fprintf(stderr, "mp-ui-stories: bad input %s (NAME=VALUE)\n", sets[i]);
      return -1;
    }
  }
  mp_story_ctx c;
  if (mp_story__open(&c, story) != 0)
    return -1;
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

/* What the story reported (story.h results), from opening to its picture. */
static void json_actions(void) {
  const mp_story_result *first;
  unsigned n = mp_story__actions(&first);
  fputs(", \"actions\": [", stdout);
  for (unsigned i = 0; i < n; ++i) {
    fputs(i ? ", [" : "[", stdout);
    json_string(first[i].name);
    fputs(", ", stdout);
    json_string(first[i].detail);
    putchar(']');
  }
  putchar(']');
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
  putchar(']');
  json_actions();
  putchar('}');
}

static int check(const mp_story *s) {
  result r;
  int status = run(s, NULL, &r, NULL, 0);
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
  if (!strcmp(cmd, "args") && argc == 2) {
    static char json[8192];
    int failed = 0;
    fputs("{", stdout);
    for (unsigned i = 0; i < mp_story_count; ++i) {
      result r;
      const mp_story *s = &mp_stories[i];
      int status = run(s, NULL, &r, NULL, 0);
      failed |= status != 0 || mp_story__args_json(json, sizeof json) != 0;
      printf("%s\"%s/%s\": %s", i ? ",\n " : "\n ", s->component, s->name, status == 0 ? json : "[]");
    }
    fputs("\n}\n", stdout);
    return failed;
  }
  if (!strcmp(cmd, "render") && argc >= 4) {
    const mp_story *s = mp_story__find(argv[2]);
    if (!s) {
      fprintf(stderr, "mp-ui-stories: no story %s\n", argv[2]);
      return 2;
    }
    result r;
    int status = run(s, argv[3], &r, argv + 4, argc - 4);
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
      int status = run(s, path, &r, NULL, 0);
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
      const mp_story *s = mp_story__find(argv[i]);
      if (!s) {
        fprintf(stderr, "mp-ui-stories: no story %s\n", argv[i]);
        return 2;
      }
      failed |= check(s);
    }
    printf("%u stories, %s\n", argc == 2 ? mp_story_count : (unsigned)(argc - 2), failed ? "FAILED" : "all ok");
    return failed;
  }
  fprintf(stderr, "usage: mp-ui-stories list | args | render ID OUT.ppm [NAME=VALUE...] | render-all DIR | "
                  "check [ID...]\n");
  return 2;
}
