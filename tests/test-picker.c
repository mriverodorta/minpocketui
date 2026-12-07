/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Picker through the public API, over a small in-memory folder tree the test keeps as the app would: entering and
 * leaving folders, an empty folder, choosing a file, cancelling, folder mode (files dimmed, Start chooses the shown
 * folder), Places, the legends, and focus going back to the screen when the picker closes. */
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

typedef struct node {
  const char *name;
  const struct node *children;
  unsigned count;
  bool folder;
} node;

static const node gba[] = {{"Advance Wars.gba", NULL, 0, false}, {"Metroid Fusion.gba", NULL, 0, false}};
static const node games[] = {{"GBA", gba, 2, true}, {"NES", NULL, 0, true}};
static const node data[] = {{"Games", games, 2, true}, {"readme.txt", NULL, 0, false}, {"Screenshots", NULL, 0, true}};
static const node sd2[] = {{"backup.bin", NULL, 0, false}};
static const node roots[] = {{"Data", data, 3, true}, {"SD2", sd2, 1, true}};
static const char *const place_names[] = {"Primary storage", "Second SD card"};

typedef struct model {
  bool open;
  uint8_t mode;
  unsigned focused, place, depth;
  const node *path[8];
  unsigned events[MP_UI_PICKER_CANCELLED + 1];
  char chosen[64];
  mp_ui_id button;
} model;

static const node *shown(const model *m) { return m->depth ? m->path[m->depth - 1] : &roots[m->place]; }

static void entry(unsigned index, mp_ui_picker_entry *out, void *user) {
  const model *m = user;
  const node *n = &shown(m)->children[index];
  out->name = n->name;
  out->kind = n->folder ? MP_UI_PICKER_ENTRY_FOLDER : MP_UI_PICKER_ENTRY_FILE;
  out->detail = n->folder ? NULL : "4 KiB";
}

static void declare(mp_ui *ui, void *user) {
  model *m = user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG) {
    m->button = mp_ui_id_of(ui, "button", 0);
    mp_ui_open(ui, "button", 0, &(mp_ui_style){.size = sizeof(mp_ui_style), .h = MP_UI_PX(30), .w = MP_UI_GROW(1),
                                                .focus = MP_UI_FOCUSABLE});
    mp_ui_close(ui);
    char location[128] = "";
    snprintf(location, sizeof location, "%s", roots[m->place].name);
    for (unsigned i = 0; i < m->depth; ++i)
      strncat(location, " / ", sizeof location - strlen(location) - 1),
          strncat(location, m->path[i]->name, sizeof location - strlen(location) - 1);
    const node *folder = shown(m);
    mp_ui_picker_props props = {.size = sizeof props, .mode = m->mode, .location = location, .count = folder->count,
                                .entry = entry, .user = m, .can_go_up = m->depth > 0, .places = place_names,
                                .place_count = 2, .place = &m->place};
    mp_ui_picker_event e = mp_ui_file_picker(ui, "picker", &m->open, &m->focused, &props);
    m->events[e]++;
    if (e == MP_UI_PICKER_ENTER && m->depth < 8) {
      m->path[m->depth++] = &folder->children[m->focused];
      m->focused = 0;
    } else if (e == MP_UI_PICKER_UP && m->depth) {
      m->focused = 0;
      --m->depth;
    } else if (e == MP_UI_PICKER_PLACE) {
      m->depth = 0;
      m->focused = 0;
    } else if (e == MP_UI_PICKER_CHOSEN) {
      snprintf(m->chosen, sizeof m->chosen, "%s", folder->children[m->focused].name);
    } else if (e == MP_UI_PICKER_CHOSEN_FOLDER) {
      snprintf(m->chosen, sizeof m->chosen, "%s", location);
    }
    if (e != MP_UI_PICKER_NONE)
      mp_ui_invalidate(ui);
  }
}

static uint64_t now = 1000000;

static int rest(mp_ui *ui, model *m) {
  int64_t due = mp_ui_step(ui, declare, m, now);
  for (int i = 0; i < 200 && due != MP_UI_IDLE && due <= 100000; ++i)
    due = mp_ui_step(ui, declare, m, now += (uint64_t)(due > 0 ? due : 1));
  return mp_ui_last_error(ui);
}

static int press(mp_ui *ui, model *m, mp_ui_action action) {
  now += 200000;
  mp_ui_input(ui, action, true, now);
  mp_ui_input(ui, action, false, now);
  return rest(ui, m);
}

int main(void) {
  CHECK(mp_ui_has(MP_UI_FEATURE_PICKER));
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 640, .height = 480});
  CHECK(ui);
  model m = {0};
  CHECK(!rest(ui, &m));
  mp_ui_focus(ui, m.button);
  CHECK(!rest(ui, &m));
  CHECK(mp_ui_has_focus(ui, m.button, false));

  /* Files: Games -> NES (empty) -> Up -> GBA -> Metroid Fusion. */
  m.open = true;
  mp_ui_invalidate(ui); /* the app changed its model: declare again */
  CHECK(!rest(ui, &m));
  CHECK(!mp_ui_has_focus(ui, m.button, false));
  CHECK(!press(ui, &m, MP_UI_ACT_ACCEPT));
  CHECK(m.events[MP_UI_PICKER_ENTER] == 1 && m.depth == 1 && m.path[0] == &data[0]);
  CHECK(!press(ui, &m, MP_UI_ACT_DOWN));
  CHECK(m.focused == 1);
  CHECK(!press(ui, &m, MP_UI_ACT_ACCEPT));
  CHECK(m.depth == 2 && m.path[1] == &games[1] && m.focused == 0);
  CHECK(!press(ui, &m, MP_UI_ACT_ACCEPT)); /* nothing to open in an empty folder */
  CHECK(m.depth == 2 && m.events[MP_UI_PICKER_ENTER] == 2);
  CHECK(!press(ui, &m, MP_UI_ACT_BACK));
  CHECK(m.events[MP_UI_PICKER_UP] == 1 && m.depth == 1 && m.open);
  CHECK(!press(ui, &m, MP_UI_ACT_ACCEPT));
  CHECK(m.depth == 2 && m.path[1] == &games[0]);
  CHECK(!press(ui, &m, MP_UI_ACT_DOWN));
  CHECK(!press(ui, &m, MP_UI_ACT_ACCEPT));
  CHECK(m.events[MP_UI_PICKER_CHOSEN] == 1 && !strcmp(m.chosen, "Metroid Fusion.gba") && !m.open);
  CHECK(!rest(ui, &m));
  CHECK(mp_ui_has_focus(ui, m.button, false));

  /* Back at the top cancels; Start does nothing at the top in file mode. */
  m.depth = 0;
  m.focused = 0;
  m.open = true;
  mp_ui_invalidate(ui); /* the app changed its model: declare again */
  CHECK(!rest(ui, &m));
  CHECK(!press(ui, &m, MP_UI_ACT_MENU));
  CHECK(m.open && m.events[MP_UI_PICKER_CANCELLED] == 0);
  CHECK(!press(ui, &m, MP_UI_ACT_BACK));
  CHECK(!m.open && m.events[MP_UI_PICKER_CANCELLED] == 1);

  /* Folders: a file cannot be chosen; Start chooses the shown folder. */
  m.mode = MP_UI_PICKER_FOLDERS;
  m.open = true;
  mp_ui_invalidate(ui); /* the app changed its model: declare again */
  CHECK(!rest(ui, &m));
  CHECK(!press(ui, &m, MP_UI_ACT_DOWN));
  CHECK(m.focused == 1);
  CHECK(!press(ui, &m, MP_UI_ACT_ACCEPT)); /* readme.txt is dimmed */
  CHECK(m.open && m.events[MP_UI_PICKER_CHOSEN] == 1 && m.events[MP_UI_PICKER_ENTER] == 3);
  CHECK(!press(ui, &m, MP_UI_ACT_UP));
  CHECK(!press(ui, &m, MP_UI_ACT_ACCEPT));
  CHECK(m.depth == 1);
  CHECK(!press(ui, &m, MP_UI_ACT_MENU));
  CHECK(!m.open && m.events[MP_UI_PICKER_CHOSEN_FOLDER] == 1 && !strcmp(m.chosen, "Data / Games"));

  /* Places: Select opens the menu; picking the second card shows it from its top. */
  m.mode = MP_UI_PICKER_FILES;
  m.open = true;
  mp_ui_invalidate(ui); /* the app changed its model: declare again */
  CHECK(!rest(ui, &m));
  CHECK(!press(ui, &m, MP_UI_ACT_SELECT));
  CHECK(!press(ui, &m, MP_UI_ACT_DOWN));
  CHECK(!press(ui, &m, MP_UI_ACT_ACCEPT));
  CHECK(m.events[MP_UI_PICKER_PLACE] == 1 && m.place == 1 && m.depth == 0 && m.open);
  CHECK(!press(ui, &m, MP_UI_ACT_ACCEPT));
  CHECK(!m.open && !strcmp(m.chosen, "backup.bin"));

  /* Wrong arguments. */
  bool closed = false;
  unsigned focus = 0;
  mp_ui_picker_props none = {0};
  CHECK(mp_ui_file_picker(NULL, "x", &m.open, &focus, &none) == MP_UI_PICKER_NONE);
  CHECK(mp_ui_file_picker(ui, "x", &closed, &focus, &none) == MP_UI_PICKER_NONE);
  mp_ui_destroy(ui);
  puts("picker: folders, empty folder, choose, cancel, folder mode, places and focus return passed");
  return 0;
}
