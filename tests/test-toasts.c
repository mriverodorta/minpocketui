/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Toasts through the public API: validation, the queue, timing and wakeups, focus and actions left to the page and
 * its dialogs, and an icon that fades in with its toast. */
#include <minpocket/ui/ui.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);                                         \
      return 1;                                                                                                        \
    }                                                                                                                  \
  } while (0)

typedef struct model {
  bool dialog;
  int accepted;
  mp_ui_id button;
} model;

static void declare(mp_ui *ui, void *user) {
  model *m = user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG, .fg = MP_UI_C_FG,
            .type = MP_UI_T_SM) {
    MP_UI_ROW(ui, "button", .w = MP_UI_PX(200), .h = MP_UI_PX(40), .focus = MP_UI_FOCUSABLE) {
      m->button = mp_ui_last_id(ui);
      mp_ui_handles(ui, MP_UI_ACT_ACCEPT, "Press");
      if (mp_ui_took(ui, MP_UI_ACT_ACCEPT))
        m->accepted++;
      mp_ui_text(ui, "label", "Button", NULL);
    }
    mp_ui_confirm_dialog(ui, "confirm", &m->dialog, "Confirm", "Really?", "Yes");
    mp_ui_toast_stack(ui, "toasts", NULL);
  }
}

static uint64_t now = 1000000;

static int64_t step(mp_ui *ui, model *m, uint64_t advance_us) {
  now += advance_us;
  return mp_ui_step(ui, declare, m, now);
}

static void press(mp_ui *ui, model *m, mp_ui_action action) {
  now += 1000;
  mp_ui_input(ui, action, true, now);
  mp_ui_input(ui, action, false, now);
  mp_ui_step(ui, declare, m, now);
}

static bool post(mp_ui *ui, uint8_t type, const char *message) {
  return mp_ui_toast_post(ui, "toasts", &(mp_ui_toast){.type = type, .message = message});
}

/* Steps until nothing moves; returns the last due time. */
static int64_t settle(mp_ui *ui, model *m) {
  int64_t due = 0;
  for (int i = 0; i < 40 && due <= 33333; ++i)
    due = step(ui, m, 33333);
  return due;
}

static int timing_and_focus(void) {
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.width = 960, .height = 600});
  CHECK(ui);
  model m = {0};
  CHECK(step(ui, &m, 0) == MP_UI_IDLE);

  /* Validation. */
  char too_long[MP_UI_TOAST_TEXT_MAX + 2];
  memset(too_long, 'a', sizeof too_long - 1);
  too_long[sizeof too_long - 1] = 0;
  CHECK(!mp_ui_toast_post(ui, "toasts", NULL));
  CHECK(!post(ui, MP_UI_TOAST_INFO, NULL));
  CHECK(!post(ui, MP_UI_TOAST_INFO, "  \t"));
  CHECK(!post(ui, MP_UI_TOAST_ERROR + 1, "Bad type"));
  CHECK(!post(ui, MP_UI_TOAST_INFO, too_long));
  CHECK(post(ui, MP_UI_TOAST_INFO, too_long + 1)); /* exactly the maximum */
  CHECK(mp_ui_toast_count(ui, "toasts") == 1);
  mp_ui_toast_clear(ui, "toasts");
  CHECK(mp_ui_toast_count(ui, "toasts") == 0);

  /* The queue holds eight; duplicates are dropped. */
  char text[16];
  for (int i = 0; i < MP_UI_TOAST_QUEUE; ++i) {
    snprintf(text, sizeof text, "Toast %d", i);
    CHECK(post(ui, MP_UI_TOAST_NEUTRAL, text));
  }
  CHECK(!post(ui, MP_UI_TOAST_NEUTRAL, "One more"));
  mp_ui_toast_clear(ui, "toasts");
  CHECK(post(ui, MP_UI_TOAST_INFO, "Copied"));
  CHECK(!post(ui, MP_UI_TOAST_INFO, "  Copied"));
  CHECK(post(ui, MP_UI_TOAST_WARNING, "Copied")); /* another type is another toast */
  CHECK(post(ui, MP_UI_TOAST_ERROR, "A message of exactly forty characters!!!")); /* 2 s + 24 x 25 ms */
  CHECK(post(ui, MP_UI_TOAST_NEUTRAL, "Waits for a free place"));
  CHECK(mp_ui_toast_count(ui, "toasts") == 4);

  /* Shown toasts fade in; then the engine sleeps until the first one is due (2 s after it was shown). */
  uint64_t shown = now + 1000;
  CHECK(step(ui, &m, 1000) == 33333);
  int64_t due = settle(ui, &m);
  CHECK(due != MP_UI_IDLE);
  CHECK((uint64_t)due + now == shown + 2000000);
  CHECK(mp_ui_has_focus(ui, m.button, false)); /* toasts never take focus */
  press(ui, &m, MP_UI_ACT_ACCEPT);
  CHECK(m.accepted == 1);

  /* At their time the first two leave together (a fade) and the queued one takes a free place with its own full
   * duration: 2 s + 6 x 25 ms for its 22 characters, counted from now. */
  uint64_t moved_up = now + (uint64_t)due;
  step(ui, &m, (uint64_t)due);
  CHECK(mp_ui_toast_count(ui, "toasts") == 2);
  due = settle(ui, &m);
  CHECK((uint64_t)due + now == shown + 2600000); /* the 40-character one */
  step(ui, &m, (uint64_t)due);
  CHECK(mp_ui_toast_count(ui, "toasts") == 1);
  due = settle(ui, &m);
  CHECK((uint64_t)due + now == moved_up + 2150000);

  /* A dialog keeps focus and its actions while toasts come and go. */
  m.dialog = true;
  mp_ui_invalidate(ui);
  settle(ui, &m);
  CHECK(!mp_ui_has_focus(ui, m.button, true));
  CHECK(post(ui, MP_UI_TOAST_INFO, "Over the dialog"));
  settle(ui, &m);
  press(ui, &m, MP_UI_ACT_BACK);
  CHECK(!m.dialog);
  CHECK(m.accepted == 1);
  settle(ui, &m);
  CHECK(mp_ui_has_focus(ui, m.button, false));

  /* Once every toast is gone and has faded, the engine is idle again. */
  for (int i = 0; i < 10 && mp_ui_toast_count(ui, "toasts"); ++i) {
    due = settle(ui, &m);
    if (due != MP_UI_IDLE)
      step(ui, &m, (uint64_t)due);
  }
  CHECK(mp_ui_toast_count(ui, "toasts") == 0);
  CHECK(settle(ui, &m) == MP_UI_IDLE);
  mp_ui_destroy(ui);
  return 0;
}

/* An icon fades with its toast: half-way through the fade its pixels lie between the page and the accent. */
static int icon_fade(void) {
  enum { W = 960, H = 600 };
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.width = W, .height = H});
  uint32_t *pixels = calloc((size_t)W * H, sizeof *pixels);
  CHECK(ui && pixels);
  model m = {0};
  step(ui, &m, 0); /* the first frame shows everything at once; the toast comes later */
  static uint8_t icon[MP_UI_TOAST_ICON_SIZE * MP_UI_TOAST_ICON_SIZE];
  memset(icon, 255, sizeof icon);
  CHECK(mp_ui_toast_post(ui, "toasts", &(mp_ui_toast){.type = MP_UI_TOAST_ERROR, .message = "Icon", .icon = icon}));
  step(ui, &m, 1000);
  step(ui, &m, 100000); /* half of the snappy spring (200 ms) */
  mp_ui_target target = {.size = sizeof(target), .pixels = pixels, .width = W, .height = H, .stride = W};
  CHECK(mp_ui_render(ui, &target, NULL, 0) >= 0);
  mp_ui_id root = mp_ui_id_child(0, "root", 0), stack = mp_ui_id_child(root, "toasts", 0);
  mp_ui_id body = mp_ui_id_child(mp_ui_id_child(stack, "toast", 1), "body", 0);
  mp_ui_rect box;
  CHECK(mp_ui_element_box(ui, mp_ui_id_child(body, "icon", 0), &box) == 0);
  CHECK(box.w == MP_UI_TOAST_ICON_SIZE && box.h == MP_UI_TOAST_ICON_SIZE);
  const mp_ui_theme *theme = mp_ui_theme_default();
  uint32_t accent = mp_ui_theme_color(theme, MP_UI_C_DANGER) & 0xffffffu;
  uint32_t mid = pixels[(box.y + 16) * W + box.x + 16] & 0xffffffu;
  CHECK(mid != accent);
  CHECK(mid != (mp_ui_theme_color(theme, MP_UI_C_BG) & 0xffffffu));
  settle(ui, &m);
  target.age = 0; /* repaint everything */
  CHECK(mp_ui_render(ui, &target, NULL, 0) >= 0);
  CHECK((pixels[(box.y + 16) * W + box.x + 16] & 0xffffffu) == accent);
  free(pixels);
  mp_ui_destroy(ui);
  return 0;
}


/* A system overlay: toasts alone on a transparent target, oriented like the MP1 panel. Outside the toasts the
 * buffer stays clear, and the painted bounds are exactly the toasts. */
static void overlay_declare(mp_ui *ui, void *user) {
  (void)user;
  MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1)) {
    mp_ui_toast_stack(ui, "toasts", NULL);
  }
}

static int transparent(void) {
  enum { W = 960, H = 720 };
  mp_ui *ui = mp_ui_create(&(mp_ui_config){.width = W, .height = H});
  uint32_t *pixels = malloc((size_t)W * H * sizeof *pixels);
  CHECK(ui && pixels);
  memset(pixels, 0x55, (size_t)W * H * sizeof *pixels); /* stale contents */
  mp_ui_rect bounds;
  mp_ui_step(ui, overlay_declare, NULL, 0);
  CHECK(mp_ui_painted_bounds(ui, &bounds) == 0 && bounds.w == 0);
  CHECK(post(ui, MP_UI_TOAST_INFO, "Screenshot saved."));
  mp_ui_step(ui, overlay_declare, NULL, 1000);
  mp_ui_step(ui, overlay_declare, NULL, 400000); /* faded in */
  mp_ui_target target = {.size = sizeof(target), .pixels = pixels, .width = H, .height = W, .stride = H,
                         .orientation = MP_UI_ORIENT_270, .flags = MP_UI_TARGET_TRANSPARENT};
  CHECK(mp_ui_render(ui, &target, NULL, 0) >= 0);
  CHECK(mp_ui_painted_bounds(ui, &bounds) == 0);
  CHECK(bounds.x + bounds.w == W - 16 && bounds.y == 16 && bounds.h == 56);
  mp_ui_rect inside = mp_ui_target_rect(&target, (mp_ui_rect){bounds.x + 1, bounds.y + 1, 1, 1});
  mp_ui_rect outside = mp_ui_target_rect(&target, (mp_ui_rect){bounds.x - 1, bounds.y + 1, 1, 1});
  CHECK(pixels[inside.y * H + inside.x] >> 24 == 255);
  CHECK(pixels[outside.y * H + outside.x] == 0);
  CHECK(pixels[0] == 0 && pixels[(size_t)W * H - 1] == 0);
  free(pixels);
  mp_ui_destroy(ui);
  return 0;
}

int main(void) {
  if (timing_and_focus() || icon_fade() || transparent())
    return 1;
  puts("toasts: validation, queue, timing, focus, dialog, icon fade and transparent overlay passed");
  return 0;
}
