/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* The template's screen: the model (plain data the app owns) and the declare callback that turns it into UI 2
 * components. Nothing here knows about the MinPocket session; app.c runs it on the device and preview.c on a desktop. */
#ifndef APP_TEMPLATE_VIEW_H
#define APP_TEMPLATE_VIEW_H

#include <minpocket/ui/ui.h>

#include <stdbool.h>

enum { TEMPLATE_MAX_ITEMS = 16 };

typedef struct template_item {
  const char *title;
  const char *detail;
  const char *about;
} template_item;

typedef struct template_model {
  template_item items[TEMPLATE_MAX_ITEMS];
  unsigned count;
  unsigned focused;    /* the list's focused row; the list keeps it in range */
  bool about_open;     /* the info dialog for the focused item */
  bool remove_open;    /* the confirm dialog that removes it */
  bool leave;          /* set by Back on the screen: the host returns Home */
} template_model;

/* Fills the model with the sample items. */
void template_init(template_model *m);
/* The declare callback for mp_ui_step(), mp_ui2_host_frame() or mp_ui2_host_run(); user is the template_model. */
void template_declare(mp_ui *ui, void *user);

#endif
