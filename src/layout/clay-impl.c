/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* The one translation unit that compiles the vendored Clay solver. Clay is
 * private: it is built with hidden visibility, the version map exports none of
 * its symbols, and no public header includes it. */
#define CLAY_IMPLEMENTATION
#define CLAY_DISABLE_DEBUG_VIEW /* minpocket-clay: the debug view is never used; leave it out (2.2.0) */
#include "clay.h"
