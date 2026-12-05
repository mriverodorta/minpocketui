# Changelog

All notable changes are listed here. The project follows [Semantic Versioning](https://semver.org); breaking changes
are allowed during `2.0.0-pre.N`.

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
