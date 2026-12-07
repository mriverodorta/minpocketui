/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* The synthetic host model behind tests/markup/fixture.json, shared by test-markup and the markup goldens. */
#ifndef MP_UI_TEST_MARKUP_HOST_H
#define MP_UI_TEST_MARKUP_HOST_H

#include <minpocket/ui/ui.h>

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct markup_host {
  unsigned games, consoles, menu_items;
  unsigned selected_game, selected_console, selected_menu;
  char last_action[64];
  char last_source[64];
  unsigned last_index;
  unsigned components;
  char text[8][64];
  unsigned next_text;
} markup_host;

/* Pictures: solid tiles in distinct colours (art blue, cards red and green alternating, logo white). */
static uint32_t host_art[64 * 48], host_card_a[30 * 20], host_card_b[30 * 20], host_logo[8 * 8];
static const mp_ui_image host_art_im = {sizeof(mp_ui_image), host_art, 64, 48, 64, 1, 1};
static const mp_ui_image host_card_a_im = {sizeof(mp_ui_image), host_card_a, 30, 20, 30, 1, 1};
static const mp_ui_image host_card_b_im = {sizeof(mp_ui_image), host_card_b, 30, 20, 30, 1, 1};
static const mp_ui_image host_logo_im = {sizeof(mp_ui_image), host_logo, 8, 8, 8, 1, 0};

/* The theme's 24 colour roles (a Tokyo Night Storm-like set; background first). */
static const uint32_t host_roles[MP_UI_MARKUP_ROLES] = {
    0x24283b, 0x1f2335, 0xc0caf5, 0xa9b1d6, 0x7dcfff, 0xc0caf5, 0x151827, 0x414868, 0x565f89, 0x414868,
    0x1b1e2e, 0x565f89, 0x9ece6a, 0xe0af68, 0xf7768e, 0xe0e6ff, 0x151827, 0x2a2f45, 0x30364f, 0xffffff,
    0x000000, 0x7aa2f7, 0xbb9af7, 0x30364f};

static void host_images(void) {
  for (int i = 0; i < 64 * 48; ++i)
    host_art[i] = 0xff3060c0u;
  for (int i = 0; i < 30 * 20; ++i) {
    host_card_a[i] = 0xffc03030u;
    host_card_b[i] = 0xff30a050u;
  }
  for (int i = 0; i < 8 * 8; ++i)
    host_logo[i] = 0xffffffffu;
}

static const char *host_text(markup_host *h, const char *name, unsigned n) {
  char *out = h->text[h->next_text++ % 8];
  snprintf(out, 64, "%s %u", name, n);
  return out;
}

static bool host_value(void *user, const char *binding, const char *source, unsigned index, mp_ui_markup_value *out) {
  markup_host *h = user;
  if (!source) {
    if (!strcmp(binding, "home.selected.background")) {
      out->image = &host_art_im;
      out->picture = 1;
    } else if (!strcmp(binding, "home.selected.title")) {
      out->text = host_text(h, "Game", h->selected_game);
    } else if (!strcmp(binding, "home.selected.metadata")) {
      out->text = "2004 - Synthetic Studio";
    } else if (!strcmp(binding, "home.selected.description")) {
      out->text = "A synthetic description that is long enough to wrap onto more than one line of text, and then "
                  "onto a third line that the markup cuts with an ellipsis because it allows three lines.";
    } else if (!strcmp(binding, "home.has_games")) {
      out->number = h->games > 0;
    } else {
      return false;
    }
    return true;
  }
  bool games = !strcmp(source, "home.games"), consoles = !strcmp(source, "home.consoles");
  if (!strcmp(binding, "item.image") && games) {
    out->image = index % 2 ? &host_card_b_im : &host_card_a_im;
    out->picture = 100 + index;
  } else if (!strcmp(binding, "item.title")) {
    out->text = host_text(h, games ? "Game" : consoles ? "Console" : "Item", index);
  } else if (!strcmp(binding, "item")) {
    out->action = games ? "launch" : NULL;
    out->flags = consoles && index == 2 ? MP_UI_MARKUP_DISABLED : 0;
  } else {
    return false;
  }
  return true;
}

static bool host_asset(void *user, const char *name, mp_ui_markup_value *out) {
  (void)user;
  if (strcmp(name, "logo"))
    return false;
  out->image = &host_logo_im;
  out->picture = 2;
  return true;
}

static unsigned host_count(void *user, const char *source) {
  markup_host *h = user;
  return !strcmp(source, "home.games") ? h->games : !strcmp(source, "home.consoles") ? h->consoles
         : !strcmp(source, "menu.items")  ? h->menu_items
                                          : 0;
}

static unsigned *host_selected(markup_host *h, const char *source) {
  return !strcmp(source, "home.games") ? &h->selected_game : !strcmp(source, "home.consoles") ? &h->selected_console
         : !strcmp(source, "menu.items")  ? &h->selected_menu
                                          : NULL;
}

static unsigned host_selection(void *user, const char *source) {
  unsigned *s = host_selected(user, source);
  return s ? *s : 0;
}

static void host_select(void *user, const char *source, unsigned index) {
  unsigned *s = host_selected(user, source);
  if (s)
    *s = index;
}

static void host_action(void *user, const char *action, const char *source, unsigned index) {
  markup_host *h = user;
  snprintf(h->last_action, sizeof(h->last_action), "%s", action);
  snprintf(h->last_source, sizeof(h->last_source), "%s", source ? source : "");
  h->last_index = index;
}

static void host_component(mp_ui *ui, void *user, const char *kind, const char *binding, const char *source,
                           unsigned index, bool focused) {
  markup_host *h = user;
  (void)source, (void)index, (void)focused;
  if (!strcmp(kind, "component") && !strcmp(binding, "shell.clock")) {
    h->components++;
    mp_ui_text(ui, "time", "12:00",
               &(mp_ui_style){.size = sizeof(mp_ui_style), .type = MP_UI_T_SM, .fg = MP_UI_C_FG_MUTED});
  }
}

static mp_ui_markup_bindings host_bindings(markup_host *h) {
  return (mp_ui_markup_bindings){.size = sizeof(mp_ui_markup_bindings),
                                 .user = h,
                                 .value = host_value,
                                 .asset = host_asset,
                                 .count = host_count,
                                 .selection = host_selection,
                                 .select = host_select,
                                 .action = host_action,
                                 .component = host_component,
                                 .roles = host_roles};
}

/* Reads a whole file; NULL on failure. */
static void *host_read(const char *path, size_t *bytes) {
  FILE *f = fopen(path, "rb");
  if (!f)
    return NULL;
  void *data = malloc(256 * 1024);
  *bytes = data ? fread(data, 1, 256 * 1024, f) : 0;
  fclose(f);
  return data;
}

#endif
