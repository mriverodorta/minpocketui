# MinPocket UI

A native C UI framework for MinPocket handhelds and their apps: Tailwind-style design tokens and recipes,
shadcn/Radix-style layered components (headless behaviours plus styled parts), flex and grid layout on a private
[Clay](https://github.com/nicbarker/clay) solver, gamepad focus and actions, springs and FLIP animation, and a retained
engine that repaints only what changed.

**Status: 2.0.0-pre.3, a settings screen.** Tokens and recipes, the retained engine (IDs, state store, layout, render
list, damage), the primitives, gamepad input and focus, scrolling, springs and presence, modal layers, icons and the
settings components (page, rail, rows, dialogs, legend bar), with headless golden tests. Overlays, composition
layers and the remaining components land in the following pre-releases. Breaking changes are allowed until 2.0.0.
See [docs/DESIGN.md](docs/DESIGN.md) for the architecture and roadmap.

## What you get

| | |
|---|---|
| Library | `libminpocket-ui.so.2` (SONAME), version 2.0.0-pre.3, exports versioned with a symbol map |
| Headers | `#include <minpocket/ui/ui.h>`; every public name starts with `mp_ui_` / `MP_UI_` |
| pkg-config | `minpocket-ui` |
| Default theme | `themes/default/tokens.json`: colour roles, spacing, radius, type, motion, sizes, breakpoints |
| Font | Monogram bitmap font (CC0), compiled in |
| Backends | Device backend (later), SDL2 desktop backend for development, headless renderer for golden tests |

## Using the library

Apps link the SONAME only and never require a version. The system can replace the library with a newer 2.x at any
time, so check capabilities at run time:

```c
#include <minpocket/ui/ui.h>
#include <stdio.h>

int main(void) {
  printf("MinPocket UI %s\n", mp_ui_version());
  if (!mp_ui_has(MP_UI_FEATURE_CORE))
    return 1;
  return 0;
}
```

```sh
cc app.c $(pkg-config --cflags --libs minpocket-ui)
```

Feature identifiers are never reused, and an unknown identifier simply returns `false`.

## Declaring a screen

A screen declares its tree from a callback with token-only styles. The engine keeps IDs, state, layout and the render
list, and repaints only the rectangles that changed:

```c
static void declare(mp_ui *ui, void *user) {
  const model *m = user;
  MP_UI_COL(ui, "page", .p = MP_UI_SP_8, .gap = MP_UI_SP_3, .bg = MP_UI_C_BG) {
    mp_ui_text(ui, "title", "Display", &(mp_ui_style){.type = MP_UI_T_XL});
    MP_UI_ROW(ui, "row", .w = MP_UI_GROW(1), .h = MP_UI_FIXED(MP_UI_SZ_ROW_SM), .px = MP_UI_SP_4,
              .align = MP_UI_ALIGN_CENTER, .bg = MP_UI_C_SURFACE) {
      mp_ui_text(ui, "label", "Brightness", NULL);
      mp_ui_spacer(ui, "fill");
      mp_ui_text(ui, "value", m->brightness_text, &(mp_ui_style){.fg = MP_UI_C_FG_MUTED});
    }
  }
}

mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 640, .height = 480});
/* each frame: */
mp_ui_step(ui, declare, &model, now_us);  /* declares only after mp_ui_invalidate() */
mp_ui_rect damage[MP_UI_MAX_DAMAGE_RECTS];
mp_ui_target target = {.size = sizeof(mp_ui_target), .pixels = pixels, .width = 640, .height = 480,
                       .age = buffer_age}; /* .orientation for a rotated panel */
int n = mp_ui_render(ui, &target, damage, MP_UI_MAX_DAMAGE_RECTS);
/* present the n damage rectangles */
```

`examples/hello/hello.c` is a complete program. `mp_ui_set_perf_hud(ui, true)` shows frame statistics in the
top-right corner (`mp-ui-hello --hud`), and `mp_ui_stats_get()` returns the same numbers to code.

## Building

Requirements: a C11 compiler, [Meson](https://mesonbuild.com) 1.3 or newer, Ninja and Python 3. SDL2 is optional
(desktop backend and example).

```sh
meson setup build
meson compile -C build
meson test -C build
./build/examples/hello/mp-ui-hello              # window with the library version (needs SDL2)
./build/examples/hello/mp-ui-hello --headless hello.ppm
```

Cross build for 64-bit ARM Linux (glibc), with the Debian/Ubuntu `gcc-aarch64-linux-gnu` toolchain:

```sh
meson setup build-aarch64 --cross-file cross/aarch64-linux-gnu.ini -Dsdl=disabled
meson compile -C build-aarch64
```

Add `--cross-file cross/aarch64-qemu.ini` to run the tests under `qemu-user`.

The library uses only portable C library calls and supports both glibc and musl. For musl (for example a
Buildroot-based system image):

```sh
meson setup build-musl --cross-file cross/aarch64-linux-musl.ini -Dsdl=disabled
```

To use another toolchain prefix, add a second cross file that overrides `[binaries]`. To run the tests on an
aarch64 host, also set `exe_wrapper` to the toolchain's `ld-musl-aarch64.so.1` and `needs_exe_wrapper = true` under
`[properties]`.

Options (`meson configure build`): `sdl` (auto/enabled/disabled), `examples`, `tests`.

## Tests

`meson test` runs:

- unit tests for the API, the text renderer, tokens and recipes, the engine (layout boxes, damage, buffer age,
  errors), the ID/state store, input and focus (routing, repeat, layers, scrolling), motion, icons and the settings
  components driven by actions;
- headless golden images of the primitives (box, row, col, stack, text, image), a settings page, a choice dialog,
  the perf HUD and a synthetic fixture
  (`tests/golden/`, pinned in `SHA256SUMS`; regenerate with `MP_UI_UPDATE_GOLDEN=1`);
- the ABI check: exported symbols must match `src/libminpocket-ui.map`, carry its version node, use the `mp_ui_`
  prefix, and include nothing from Clay; public headers never mention Clay;
- token and font table validation;
- the source audit (below) and a test that proves it blocks planted samples.

CI (GitHub Actions) runs the same on Linux x86_64 with GCC, Clang and Clang with sanitizers, on musl (Alpine), on an
aarch64 glibc cross build under qemu, and on macOS with SDL2.

## Source audit

`tools/audit.py` blocks private or unsafe material: credentials and keys, environment and Wi-Fi files, personal paths
and addresses, images and firmware or game files, and any binary that is not an approved synthetic golden image.
Enable the git hooks once per clone:

```sh
tools/install-hooks.sh
```

The pre-commit hook scans the staged files, the pre-push hook every commit being pushed, and CI the whole history.

## Repository layout

```
include/minpocket/ui/   public headers
src/                    library sources (engine, render, Clay layout glue, canvas, backends) and the symbol map
vendor/clay/            Clay 0.14, zlib, private solver (modified, see its README)
vendor/pixelarticons/   16 Pixelarticons SVGs, MIT
icons/                  original button glyphs
fonts/monogram/         Monogram font, CC0
themes/default/         default design tokens
examples/hello/         desktop / headless example
examples/settings/      settings screen built from the components
examples/bench/         timing of the engine
examples/home-proto/    default Home on UI 2, timed while scrolling (phase 6 draw paths)
tests/                  unit, golden, audit tests
tools/                  token and icon generators, ABI check, audit and git hooks
cross/                  Meson cross files
docs/                   design document and API proposals
```

## Licence

MinPocket UI is free software: you can redistribute it and/or modify it under the terms of the GNU Lesser General
Public License, version 2.1 only (`LGPL-2.1-only`, see [LICENSE](LICENSE)). Applications, including closed-source
ones, may link the shared library dynamically.

Copyright (C) 2026 Maikel Dorta.

Third-party components keep their own licences: see [THIRD_PARTY.md](THIRD_PARTY.md).

Contributions are welcome under the [Developer Certificate of Origin](CONTRIBUTING.md).
