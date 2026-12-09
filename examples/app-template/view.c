/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#include "view.h"

#include <stdio.h>
#include <string.h>

void template_init(template_model *m)
{
  static const template_item samples[] = {
      {"Getting started", "Guide", "Edit view.c to change this screen. The model is plain data; the declare callback "
                                   "turns it into components every frame."},
      {"Components", "Docs", "docs/COMPONENTS.md lists every component with its props and an example."},
      {"Themes and markup", "Docs", "Screens can also come from a theme's markup; see docs/MARKUP.md."},
      {"Packaging", "Make", "make package builds Template.app: the binary, its manifest and the licences."},
      {"Installing", "Device", "Copy Template.app to Data/Apps on the SD card, then pick Install Template under Apps."},
  };
  memset(m, 0, sizeof(*m));
  m->count = sizeof(samples) / sizeof(samples[0]);
  memcpy(m->items, samples, sizeof(samples));
}

/* One row of the list: the list calls it for the visible rows only, inside a row box it has opened. */
static void row(mp_ui *ui, unsigned index, void *user)
{
  const template_model *m = user;
  mp_ui_list_item(ui, &(mp_ui_list_item_props){.size = sizeof(mp_ui_list_item_props), .icon = MP_UI_ICON_FILE,
                                               .title = m->items[index].title, .detail = m->items[index].detail});
}

/* Actions on the focused row, beside Accept: they appear in the legend bar while the list has focus. */
static void row_actions(mp_ui *ui, unsigned focused, void *user)
{
  template_model *m = user;
  (void)focused;
  mp_ui_handles(ui, MP_UI_ACT_SECONDARY, "Remove");
  if (mp_ui_took(ui, MP_UI_ACT_SECONDARY))
    m->remove_open = true;
}

static void remove_focused(template_model *m)
{
  if (m->focused >= m->count)
    return;
  memmove(&m->items[m->focused], &m->items[m->focused + 1], (m->count - m->focused - 1) * sizeof(m->items[0]));
  m->count--;
}

void template_declare(mp_ui *ui, void *user)
{
  template_model *m = user;
  char status[32];
  snprintf(status, sizeof(status), "%u item%s", m->count, m->count == 1 ? "" : "s");
  MP_UI_COL(ui, "app", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
    /* The Screen: the title at the top left (the system tray stays on the right), the content, a status line and
     * the hint bar, which shows the legends of what the focused element and its ancestors handle, with the button
     * glyphs of the system's controls. */
    mp_ui_screen_begin(ui, "screen", &(mp_ui_screen_props){.size = sizeof(mp_ui_screen_props), .title = "Template"});
    /* Back that nothing inside takes leaves the app. */
    mp_ui_handles(ui, MP_UI_ACT_BACK, "Back");
    if (mp_ui_took(ui, MP_UI_ACT_BACK))
      m->leave = true;
    if (mp_ui_list(ui, "items", m->count, &m->focused, row, m,
                   &(mp_ui_list_props){.size = sizeof(mp_ui_list_props), .accept = "Open", .actions = row_actions,
                                       .actions_user = m, .stripes = true,
                                       .empty = &(mp_ui_empty_state_props){.title = "Nothing left"}}))
      m->about_open = true;
    mp_ui_screen_end(ui, status);
    /* Dialogs are modal layers: declared while open, after the screen. */
    if (m->about_open && m->focused < m->count)
      mp_ui_info_dialog(ui, "about", &m->about_open, m->items[m->focused].title, m->items[m->focused].about);
    if (m->remove_open && m->focused < m->count &&
        mp_ui_confirm_dialog(ui, "remove", &m->remove_open, "Remove item", m->items[m->focused].title, "Remove"))
      remove_focused(m);
  }
}
