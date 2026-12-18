// SPDX-License-Identifier: LGPL-2.1-only
/* A stand-in for an older libminpocket-ui.so.2 in tests/test-stub.c: it has mp_ui_has() and nothing else. */
#include <stdbool.h>

__attribute__((visibility("default"))) bool mp_ui_has(int feature);
bool mp_ui_has(int feature)
{
  return feature == 1;
}
