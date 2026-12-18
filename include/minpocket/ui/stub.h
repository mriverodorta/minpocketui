/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#ifndef MINPOCKET_UI_STUB_H
#define MINPOCKET_UI_STUB_H

/* The UI 2 loading stub (2.18.0, docs/STUB.md): link libminpocket-ui-stub.a (pkg-config minpocket-ui-stub) instead
 * of libminpocket-ui.so.2 and call mp_ui_* directly; the library is opened only when mp_ui_stub_load() is first
 * called, so a program that starts before it needs UI 2 (a launcher, for boot speed) does not pay for it at start.
 * Linux on x86_64 and aarch64. Not part of libminpocket-ui.so.2: these functions live in the stub archive.
 *
 *   if (!mp_ui_stub_load() || !mp_ui_has(MP_UI_FEATURE_STATUS_BAR))
 *     return NULL;  // no UI 2, or one too old: the screen falls back as before
 *   mp_ui *ui = mp_ui_create(...);
 *
 * Call mp_ui_stub_load() (or mp_ui_stub_open()) before any other mp_ui_* function: a function called while UI 2 is
 * not loaded, or one the loaded library lacks (an older UI 2), writes its name to stderr and aborts. Check what an
 * older library may lack with mp_ui_has() as without the stub. */

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Opens libminpocket-ui.so.2 (dlopen, RTLD_NOW | RTLD_LOCAL) and binds every mp_ui_* function it has. The first call
 * does the work; later calls return its result at once. Thread-safe. */
bool mp_ui_stub_load(void);

/* The same with another file name or path (tests, a library outside the search path). Only the first call of
 * mp_ui_stub_load() or mp_ui_stub_open() in a process opens a library; later ones return its result. */
bool mp_ui_stub_open(const char *path);

/* Why the load failed (dlerror() text), or NULL after a successful load or before any. */
const char *mp_ui_stub_error(void);

/* Functions of this stub the loaded library lacks (0 when nothing is loaded yet). */
unsigned mp_ui_stub_unbound(void);

/* true when the loaded library has the function `name` ("mp_ui_icon"). For a function no feature flag covers; prefer
 * mp_ui_has() where one does. false before a successful load and for names the stub does not know. */
bool mp_ui_stub_bound(const char *name);

#ifdef __cplusplus
}
#endif

#endif
