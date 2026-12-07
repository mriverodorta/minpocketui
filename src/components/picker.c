/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Picker (2.0.0-pre.11): a file or folder picker built on Screen, List, ListItem, EmptyState and the menu dialog. The
 * app owns the directory model; the picker shows one folder and reports what the user asked for. */
#include "components-internal.h"

#include <string.h>

enum { MAX_PLACES = 8 };

typedef struct picker_ctx {
  mp_ui_picker_props p;
  mp_ui_picker_event event;
} picker_ctx;

static void entry_at(const picker_ctx *c, unsigned index, mp_ui_picker_entry *out) {
  memset(out, 0, sizeof *out);
  out->size = sizeof *out;
  if (c->p.entry)
    c->p.entry(index, out, c->p.user);
  if (c->p.mode == MP_UI_PICKER_FOLDERS && out->kind != MP_UI_PICKER_ENTRY_FOLDER)
    out->disabled = true;
}

static void picker_row(mp_ui *ui, unsigned index, void *user) {
  const picker_ctx *c = user;
  mp_ui_picker_entry e;
  entry_at(c, index, &e);
  bool folder = e.kind == MP_UI_PICKER_ENTRY_FOLDER;
  mp_ui_list_item(ui, &(mp_ui_list_item_props){.size = sizeof(mp_ui_list_item_props),
                                               .icon = folder ? MP_UI_ICON_FOLDER : MP_UI_ICON_FILE,
                                               .title = e.name ? e.name : "", .detail = e.detail,
                                               .disabled = e.disabled});
}

/* Accept on the focused entry: its legend says what it does (Open a folder, Choose a file); none when disabled. */
static void picker_actions(mp_ui *ui, unsigned focused, void *user) {
  picker_ctx *c = user;
  mp_ui_picker_entry e;
  entry_at(c, focused, &e);
  if (e.disabled)
    return;
  bool folder = e.kind == MP_UI_PICKER_ENTRY_FOLDER;
  mp_ui_handles(ui, MP_UI_ACT_ACCEPT, folder ? "Open" : c->p.choose ? c->p.choose : "Choose");
  if (mp_ui_took(ui, MP_UI_ACT_ACCEPT))
    c->event = folder ? MP_UI_PICKER_ENTER : MP_UI_PICKER_CHOSEN;
}

mp_ui_picker_event mp_ui_file_picker(mp_ui *ui, const char *key, bool *open, unsigned *focused,
                                     const mp_ui_picker_props *props_in) {
  if (!ui || !open || !*open || !focused || !props_in)
    return MP_UI_PICKER_NONE;
  picker_ctx c = {.event = MP_UI_PICKER_NONE};
  size_t n = props_in->size && props_in->size < sizeof c.p ? props_in->size : sizeof c.p;
  memcpy(&c.p, props_in, n);
  c.p.size = sizeof c.p;
  if (!c.p.count)
    *focused = 0;
  else if (*focused >= c.p.count)
    *focused = c.p.count - 1;
  bool folders = c.p.mode == MP_UI_PICKER_FOLDERS;
  unsigned places = c.p.places && c.p.place ? (c.p.place_count < MAX_PLACES ? c.p.place_count : MAX_PLACES) : 0;

  mp_ui_open(ui, key, 0,
             ST(.dir = MP_UI_DIR_COL, .layer = MP_UI_LAYER_MODAL, .w = MP_UI_GROW(1), .h = MP_UI_GROW(1),
                .bg = MP_UI_C_BG, .fg = MP_UI_C_FG));
  bool *places_open = mp_ui__flag(ui, mp_ui_last_id(ui), "places");
  const char *title = c.p.title ? c.p.title : folders ? "Choose a folder" : "Choose a file";
  mp_ui_screen_begin(ui, "screen", &(mp_ui_screen_props){.size = sizeof(mp_ui_screen_props), .title = title});
  mp_ui_handles(ui, MP_UI_ACT_BACK, c.p.can_go_up ? "Up" : "Cancel");
  if (folders)
    mp_ui_handles(ui, MP_UI_ACT_MENU, c.p.choose ? c.p.choose : "Choose");
  else if (c.p.can_go_up)
    mp_ui_handles(ui, MP_UI_ACT_MENU, "Cancel");
  if (places)
    mp_ui_handles(ui, MP_UI_ACT_SELECT, "Places");
  if (mp_ui_took(ui, MP_UI_ACT_BACK))
    c.event = c.p.can_go_up ? MP_UI_PICKER_UP : MP_UI_PICKER_CANCELLED;
  if ((folders || c.p.can_go_up) && mp_ui_took(ui, MP_UI_ACT_MENU))
    c.event = folders ? MP_UI_PICKER_CHOSEN_FOLDER : MP_UI_PICKER_CANCELLED;
  if (places && mp_ui_took(ui, MP_UI_ACT_SELECT))
    *places_open = true;

  mp_ui_empty_state_props empty = {.size = sizeof empty, .icon = MP_UI_ICON_FOLDER, .title = "This folder is empty"};
  mp_ui_list(ui, "entries", c.p.count, focused, picker_row, &c,
             &(mp_ui_list_props){.size = sizeof(mp_ui_list_props), .actions = picker_actions, .actions_user = &c,
                                 .empty = c.p.empty ? c.p.empty : &empty, .pages = MP_UI_LIST_PAGES_SHOULDERS,
                                 .scroll_titles = true});
  mp_ui_screen_end(ui, c.p.location);

  if (places && *places_open) {
    mp_ui_choice choices[MAX_PLACES];
    for (unsigned i = 0; i < places; ++i)
      choices[i] = (mp_ui_choice){c.p.places[i] ? c.p.places[i] : "", (int)i};
    int value = (int)*c.p.place;
    if (mp_ui_menu_dialog(ui, "places", places_open, "Places", &value, choices, places) && value >= 0 &&
        (unsigned)value < places) {
      *c.p.place = (unsigned)value;
      c.event = MP_UI_PICKER_PLACE;
    }
  }
  mp_ui_close(ui); /* layer */

  if (c.event == MP_UI_PICKER_CHOSEN || c.event == MP_UI_PICKER_CHOSEN_FOLDER || c.event == MP_UI_PICKER_CANCELLED) {
    *open = false;
    *places_open = false;
  }
  return c.event;
}
