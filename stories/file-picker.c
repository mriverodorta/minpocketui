/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* FilePicker: a modal file or folder chooser over the whole output; the app keeps the directory model. */
#include "story.h"

#include <stdio.h>

static const char *const names[] = {"Handheld", "Home console", "Arcade", "Harbor Lights.bin", "Pixel Orchard.bin",
                                    "Moon Garden.bin", "Deep Caves.bin", "notes.txt"};

static void entry(unsigned index, mp_ui_picker_entry *out, void *user) {
  (void)user;
  static char name[96];
  if (index < 3) {
    out->name = names[index];
    out->kind = MP_UI_PICKER_ENTRY_FOLDER;
  } else if (index < 8) {
    out->name = names[index];
    out->kind = MP_UI_PICKER_ENTRY_FILE;
    out->detail = index == 7 ? "1 KiB" : "16 MiB";
    out->disabled = index == 7;
  } else {
    snprintf(name, sizeof(name), "Game %u.bin", index - 7);
    out->name = name;
    out->kind = MP_UI_PICKER_ENTRY_FILE;
    out->detail = "8 MiB";
  }
}

static void behind(mp_ui *ui) {
  mp_ui_text(ui, "behind", "Behind the picker", &(mp_ui_style){.size = sizeof(mp_ui_style)});
}

MP_STORY(mp_ui_file_picker, files, 960, 720, "Choosing a game: three folders, four files and a dimmed text file; the first folder is focused") {
  static bool open = true;
  static unsigned focused, place;
  static const char *const places[] = {"Primary storage", "Games card"};
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
    behind(ui);
    mp_ui_picker_event event = mp_ui_file_picker(
        ui, "picker", &open, &focused,
        &(mp_ui_picker_props){.size = sizeof(mp_ui_picker_props), .title = "Choose a game",
                              .location = "Games card / Roms", .count = 8, .entry = entry, .can_go_up = true,
                              .places = places, .place_count = 2, .place = &place});
    if (mp_story_event("picker", (int)event, "enter|up|place|chosen|chosen folder|cancelled"))
      mp_story_action("picker", "at entry %u, place %u", focused, place);
  }
}

MP_STORY(mp_ui_file_picker, folders, 960, 720, "Choosing a folder: files are shown dimmed and Start chooses the shown folder") {
  static bool open = true;
  static unsigned focused;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
    behind(ui);
    mp_ui_file_picker(ui, "picker", &open, &focused,
                      &(mp_ui_picker_props){.size = sizeof(mp_ui_picker_props), .mode = MP_UI_PICKER_FOLDERS,
                                            .title = "Choose a folder for saves", .location = "Games card / Saves",
                                            .count = 8, .entry = entry, .can_go_up = true, .choose = "Use this folder"});
  }
}

static void long_entry(unsigned index, mp_ui_picker_entry *out, void *user) {
  (void)user;
  out->name = index == 0 ? "Harbor Lights - Director's Cut (Disc 2 of 3) [Rev A] (Region Free) (Translated) (Patched).bin"
                         : "Pixel Orchard.bin";
  out->detail = index == 0 ? "1.2 GiB" : "16 MiB";
}

MP_STORY(mp_ui_file_picker, longest, 960, 720, "A very long file name cut with an ellipsis and a path too long for the status line") {
  static bool open = true;
  static unsigned focused;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
    behind(ui);
    mp_ui_file_picker(ui, "picker", &open, &focused,
                      &(mp_ui_picker_props){.size = sizeof(mp_ui_picker_props), .title = "Choose a game",
                                            .location = "Games card / Roms / Handheld / Region free / Translations and patches / Director's cuts",
                                            .count = 2, .entry = long_entry});
  }
}

MP_STORY(mp_ui_file_picker, empty, 960, 720, "An empty folder shows the default notice; Back goes up") {
  static bool open = true;
  static unsigned focused;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
    behind(ui);
    mp_ui_file_picker(ui, "picker", &open, &focused,
                      &(mp_ui_picker_props){.size = sizeof(mp_ui_picker_props), .title = "Choose a game",
                                            .location = "Games card / Roms / Arcade", .count = 0, .entry = entry,
                                            .can_go_up = true});
  }
}

MP_STORY(mp_ui_file_picker, many, 960, 720, "Five hundred entries with focus deep in the folder: the list scrolls with a scrollbar") {
  static bool open = true;
  static unsigned focused;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
    behind(ui);
    mp_ui_file_picker(ui, "picker", &open, &focused,
                      &(mp_ui_picker_props){.size = sizeof(mp_ui_picker_props), .title = "Choose a game",
                                            .location = "Games card / Roms / Handheld", .count = 500, .entry = entry,
                                            .can_go_up = true});
  }
}
MP_STORY_SCRIPT(mp_ui_file_picker, many) {
  mp_story_press(story, MP_UI_ACT_DOWN);
  for (unsigned i = 0; i < 3; ++i)
    mp_story_press(story, MP_UI_ACT_PAGE_NEXT);
}
