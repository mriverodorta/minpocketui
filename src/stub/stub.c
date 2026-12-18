/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* The loading stub's runtime (include/minpocket/ui/stub.h): opens libminpocket-ui.so.2 once and binds the table the
 * generated trampolines jump through (tools/mpui-stub.py). */
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <minpocket/ui/stub.h>

#include "stub-runtime.h"

static pthread_once_t once = PTHREAD_ONCE_INIT;
static const char *wanted = "libminpocket-ui.so.2";
static bool loaded;
static unsigned unbound;
static char error[256];
static bool bound[4096]; /* by table index; the map has far fewer functions */

void mp_ui__stub_unbound(unsigned index)
{
  const char *name = index < mp_ui__stub_count ? mp_ui__stub_names[index] : "?";
  if (loaded)
    fprintf(stderr, "minpocket-ui stub: %s is not in the loaded libminpocket-ui.so.2 (an older UI 2): check "
                    "mp_ui_has() before calling it\n", name);
  else
    fprintf(stderr, "minpocket-ui stub: %s called before mp_ui_stub_load() succeeded%s%s\n", name,
            error[0] ? ": " : "", error);
  abort();
}

static void load(void)
{
  void *library = dlopen(wanted, RTLD_NOW | RTLD_LOCAL);
  if (!library) {
    const char *e = dlerror();
    snprintf(error, sizeof error, "%s", e ? e : "dlopen failed");
    return;
  }
  if (mp_ui__stub_count > sizeof bound / sizeof bound[0])
    abort();
  for (unsigned i = 0; i < mp_ui__stub_count; ++i) {
    void *symbol = dlsym(library, mp_ui__stub_names[i]);
    if (symbol) {
      mp_ui__stub_table[i] = symbol;
      bound[i] = true;
    }
    else
      ++unbound;
  }
  loaded = true;
}

bool mp_ui_stub_open(const char *path)
{
  if (path)
    wanted = path; /* read only by the one load() pthread_once runs */
  pthread_once(&once, load);
  return loaded;
}

bool mp_ui_stub_load(void)
{
  return mp_ui_stub_open(NULL);
}

const char *mp_ui_stub_error(void)
{
  return error[0] ? error : NULL;
}

unsigned mp_ui_stub_unbound(void)
{
  return unbound;
}

bool mp_ui_stub_bound(const char *name)
{
  if (!loaded || !name)
    return false;
  for (unsigned i = 0; i < mp_ui__stub_count; ++i)
    if (!strcmp(mp_ui__stub_names[i], name))
      return bound[i];
  return false;
}
