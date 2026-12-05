/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Internal: ID hashing and the per-element state store. */
#include <stdio.h>
#include <string.h>

#include "internal.h"

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);                                         \
      return 1;                                                                                                        \
    }                                                                                                                  \
  } while (0)

static int touch_a;

static void declare(mp_ui *ui, void *user) {
  (void)user;
  MP_UI_COL(ui, "root", .bg = MP_UI_C_BG) {
    if (touch_a) {
      bool created;
      int *v = mp_ui__state_get(ui, mp_ui_id_of(ui, "a", 0), sizeof(int), &created);
      if (v)
        (*v)++;
    }
  }
}

int main(void) {
  CHECK(mp_ui__make_id(0, "a", 0) != mp_ui__make_id(0, "a", 1));
  CHECK(mp_ui__make_id(0, "a", 0) != mp_ui__make_id(1, "a", 0));
  CHECK(mp_ui__make_id(0, "a", 0) == mp_ui__make_id(0, "a", 0));
  CHECK(mp_ui__make_id(0, NULL, 0) != 0);

  mp_ui *ui = mp_ui_create(&(mp_ui_config){.width = 64, .height = 64});
  CHECK(ui);
  bool created = false;
  CHECK(mp_ui__state_get(ui, 0, 4, &created) == NULL);
  CHECK(mp_ui__state_get(ui, 7, 4096, &created) == NULL);
  int *p = mp_ui__state_get(ui, 7, sizeof(int), &created);
  CHECK(p && created && *p == 0);
  *p = 5;
  int *q = mp_ui__state_get(ui, 7, sizeof(int), &created);
  CHECK(q == p && !created && *q == 5);

  /* An entry that is touched while declaring survives; untouched ones age out. */
  touch_a = 1;
  for (int i = 0; i < 5; ++i) {
    mp_ui_invalidate(ui);
    mp_ui_step(ui, declare, NULL, 0);
  }
  int *a = mp_ui__state_get(ui, mp_ui__make_id(mp_ui_id_of(ui, "root", 0), "a", 0), sizeof(int), &created);
  CHECK(a && !created && *a == 5);
  int *gone = mp_ui__state_get(ui, 7, sizeof(int), &created);
  CHECK(gone && created && *gone == 0); /* id 7 was evicted and starts fresh */

  /* Fill the store: it reports full instead of overwriting. */
  int stored = 0;
  for (uint32_t id = 1000; id < 1000 + 2 * MP_UI__STATE_SLOTS; ++id)
    stored += mp_ui__state_get(ui, id, 8, &created) != NULL;
  CHECK(stored == MP_UI__STATE_SLOTS - 2); /* two slots already in use */
  mp_ui_destroy(ui);
  return 0;
}
