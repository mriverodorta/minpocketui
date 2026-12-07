# Clay 0.14 (vendored, internal)

[Clay](https://github.com/nicbarker/clay) is a single-header C layout library by Nic Barker, released under the
zlib/libpng licence (`LICENSE.md`, which must stay with this file).

MinPocket UI uses Clay only as a **private** flex solver behind its internal layout interface. No Clay type, macro or
symbol is part of the MinPocket UI API or ABI:

- public headers under `include/` never include `clay.h`;
- the shared library is linked with hidden visibility and a symbol version map, so no `Clay_*` symbol is exported;
- `tools/abi-check.py` (run by `meson test`) fails the build if one leaks.

## Changes from upstream

This copy is a modified version of Clay 0.14, as the zlib licence requires us to mark plainly:

| Change | Where | Why |
|---|---|---|
| Header comment saying the file was modified | `clay.h`, lines 2–3 | zlib licence, clause 2 |
| Persistent scroll/clip storage is sized at twice the configured element budget instead of a fixed 10 containers | `patches/0001-scroll-container-budget.patch` | Declarative trees can contain more than ten clipped components; memory sizing uses the same arena path |
| A clip on the cross axis no longer grows the parent's grow children to their content (upstream does it for scroll panels) | `patches/0002-clip-cross-axis-no-content-growth.patch` | MinPocket UI scrolls along the main axis only, so the growth only reached plain clipped boxes: a grow child holding long text widened past its clipped parent instead of wrapping (2.0.0-pre.16, theme markup) |
| `Clay_ClipElementConfig.drawOnly`: a clip that only clips drawing, so its children still compress along the clipped axis (upstream never compresses inside a clip, as for scroll panels) | `patches/0003-clip-draw-only.patch` | `mp_ui_style.clip` means "clip children to this box"; scroll containers keep the upstream behaviour. Without it a row with a clip kept a grow text column at its one-line width and pushed its siblings out (2.0.0-pre.16, theme markup) |

Hosts that use scroll containers call `Clay_UpdateScrollContainers` before each layout so that obsolete clip records are
reclaimed; the doubled budget covers the overlap of a replaced frame. That is a usage rule, not a source change.

When updating Clay, start from the upstream release, re-apply every patch in `patches/`, keep the marker comment, and
update this table.
