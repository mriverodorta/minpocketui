/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* mp-ui-picker: the Picker (mp_ui_file_picker) over a real folder tree. UI 2 does not read the file system: this
 * example keeps the directory model itself (opendir/readdir, folders first, names in byte order), as an app does with
 * the OS SDK's mp_directory_* functions, and changes the shown folder when the picker asks.
 *
 *   mp-ui-picker ROOT --headless OUT.ppm [--folders] [--actions down,accept,back,...]
 *
 * It feeds the actions, writes the last frame to OUT.ppm and prints the chosen path (or "cancelled"). The user can
 * go up only as far as ROOT. */
#define _DEFAULT_SOURCE
#include <minpocket/ui/ui.h>

#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "core/canvas.h"

enum { WIDTH = 960, HEIGHT = 720, MAX_ENTRIES = 4096 };

typedef struct entry {
  char name[256];
  char detail[32];
  bool folder;
} entry;

typedef struct model {
  char root[PATH_MAX], folder[4096], chosen[4096]; /* realpath() writes up to PATH_MAX bytes */
  entry *entries;
  unsigned count, focused;
  bool open, done, folders;
} model;

static int compare(const void *a, const void *b) {
  const entry *x = a, *y = b;
  if (x->folder != y->folder)
    return x->folder ? -1 : 1;
  return strcmp(x->name, y->name);
}

/* Reads the shown folder: the directory model. */
static void load(model *m) {
  m->count = 0;
  m->focused = 0;
  DIR *dir = opendir(m->folder);
  if (!dir)
    return;
  for (struct dirent *d; (d = readdir(dir)) && m->count < MAX_ENTRIES;) {
    if (d->d_name[0] == '.')
      continue;
    char path[4352];
    struct stat st;
    int n = snprintf(path, sizeof path, "%s/%s", m->folder, d->d_name);
    if (n < 0 || (size_t)n >= sizeof path || stat(path, &st))
      continue;
    entry *e = &m->entries[m->count++];
    snprintf(e->name, sizeof e->name, "%s", d->d_name);
    e->folder = S_ISDIR(st.st_mode);
    if (e->folder)
      e->detail[0] = 0;
    else if (st.st_size < 1024)
      snprintf(e->detail, sizeof e->detail, "%lld B", (long long)st.st_size);
    else
      snprintf(e->detail, sizeof e->detail, "%lld KiB", (long long)(st.st_size + 1023) / 1024);
  }
  closedir(dir);
  qsort(m->entries, m->count, sizeof *m->entries, compare);
}

static void describe(unsigned index, mp_ui_picker_entry *out, void *user) {
  const model *m = user;
  out->name = m->entries[index].name;
  out->detail = m->entries[index].detail[0] ? m->entries[index].detail : NULL;
  out->kind = m->entries[index].folder ? MP_UI_PICKER_ENTRY_FOLDER : MP_UI_PICKER_ENTRY_FILE;
}

static void declare(mp_ui *ui, void *user) {
  model *m = user;
  MP_UI_COL(ui, "app", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG) {
    mp_ui_text(ui, "behind", m->done ? m->chosen : "Picking...", &(mp_ui_style){.size = sizeof(mp_ui_style)});
    const char *location = m->folder + strlen(m->root);
    mp_ui_picker_props props = {.size = sizeof props, .mode = m->folders ? MP_UI_PICKER_FOLDERS : MP_UI_PICKER_FILES,
                                .location = *location ? location : "/", .count = m->count, .entry = describe,
                                .user = m, .can_go_up = strcmp(m->folder, m->root) != 0};
    switch (mp_ui_file_picker(ui, "picker", &m->open, &m->focused, &props)) {
    case MP_UI_PICKER_ENTER: {
      size_t used = strlen(m->folder);
      int n = snprintf(m->folder + used, sizeof m->folder - used, "/%s", m->entries[m->focused].name);
      if (n < 0 || (size_t)n >= sizeof m->folder - used) /* too deep: stay */
        m->folder[used] = 0;
      load(m);
      mp_ui_invalidate(ui);
      break;
    }
    case MP_UI_PICKER_UP:
      *strrchr(m->folder, '/') = 0;
      load(m);
      mp_ui_invalidate(ui);
      break;
    case MP_UI_PICKER_CHOSEN:
      if (snprintf(m->chosen, sizeof m->chosen, "%s/%s", m->folder, m->entries[m->focused].name) >=
          (int)sizeof m->chosen)
        snprintf(m->chosen, sizeof m->chosen, "path too long");
      m->done = true;
      break;
    case MP_UI_PICKER_CHOSEN_FOLDER:
      snprintf(m->chosen, sizeof m->chosen, "%s", m->folder);
      m->done = true;
      break;
    case MP_UI_PICKER_CANCELLED:
      snprintf(m->chosen, sizeof m->chosen, "cancelled");
      m->done = true;
      break;
    default:
      break;
    }
  }
}

static mp_ui_action parse_action(const char *name, size_t len) {
  static const struct {
    const char *name;
    mp_ui_action action;
  } names[] = {{"up", MP_UI_ACT_UP},       {"down", MP_UI_ACT_DOWN},   {"accept", MP_UI_ACT_ACCEPT},
               {"back", MP_UI_ACT_BACK},   {"menu", MP_UI_ACT_MENU},   {"select", MP_UI_ACT_SELECT},
               {"l1", MP_UI_ACT_PAGE_PREV}, {"r1", MP_UI_ACT_PAGE_NEXT}};
  for (size_t i = 0; i < sizeof names / sizeof *names; ++i)
    if (strlen(names[i].name) == len && !strncmp(names[i].name, name, len))
      return names[i].action;
  return MP_UI_ACT_NONE;
}

int main(int argc, char **argv) {
  const char *out = NULL, *actions = NULL;
  model m = {.open = true};
  if (argc < 2) {
    fprintf(stderr, "usage: %s ROOT --headless OUT.ppm [--folders] [--actions a,b,...]\n", argv[0]);
    return 2;
  }
  for (int i = 2; i < argc; ++i) {
    if (!strcmp(argv[i], "--headless") && i + 1 < argc)
      out = argv[++i];
    else if (!strcmp(argv[i], "--actions") && i + 1 < argc)
      actions = argv[++i];
    else if (!strcmp(argv[i], "--folders"))
      m.folders = true;
    else
      return 2;
  }
  if (!out || !realpath(argv[1], m.root))
    return 2;
  snprintf(m.folder, sizeof m.folder, "%s", m.root);
  m.entries = calloc(MAX_ENTRIES, sizeof *m.entries);
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = WIDTH, .height = HEIGHT});
  if (!m.entries || !ui)
    return 1;
  load(&m);
  uint64_t now = 0;
  mp_ui_step(ui, declare, &m, now);
  for (const char *p = actions; p && *p;) {
    size_t len = strcspn(p, ",");
    mp_ui_action action = parse_action(p, len);
    if (action == MP_UI_ACT_NONE) {
      fprintf(stderr, "mp-ui-picker: unknown action '%.*s'\n", (int)len, p);
      return 2;
    }
    now += 500000;
    mp_ui_input(ui, action, true, now);
    mp_ui_input(ui, action, false, now);
    mp_ui_step(ui, declare, &m, now);
    mp_ui_step(ui, declare, &m, now += 1000); /* the folder the picker asked for */
    p += len + (p[len] == ',');
  }
  mp_ui_step(ui, declare, &m, now += 1000000);
  mp_ui__canvas canvas;
  int status = 1;
  if (!mp_ui_last_error(ui) && !mp_ui__canvas_init(&canvas, WIDTH, HEIGHT)) {
    mp_ui_target target = {.size = sizeof(mp_ui_target), .pixels = canvas.pixels, .width = WIDTH, .height = HEIGHT};
    status = mp_ui_render(ui, &target, NULL, 0) == 1 && !mp_ui__ppm_write(&canvas, out) ? 0 : 1;
    mp_ui__canvas_free(&canvas);
  }
  printf("%s\n", m.done ? m.chosen : "open");
  mp_ui_destroy(ui);
  free(m.entries);
  return status;
}
