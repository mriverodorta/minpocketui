# Contributing

Thank you for helping. MinPocket UI is pre-release (2.0.0-pre.N): APIs can still change, so open an issue to discuss
larger changes before writing them.

## Developer Certificate of Origin

Every commit must be signed off under the [Developer Certificate of Origin 1.1](https://developercertificate.org).
By adding a `Signed-off-by` line you certify that you wrote the change or otherwise have the right to submit it under
the project's licence (LGPL-2.1-only). Sign off with your real name:

```sh
git commit -s
```

which adds a trailer like `Signed-off-by: Your Name <you@example.com>` matching the commit author. CI rejects pull
requests with commits that lack it.

## Before you open a pull request

```sh
tools/install-hooks.sh          # once per clone: source audit on commit and push
meson setup build -Dwerror=true
meson compile -C build
meson test -C build
clang-format -i <changed C files>
```

- New C files start with `/* SPDX-License-Identifier: LGPL-2.1-only */` and a copyright line.
- Public names use the `mp_ui_` / `MP_UI_` prefix; internal names use `mp_ui__`.
- No Clay type, macro or header in `include/`. Clay is a private solver.
- New public functions go into `src/libminpocket-ui.map`. After 2.0.0, existing version nodes are frozen and new
  symbols go in a new node.
- Public structs are configuration structs with zero-value defaults; append new fields only.
- Golden images are synthetic fixtures only (see `tests/golden/README.md`).
- Do not commit credentials, device captures, game artwork, personal paths or addresses. The audit blocks them; do not
  weaken its rules to get a change through.

## Reporting bugs

Open a GitHub issue with the version (`mp-ui-hello --version`), platform and steps to reproduce. For security
problems, follow [SECURITY.md](SECURITY.md) instead.
