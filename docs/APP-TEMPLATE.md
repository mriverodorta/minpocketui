# Writing a MinPocket app: the app template

`examples/app-template` is a complete MinPocket app in about 200 lines. It is a list of items. A opens an item's info
dialog. X asks whether to remove the item. B returns to Home. Copy the folder to start an app of your own.

| File | What it is |
|---|---|
| `view.h`, `view.c` | The screen: the model (plain data the app owns) and the declare callback that turns it into components |
| `app.c` | The device side: the MinPocket UI 2 app host runs the screen inside a MinPocket app |
| `preview.c` | The desktop side: steps the screen with simulated buttons, checks the results and writes images |
| `manifest.json` | The app's identity and the runtimes it needs |
| `Makefile` | `preview`, `app` and `package` targets |
| `meson.build` | Builds the preview as this repository's `app-template` test |

## 1. The model and the declare callback

A UI 2 screen is a function that declares what is on screen now. The engine calls it whenever something changed
and then diffs the result against the last frame. Only the pixels that changed are repainted. The function never
draws and never keeps widgets: everything it needs is in the model.

```c
typedef struct template_model {
  template_item items[TEMPLATE_MAX_ITEMS];
  unsigned count;
  unsigned focused;    /* the list's focused row */
  bool about_open;     /* the info dialog */
  bool remove_open;    /* the confirm dialog */
  bool leave;          /* Back on the screen */
} template_model;
```

`template_declare()` in `view.c` builds the whole screen.

The **Screen** (`mp_ui_screen_begin()` / `mp_ui_screen_end()`) is the frame of every app screen. It has the title at
the top left, beside the system tray. Below that come the content, a status line ("5 items") and the hint bar.

The **list** (`mp_ui_list()`) shows the items. It calls `row()` for the visible rows only, and `row()` fills each one
with a ListItem (icon, title, detail). The list owns Up and Down, and the model owns `focused`.
`.accept = "Open"` puts Open in the hint bar, and `mp_ui_list()` returns `true` when A is pressed on a row.
`row_actions()` adds X ("Remove") for the focused row.

The **hint bar** is the last part of the Screen. It shows the legend of every action the focused element and its
ancestors handle (`mp_ui_handles()`), with the button glyphs of the system's controls. That includes the A/B swap,
so the screen never names a button.

The **dialogs** are modal layers, declared while their `bool` is set. `mp_ui_info_dialog()` closes itself and
clears the flag. `mp_ui_confirm_dialog()` also returns `true` on the frame its accept button is chosen. Focus stays
inside a dialog until it closes, then goes back to the row that opened it.

**Back:** the root handles Back last, so a dialog takes it first. Here it only sets `leave`, and the host side decides
what leaving means.

See [COMPONENTS.md](COMPONENTS.md) for every component: rows, grids, pickers, text entry, toasts and others.

## 2. On the device: the app host

`app.c` is the only file that knows about MinPocket. It opens the session client, creates a 960x720 engine and hands
both to the app host (`libminpocket-ui2-host.so.1`, from the MinPocket SDK). The host:

- renders into the session's surface, turned for the MP1's portrait panel, and presents only what changed;
- feeds the controller with the system's controls policy (A/B swap, repeat timing);
- repaints when the app comes back to the foreground;
- asks for the CPU motion boost while the screen moves.

`mp_ui2_host_run()` is the whole loop. It returns when the session quits the app. The template wraps the declare
callback to turn `leave` into `mp_client_home()`.

An app that also waits on its own descriptor (a socket, a pipe, a worker) uses `mp_ui2_host_frame()` and
`mp_client_wait()` in its own loop instead. The MinPocket SDK README ("UI 2 app host") shows that loop.

## 3. On a desktop: the preview

`preview.c` needs neither the device nor the MinPocket SDK. It uses only the public UI 2 API:

- `mp_ui_step()` declares and lays out a frame;
- `mp_ui_render()` paints it into a plain pixel buffer;
- `mp_ui_input()` feeds a button.

The preview presses Down, A, B, X, Right, A and B. After each press it checks the model (the dialog opened, the item
was removed, Back left), and given a directory it writes each state as a PPM image. Use the same pattern for tests of
your own screens. In this repository it runs as the `app-template` test (`meson test -C build app-template`).

## 4. Build, package and install

The device is AArch64 Linux with musl. You need three things:

- an `aarch64-linux-musl` C compiler;
- the exported MinPocket SDK (`include/minpocket.h`, `include/minpocket-ui2-host.h`, `lib/libminpocket.so.1`,
  `lib/libminpocket-ui2-host.so.1`);
- this library built for the device (`meson setup build-musl --cross-file cross/aarch64-linux-musl.ini -Dsdl=disabled`,
  then `meson install` into a prefix).

```sh
make package CC=aarch64-linux-musl-gcc MINPOCKET_SDK=$HOME/minpocket-sdk UI2_PREFIX=$HOME/ui2-musl
```

This builds `build/Template.app`: a ZIP with `manifest.json` and `app` at its root.

To install it, copy the file to `Data/Apps/` on the SD card. Apps then shows an "Install Template" tile; A on it
asks "Install Template? Version 1.0.0" with the space it needs, and A again installs it and puts the Template tile in
its place. The device already has the runtimes, so the package carries only your binary. When you copy the archive
over SSH as root, give it to the data user as other files there are (`chown 2000:2000`, mode `660`), or the
installer will not read it.

The UI 2 library is linked by its file name (`-l:libminpocket-ui.so.2`), so the binary needs exactly that SONAME.

The host library is GPL-2.0-only, so an app that links it must be distributed under GPL-2.0-compatible terms. UI 2
itself is LGPL-2.1-only.

## 5. The manifest

```json
"id": "org.example.template",
"requires": {"base": 1, "minpocket-sdk": 1, "minpocket-ui2": 1, "minpocket-ui2-host": 1},
"runtime_minimums": {"minpocket-sdk": "1.14.0-r2", "minpocket-ui2": "2.0.0-r1", "minpocket-ui2-host": "1.0.0-r1"},
"integration": {"display": "minpocket-v1", "events": true}
```

- Give the app your own `id`: a reverse domain you control, lower case.
- `requires` names the runtimes, and the installer refuses the app on a system without them.
- `runtime_minimums` names the oldest release of each that the app needs. `2.0.0-r1` is the device runtime of UI 2.0.0.
- `integration` makes the app a graphical session app with controller events.

The full manifest contract is in the MinPocket SDK (`apps/platform/README.md` and `manifest.schema.json`). It covers
icons, banners, background work, workers and storage paths.

## 6. Making it yours

1. Rename the app: `name`, `id` and `version` in `manifest.json`, the Screen title in `view.c`, and `Template.app` in
   the Makefile.
2. Replace `template_item` and `template_init()` with your data.
3. Change `template_declare()` with components from COMPONENTS.md. Keep all state in the model.
4. Extend `preview.c` with the checks your screen needs.
