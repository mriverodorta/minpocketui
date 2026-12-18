# Loading stub

`libminpocket-ui-stub.a` (2.18.0) lets a program call `mp_ui_*` directly and still open `libminpocket-ui.so.2` only
when it first needs it. It is the [Implib.so](https://github.com/yugr/Implib.so) approach, generated from the
library's own symbol version map, so it always has exactly the functions the library exports.

Use it when a program must start without UI 2 (a launcher that shows its first frame before UI 2 is read from disk,
a tool that has a non-UI mode). Everything else links the shared library as usual (`pkg-config minpocket-ui`).

## Use

```c
#include <minpocket/ui/ui.h>
#include <minpocket/ui/stub.h>

if (!mp_ui_stub_load() || !mp_ui_has(MP_UI_FEATURE_STATUS_BAR))
  return NULL; /* no UI 2, or one too old: fall back */
mp_ui *ui = mp_ui_create(&(mp_ui_config){.size = sizeof(mp_ui_config), .width = 960, .height = 72});
```

```sh
cc screen.c $(pkg-config --cflags --libs minpocket-ui-stub)   # -lminpocket-ui-stub -ldl -pthread
```

- `mp_ui_stub_load()` opens the library (`dlopen`, `RTLD_NOW | RTLD_LOCAL`) and binds every function it has. Only the
  first call works; later calls return its result. It is thread-safe.
- `mp_ui_stub_open(path)` does the same with another file (tests, a library outside the search path).
- `mp_ui_stub_error()` gives the `dlerror()` text after a failed load.
- `mp_ui_stub_unbound()` counts the stub's functions the loaded library lacks; `mp_ui_stub_bound(name)` tells whether
  one is there, for a function no feature flag covers.

Check what an older library may lack with `mp_ui_has()`, as without the stub: every function added after 2.0 comes
with a feature flag. A function called before a successful load, or one the loaded library lacks, writes its name to
stderr and aborts, instead of jumping to nowhere.

## How it works

`tools/mpui-stub.py` reads `src/libminpocket-ui.map` and writes one trampoline per exported function: a jump through
a table entry (x86_64 `jmp *table(%rip)`, aarch64 `adrp`/`ldr`/`br x16` after a `bti c` landing pad). Every entry
starts at a small trap that names its function. `mp_ui_stub_load()` fills the table with `dlsym()`. A call through
the stub costs one indirect jump, the same as a call through a hand-written table of function pointers.

The archive also carries an ELF `.note.dlopen` note (the
[FDO dlopen metadata](https://systemd.io/ELF_DLOPEN_METADATA/) convention) naming `libminpocket-ui.so.2`, so
packaging tools see the dependency that `dlopen` hides; `readelf -n` shows it.

Linux (ELF) on x86_64 and aarch64; elsewhere the stub is not built. `tests/test-stub.c` covers a real load, an early
call, a missing library and an older library.
