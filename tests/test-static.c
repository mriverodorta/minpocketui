// SPDX-License-Identifier: LGPL-2.1-only
/* Static archive check (2.2.0, option static_library): a settings-style screen linked from libminpocket-ui.a
 * declares, lays out and renders like the shared library: the page title and two rows paint into the target, and a
 * Down press moves the focus and repaints only what changed. Built with --gc-sections; tests/meson.build also checks the result is smaller than the
 * same program linked with the whole archive. */
#include <minpocket/ui/ui.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static bool on = true;
static void declare(mp_ui *ui, void *user)
{
  (void)user;
  mp_ui_page_begin(ui, "page", &(mp_ui_page_props){.size = sizeof(mp_ui_page_props), .title = "Static"}, 0);
  mp_ui_switch_row(ui, "usb", "USB network", &on, NULL);
  mp_ui_nav_row(ui, "logs", "Logs", NULL, NULL);
  mp_ui_page_end(ui);
}

int main(void)
{
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 640, .height = 480});
  if (!ui)
    return 1;
  uint32_t *px = calloc(640 * 480, sizeof *px);
  mp_ui_step(ui, declare, NULL, 0);
  mp_ui_target t = {.size = sizeof t, .pixels = px, .width = 640, .height = 480};
  mp_ui_rect r[MP_UI_MAX_DAMAGE_RECTS];
  int n = mp_ui_render(ui, &t, r, MP_UI_MAX_DAMAGE_RECTS);
  unsigned colours = 0;
  uint32_t seen[8] = {0};
  for (unsigned i = 0; i < 640u * 480u && colours < 8; i++) {
    unsigned k = 0;
    while (k < colours && seen[k] != px[i])
      k++;
    if (k == colours)
      seen[colours++] = px[i];
  }
  /* Down moves the focus to the second row: the next render repaints only part of the screen. */
  mp_ui_input(ui, MP_UI_ACT_DOWN, true, 50000);
  mp_ui_input(ui, MP_UI_ACT_DOWN, false, 60000);
  mp_ui_step(ui, declare, NULL, 100000);
  t.age = 1;
  int moved = mp_ui_render(ui, &t, r, MP_UI_MAX_DAMAGE_RECTS);
  long area = 0;
  for (int i = 0; i < moved; i++)
    area += (long)r[i].w * r[i].h;
  printf("first render %d rects, %u colours; focus move %d rects, %ld px\n", n, colours, moved, area);
  mp_ui_destroy(ui);
  free(px);
  return n > 0 && colours >= 3 && moved > 0 && area > 0 && area < 640L * 480 ? 0 : 1;
}
