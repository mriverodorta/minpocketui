# MinPocket UI

A native C UI framework for MinPocket handhelds and their apps: Tailwind-style design tokens and recipes,
shadcn/Radix-style layered components (headless behaviours plus styled parts), flex and grid layout on a private
[Clay](https://github.com/nicbarker/clay) solver, gamepad focus and actions, springs and FLIP animation, and a retained
engine that repaints only what changed.

**Status: 2.21.1.** UI 2 is the only MinPocket UI: the MinPocket OS draws Home, Settings, its tray and dialogs with
it, and every first-party app (File Manager, Screenshots, Input+, ScreenScraper) is a UI 2 app. The UI 1 library
(`libminpocket-ui.so.1`) left the OS and its SDK at 2.0.0. From 2.0.0 the API and ABI follow
[Semantic Versioning](https://semver.org): additions only within 2.x. 2.1.0 adds text faces and icon sources (proposal 0008); 2.2.0 adds a static library build (see Static linking); 2.3.0 a list layout for the rail and a USB status meter; 2.4.0 a date and time picker; 2.5.0 a button and a progress view; 2.6.0 Up/Down wrap on pages and the rail; 2.7.0 a floating keyboard, a search input and a media list; 2.8.0 images composed by the host in levels (one presenter, proposal 0014); 2.9.0 step dots; 2.10.0 choice cards, a step page and a row's accept legend, and disabled items are no longer focusable (a change of meaning the owner accepted, proposal 0016); 2.11.0 a layout check and a step page with a fixed header and footer around one scrolling body; 2.12.0 a lint for screen code; 2.13.0 a clock icon, a step page picture drawn from an icon and icons sized and centred on the text beside them; 2.14.0 a battery meter (the tray's battery art at any whole size), a status-area size token and a wider hand-drawn-art lint; 2.14.1 fixes a long choice dialog, a keyboard selection and the SDL build; 2.15.0 adds stories, a gallery and an MCP reference, and a layout check for cut text; 2.16.0 a WebAssembly build and story inputs, results and step-by-step scripts for a live Storybook, with no library or ABI change; 2.17.0 ends text cut at its line limit in dots and reports silent cuts in the layout check, scrolls and makes opaque the drawer, and lets a shelf card show an icon and a label; 2.18.0 adds a loading stub that lets programs call `mp_ui_*` directly while the library is opened on first use, and twelve page templates, with no library or ABI change; 2.18.1 fixes wrapped text with a word wider than its box; 2.19.0 adds a usage row; 2.20.0 the motion engine core (curves, tweens with delays, ambient loops and the Animations setting) and motion pictures the host keeps moving (proposal 0018, [docs/MOTION.md](docs/MOTION.md)); 2.21.0 a selected item's highlight that breathes with comets on its edge; 2.21.1 gives choice cards one height and keeps the first letters of a centred word wider than its box. See [docs/DESIGN.md](docs/DESIGN.md) for the
architecture, [docs/COMPONENTS.md](docs/COMPONENTS.md) for the components, [docs/MARKUP.md](docs/MARKUP.md) for
theme markup, [docs/LINT.md](docs/LINT.md) for `tools/mpui-lint.py`, which checks screen code against the UI 2 rules,
[templates/](templates/README.md) for the page templates a screen starts from, and
[docs/STUB.md](docs/STUB.md) for the loading stub (call `mp_ui_*` directly, load the library on first use).

## Writing a MinPocket app

Start from [examples/app-template](examples/app-template): a small app with a Screen, a list, a dialog and the hint
bar, run on the device by the MinPocket UI 2 app host, with a desktop preview and a package target.
[docs/APP-TEMPLATE.md](docs/APP-TEMPLATE.md) walks through it.

## What you get

| | |
|---|---|
| Library | `libminpocket-ui.so.2` (SONAME), version 2.0.0, exports versioned with a symbol map |
| Headers | `#include <minpocket/ui/ui.h>`; every public name starts with `mp_ui_` / `MP_UI_` |
| pkg-config | `minpocket-ui` |
| Default theme | `themes/default/tokens.json`: colour roles, spacing, radius, type, motion, sizes, breakpoints |
| Font | Monogram bitmap font (CC0), compiled in |
| Backends | Any 32-bit pixel buffer (the MinPocket app host renders into the session surface), SDL2 desktop backend for development, headless renderer for golden tests |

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

Options (`meson configure build`): `sdl` (auto/enabled/disabled), `examples`, `tests`, `static_library`.

### Static linking

Programs that cannot load the system library, such as a recovery system, link the same release statically. Build
with `-Dstatic_library=true`: `libminpocket-ui.a` is installed next to the shared library, with every function and
data object in its own section. Link with `-static` and `--gc-sections`, and the program keeps only the components
it uses and what they need:

```sh
meson setup build-static -Dsdl=disabled -Dstatic_library=true
cc -Os -static -ffunction-sections -fdata-sections app.c $(pkg-config --static --cflags --libs minpocket-ui) \
  -Wl,--gc-sections -o app
```

A small settings screen linked this way adds about 64 KB on aarch64 (musl), against about 260 KB for the whole
library. The static archive is checked on glibc and musl (`static` and `static-gc` tests). Two things always stay in:
the built-in tokens and icon masks, and, once a program calls `mp_ui_markup_declare()`, every node type the markup
interpreter can create. The API, behaviour and LGPL terms are the shared library's; a program linked statically must
let users relink it with a changed library (LGPL-2.1 section 6), for example by shipping its object files.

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
- the source audit (below) and a test that proves it blocks planted samples;
- the component stories (`stories/`, [docs/STORIES.md](docs/STORIES.md)): every story lays out with no layout issue
  and passes the screen-code lint, and every public component has at least one.

## Stories, gallery and the MCP reference

Every public component has stories: named examples of it in its real states (empty, longest text, disabled, busy,
many items), written as screens would use it. `tools/mpui-gallery.py` renders them all into one browsable page, and
`tools/mpui-mcp.py` serves the same reference to coding agents over MCP: the components, their declarations and
docs, stories rendered to PNG with their layout check, draft layouts compiled against the library, and the lint. See
[docs/STORIES.md](docs/STORIES.md).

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
examples/picker/        file and folder picker
examples/markup/        a screen from theme markup
examples/app-template/  a MinPocket app to start from (docs/APP-TEMPLATE.md)
tests/                  unit, golden, audit tests
stories/                component stories and mp-ui-stories, their runner (docs/STORIES.md)
tools/                  token and icon generators, ABI check, audit, git hooks, mpui-lint (screen rules), the
                        story gallery and the MCP server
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
