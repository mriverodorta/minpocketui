/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* The template on the device: the MinPocket UI 2 app host runs the screen inside a MinPocket app. It renders into
 * the session's surface, feeds the controller with the system's controls policy, repaints on return to the
 * foreground and asks for the motion boost while the screen moves; the app only supplies the model and declare. */
#include <minpocket-ui2-host.h>

#include "view.h"

typedef struct app {
  mp_client *client;
  template_model model;
} app;

/* The screen's declare, plus what only the device does: Back on the screen returns Home. */
static void declare(mp_ui *ui, void *user)
{
  app *a = user;
  template_declare(ui, &a->model);
  if (a->model.leave) {
    a->model.leave = false;
    mp_client_home(a->client);
  }
}

int main(void)
{
  app a = {0};
  template_init(&a.model);
  a.client = mp_client_open(0);
  if (!a.client)
    return 1;
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 960, .height = 720});
  mp_ui2_host *host = ui ? mp_ui2_host_create(a.client, ui) : NULL;
  /* With no descriptors of its own the app lets the host run the loop; it returns when the session quits the app.
   * An app that waits on its own descriptor uses mp_ui2_host_frame() and mp_client_wait() instead (see the docs). */
  int rc = host ? mp_ui2_host_run(host, declare, &a, NULL) : -1;
  mp_ui2_host_destroy(host);
  mp_ui_destroy(ui);
  mp_client_close(a.client);
  return rc ? 1 : 0;
}
