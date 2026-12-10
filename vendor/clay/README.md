# Clay 0.14, MinPocket fork (vendored, internal)

[Clay](https://github.com/nicbarker/clay) is a single-header C layout library by Nic Barker, released under the
zlib/libpng licence (`LICENSE.md`, which must stay with this file).

`clay.h` here is copied unchanged from the MinPocket fork,
[mriverodorta/minpocket-clay](https://github.com/mriverodorta/minpocket-clay), branch `minpocket`, commit `8c225b5`:
Clay v0.14 plus MinPocket's changes, one commit each, listed in the fork's `MINPOCKET.md`. The file is marked as
modified in its header (zlib licence, clause 2). Do not edit it here: change the fork, then copy the file again and
update the commit above.

MinPocket UI uses Clay only as a **private** flex solver behind its internal layout interface. No Clay type, macro or
symbol is part of the MinPocket UI API or ABI:

- public headers under `include/` never include `clay.h`;
- the shared library is linked with hidden visibility and a symbol version map, so no `Clay_*` symbol is exported;
- `tools/abi-check.py` (run by `meson test`) fails the build if one leaks.

`src/layout/clay-impl.c` defines `CLAY_DISABLE_DEBUG_VIEW` (a fork change), so Clay's debug view is not compiled in.

Hosts that use scroll containers call `Clay_UpdateScrollContainers` before each layout so that obsolete clip records are
reclaimed; the doubled clip budget (a fork change) covers the overlap of a replaced frame. That is a usage rule, not a
source change.
