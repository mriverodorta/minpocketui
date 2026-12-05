# Changelog

All notable changes are listed here. The project follows [Semantic Versioning](https://semver.org); breaking changes
are allowed during `2.0.0-pre.N`.

## 2.0.0-pre.2 (unreleased)

Foundations (roadmap phase 1), as approved in [proposal 0001](docs/proposals/0001-pre2-foundations-api.md).

- Tokens (`<minpocket/ui/tokens.h>`): enums for colour roles, spacing, type, radius, border, sizes, durations and
  springs; the built-in default theme (`mp_ui_theme_default()`) and token lookups. `mp_ui_theme_load()` returns
  `ENOSYS` until the theme compiler lands.
- Styles and recipes (`<minpocket/ui/style.h>`): token-only `mp_ui_style` (zero = inherit/default), lengths
  `MP_UI_FIT`, `MP_UI_GROW(n)`, `MP_UI_FIXED(size)`, `MP_UI_PCT(p)`, recipes with variants, sizes and state
  overlays (`mp_ui_recipe_resolve()`, `mp_ui_style_merge()`).
- Engine (`<minpocket/ui/engine.h>`): `mp_ui_create()`/`destroy()`/`invalidate()`/`resize()`; declaration with
  `mp_ui_open()`/`close()`, `mp_ui_open_stack()`, `mp_ui_text()`, `mp_ui_image_element()`, `mp_ui_spacer()` and
  the block macros `MP_UI_BOX`, `MP_UI_ROW`, `MP_UI_COL`, `MP_UI_STACK`; IDs hashed from (parent, key, index);
  `mp_ui_element_box()` and `mp_ui_last_error()`. Config structs start with `size` for compatibility.
- Layout on the private Clay solver; text wrap by words, line caps and single-line ellipsis with the Monogram metrics.
- Render (`<minpocket/ui/render.h>`, `<minpocket/ui/run.h>`): `mp_ui_step()` declares only when invalidated and
  returns `MP_UI_IDLE` when nothing is due; `mp_ui_render()` paints the damage for a target's buffer age (up to 16
  merged rectangles, full repaint above half the screen or for unknown age).
- Perf HUD (`<minpocket/ui/run.h>`): `mp_ui_stats_get()` returns frame statistics (steps, declarations, idle
  steps, declare/layout/diff/render times, elements, commands, damage, painted area); `mp_ui_set_perf_hud()` shows
  them in an overlay in the top-right corner. The HUD only repaints its corner after a step that declared, so an idle
  screen stays idle. `mp-ui-hello --hud` shows it.
- New features: `MP_UI_FEATURE_TOKENS`, `_STYLE`, `_ENGINE`, `_RENDER`, `_STEP`, `_PERF_HUD`. 31 exported symbols
  in `MINPOCKET_UI_2.0`.
- `mp-ui-hello` declares its screen with the engine; `mp-ui-bench` times create, step, render and the idle loop
  on a settings-like screen (public API only).
- Tests: engine (layout boxes, damage, buffer age, errors, scale), ID/state store, statistics and HUD damage, and
  headless goldens of the primitives and the HUD.

On the MP1 (960x720): step 0.12-0.18 ms, value repaint ~0.01 ms, focus repaint ~0.14 ms, first full paint ~9 ms,
1 wakeup in 30 s idle. Against the v1 SDK workspace component on the same screen and toolchain: 11-25x less CPU per
update (v1 repaints the whole screen each time), the same cost for a full repaint, and the same idle behaviour.
Rendering is CPU only in this release; the 2D blitter, GLES and display-plane backends come with roadmap phase 3.
- musl support is tested: `cross/aarch64-linux-musl.ini` and a CI job on Alpine. The suite also passes with the
  MinPocket Buildroot musl toolchain (gcc 13.4, cortex-a55).

## 2.0.0-pre.1 (unreleased)

Project skeleton.

- Library `libminpocket-ui.so.2` (SONAME `.so.2`) with symbol version node `MINPOCKET_UI_2.0`, pkg-config
  `minpocket-ui`, headers under `<minpocket/ui/...>`.
- Public API: `mp_ui_version()` and `mp_ui_has()` with `MP_UI_FEATURE_CORE`.
- Default theme tokens (`themes/default/tokens.json`), validated at build time: Tokyo Night Storm palette with
  19 colour roles, Monogram type scales, square corners and the sizes of the current MinPocket Default theme.
- Monogram bitmap font (CC0) compiled in; vendored Clay 0.14 (zlib) as a private solver, not exported.
- Internal software canvas, SDL2 desktop backend stub and headless PPM output.
- `mp-ui-hello` example (window or `--headless`).
- Tests: API, text, synthetic golden image, ABI/symbol-map check, tokens, font table, source audit.
- Source audit with pre-commit and pre-push hooks; GitHub Actions for Linux x86_64 (GCC, Clang, sanitizers),
  aarch64 cross build under qemu, macOS, audit and DCO.
