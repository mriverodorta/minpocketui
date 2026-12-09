# Proposal 0007: phase 7, retire UI 1 and tag 2.0.0

Status: **done 2026-12-09** (approved: "approved the 0007 proposal"; answers below; 6a-7b as built and confirmed, `v2.0.0` tagged). Scope: roadmap phase 7 in `docs/DESIGN.md` §12
("2.0.0: remove the previous UI library from the system, finish docs and the app template, tag `2.0.0`"). Like
0001-0006, the order of work and the open decisions are reviewed before anything is built. Phase 7 starts after
phase 6 closes (proposal 0006, milestone 6: the game detail and Library pages).

The roadmap gives phase 7 one line. A survey of the OS (2026-12-08) found that removing UI 1 needs more than deleting a
library: several screens and one piece of Home's own drawing path still run on it every day. This proposal lists them
and orders the work so that UI 1 can be removed without breaking anything.

## What still runs on UI 1 (survey, 2026-12-08)

"UI 1" here is the previous UI library `libminpocket-ui.so.1` (SDK `minpocket-ui.h`, release 1.31.0-r2), its scene
interpreter (`MPSCENE1`) and the v1 sources compiled into the launcher (`native/sdk/ui/*.c`, `ui.c`, `scene.c`,
`status-bar.c`, `style.c`). It does not include the SDK core `libminpocket.so.1` (session client, media, storage), which
stays.

| # | What | Where | When | UI 2 today |
|---|---|---|---|---|
| U1 | GPU composition of UI 2 Home: picture upload cache, masks, the dmabuf target, the call to the GPU worker | `sdk/ui/scene-gpu.c` (in so.1) via `mp_ui_scene_gpu_compose` and `mp_ui_scene_dma_target`; UI 2 Home starts only after so.1 has loaded (`launcher.c`, `mp_scene_runtime_ready`) | every Home frame | none: UI 2 has no compositor client |
| U2 | Status bar and indicators (battery, Wi-Fi, clock, activity, font size, inspector) | `status-bar.c`, `style.c`, `indicators/*.c` | every screen, always | none (overlays only keep room for it) |
| U3 | Settings (all pages, modals, status-scale preview) | `settings-view.c`, `settings-*.c`, `status-scale-preview.c`, `sdk/ui/workspace.c`, theme scene "settings" | normal use | the row family, Page, Rail, Select, Slider, Switch, dialogs (phase 2) |
| U4 | Apps page and "Starting application" | `session.c`, `apps-theme.inc`, theme scene "apps" | normal use | Page, Grid, GridTile, EmptyState (phase 5) |
| U5 | Placeholder pages (Search, Favorites, Collections, Discovery) and the dead Network and Display pages | `launcher.c` `draw()` | normal use / unreachable | EmptyState, LegendBar |
| U6 | Text entry (PocketKeys) and the install and automation dialogs | `session.c` (`mp_keyboard_draw_strided`), `install-flow.inc`, `automation.inc` | Wi-Fi password, installs | TextField with keyboard, confirm and info dialogs (phase 4) |
| U7 | Charging screen | `power-hold.c`, `sdk/ui/charging-screen.c` | at boot when power must be held | none |
| U8 | v1 Home (fallback): theme scene drawing, native painters, motion helpers, `/run/minpocket-ui1-home` | `home-view.c`, `home-theme.inc`, `home-preview.c` | only on UI 2 failure or the flag | the whole of Home (phase 6) |
| U9 | v1 layout work done while UI 2 draws Home: `mp_home_view_prepare_cache` runs v1 geometry (so.1 Clay layout) and requests v1 art variants on every redraw | `home-view.c` | every Home redraw | not needed |
| U10 | Overlay fallbacks: volume panel, power dialog and backdrop, switcher, toasts drawn by v1 when the overlay cannot load | `launcher.c`, `session.c`, `notifications.c`, `power-backdrop.c` | only on overlay failure | the overlay itself (phase 4) |
| U11 | Boot snapshot tool's v1 fallback | `minpocket-library` (`mp_home_view_snapshot`) | only on UI 2 failure | the snapshot renderer (phase 6) |
| U12 | Themes: v1-only scenes (settings, apps) in the themes package; colours read through the v1 theme (`mp_theme_color`) | themes package, `sdk/ui/theme.c` | normal use | markup and tokens (phase 6) |
| U13 | SDK and image packaging: so.1, `minpocket-ui.h`, the v1 headers, `minpocket-ui.pc`, the v1 example; `minpocket-ui 1.31.0-r2` in the image | `package-sdk.py`, `pack-system-image.py` | — | UI 2 ships beside it |

All first-party apps (Scraper, File Manager, Screenshots, Input+) already run on UI 2 (phase 5).

## Goal and exit

The OS draws every screen with UI 2. `libminpocket-ui.so.1`, its scene interpreter and the v1 sources are gone from
the launcher, the image and the SDK. Exit, measured on the MP1:
- the launcher, Home, Settings and every overlay run with so.1 absent from the image;
- every migrated screen matches its v1 device capture, or each difference is listed and approved;
- the speed test unchanged within noise (Home < 750 ms, boot-to-game not slower);
- idle and video-playing power and Home scrolling (30 fps, frames within 36 ms) not worse than the confirmed build
  before phase 7;
- image size and launcher memory reported before and after;
- the SDK ships UI 2 only, with the app template and docs on UI 2; `2.0.0` tagged.

## Order of work

Each milestone ends with tests and goldens, a device check against v1 captures, the speed test, and a build the owner
confirms before the next starts. Every milestone keeps the boot boundaries (snapshot first, UI after the second
refresh) and the at-most-one-fallback rule.

1. **GPU composition owned by the OS (U1, U12 colours).** The compositor client (connection to the GPU worker,
   picture upload cache, curved and rounded masks, the dmabuf target, the frame call) moves out of so.1 into an
   OS module of the launcher that UI 2 hosts call directly. It is device-specific, so it stays in the OS, not in
   minpocketui. UI 2 Home no longer waits for so.1 to load, and reads its colours from UI 2 tokens. Exit: Home with
   so.1 renamed away on the device; scrolling, power and speed test as before. This goes first because nothing can
   be removed while Home needs so.1.
2. **Status bar on UI 2 (U2).** A StatusBar component (and the indicators as its parts) drawn by UI 2, damage-aware so
   a clock tick repaints a few hundred pixels, not the bar. The owner approved a UI 2 status bar in the RFC
   (2026-12-04); the inventory's concern was its cost on the hot path, so the exit adds: CPU per tick and idle
   wakeups no higher than v1.
3. **Text entry and system dialogs (U6).** The launcher's text session (Wi-Fi password and app text requests) moves
   to the UI 2 TextField and keyboard, and the install and automation dialogs to the UI 2 dialogs.
4. **Settings (U3).** Every page, modal and preview on UI 2 rows inside Page and Rail; the theme scene "settings"
   replaced by markup (or by the shared default, see question 3). Navigation keeps v1's rules.
5. **Apps page, placeholders, charging screen (U4, U5, U7).** Apps as a Grid of tiles; the four placeholder pages as
   EmptyState; the dead Network and Display pages deleted; the charging screen drawn by UI 2 in software (it runs
   before the GPU host).
6. **Remove the fallbacks and v1 code from the OS (U8-U11, U12 scenes).** v1 Home and its flag, the native painters,
   the v1 work in `prepare_cache`, the overlay fallbacks (a failed overlay then shows a plain frame and logs, instead of
   a v1 copy), `scene-runtime.c`, the snapshot tool's v1 path, the v1-only theme scenes. The launcher no longer
   compiles `native/sdk/ui/*.c`, `ui.c`, `scene.c`. Measure image size, launcher memory and the speed test.
7. **SDK, image and 2.0.0 (U13).** The SDK drops so.1 and its headers, `.pc` and example; the app template, docs and
   examples use UI 2; `pack-system-image.py` drops `minpocket-ui` 1.x (see question 1 for installed apps); the
   CHANGELOG moves to `2.0.0`; tag and push after the owner's yes.

## What stays out

- The SDK core `libminpocket.so.1` (client protocol, media, storage): not part of UI 1.
- New features or redesigns of the migrated screens: each keeps its v1 look and behaviour unless the owner asks.
- The theme file formats (`.mpl`, `.mpt`): UI 2 already reads them; no format break.

## Questions for review

1. **Installed apps that link UI 1.** No first-party app does. Removing so.1 would break any third-party app that
   still links it (the SDK rules say removal is a separate owner decision). Proposed: remove it from the image at
   2.0.0 and have `appctl` refuse such apps with a clear message. Alternative: keep only the so.1 file for apps for
   a set number of releases, with no OS use.
2. **Status bar on UI 2.** Confirm the RFC decision, with the exit criterion that it costs no more CPU or power than
   the native bar. If it cannot meet that, keep the native bar outside UI 1 (its own module, no so.1).
3. **Settings look.** Port each theme's "settings" scene to markup, or use one shared UI 2 Settings for all themes
   (themes keep colours and fonts)? Proposed: shared, since themes today differ mostly in Home.
4. **Order.** Milestone 1 first is required. For 2-5, the proposed order puts what users see most first. Any
   preference?
5. **Push.** minpocketui pushes once per phase: phase 6 (pre.15 to pre.24, 24 local commits) is pushed when it
   closes after its milestone 6, before phase 7 starts.

## Owner answers (2026-12-08)

1. No third-party apps exist yet (a development project with no other developers): so.1 is removed outright at
   2.0.0, with no compatibility period.
2. The status bar is rebuilt on UI 2 from the ground up ("if necessary, and that way we may be able to do some
   improvements to it"). The cost criterion of milestone 2 stays as the exit.
3. Settings becomes themable like Home (its screens declared in markup that a theme can replace), but only the
   default Settings is built now; Settings themes come later, in a different stage of the project.
4. The order of milestones 2-5 stays as proposed.
5. Phase 6 is pushed when it closes, before phase 7 starts.

## Milestone 1 design (draft, 2026-12-08, for review)

What the survey of the code found:
- UI 2 Home makes one UI 1 call per frame, `mp_ui_scene_gpu_compose` (`home-theme.inc` `home_ui2_draw`), and the
  launcher lends the GPU target only on Home (`launcher.c`, `mp_scene_runtime_dma_target`). Settings and the other
  pages draw in software, so the GPU client serves Home only.
- The host-frame path in `sdk/ui/scene-gpu.c` is about 120 of its 267 lines and is almost self-contained: the
  connection and frame call, the texture cache (upload, eviction, pinning, live video frames), the ARGB layer import,
  NV12 conversion when an import fails (`scene-nv12.h`), the curved mask (`scene-fade.h`), and the upload staging
  (`graphics/upload-stage.h`). Glyphs, `mp_ui_scene_prepare` and the scene command walk are for v1 scenes only.
- The GPU worker (`graphics/worker.c`) serves **one client at a time** and clears its textures when that client
  leaves. The OS client and UI 1's client cannot both be connected.
- The gate: UI 2 Home starts only once `mp_scene_runtime_ready()` has loaded `libminpocket.so.1` and so.1
  (`launcher.c`, `home_view.sdk_layout`). Even with UI 2 drawing, Home still calls into so.1 through the deferred
  bridge (`scene-runtime.c`, which loads so.1 on first use): the v1 work in `prepare_cache` (U9) and others still to
  be counted.
- Colours: `mp_theme_color` is in the SDK core (`sdk/theme.c`), not in so.1, so it does not tie Home to UI 1.

Proposed work:
1. **OS module `native/gpu-compose.c/.h`** (launcher only, not SDK, so no release bump). It takes the host-frame
   path from `scene-gpu.c`, with its own plain types: an item (fill, picture, layer) and a picture (pixels and
   format, a source fd, or an NV12/ARGB dmabuf, plus an identity string). `home-theme.inc` fills these instead of
   `mp_ui_scene_gpu_item` and `mp_ui_scene_value`. The frame call, caching and masks are the same code, so their
   cost is unchanged. so.1 is not edited: its copy stays unused by UI 2 Home and goes when so.1 goes (milestone 7).
2. **One GPU client at a time.** While UI 2 draws Home, the OS module is the launcher's only GPU client. When Home
   falls back to v1 (failure or the developer flag), the launcher stops lending the target to so.1 and v1 Home
   draws in software. The fallback goes in milestone 6 anyway.
3. **Home without so.1.** UI 2 Home starts when UI 2 and the GPU host are ready, not when so.1 loads. A counter in
   `scene-runtime.c` (calls, and so.1 loads, written to `/run/minpocket-scene-runtime`) finds every remaining so.1
   call in a UI 2 Home session; each is skipped while UI 2 draws (U9's v1 `prepare_cache` work comes forward from
   milestone 6). so.1 then loads only when Settings or a v1 path needs it.
4. **Test.** A unit test for the module against a mock worker, adapted from `sdk/tests/scene-gpu-assets.c`: fills,
   cached pictures, masks, video frames, the layer, and a refused frame returning 0.

Exit (device): a Home session with zero so.1 calls and so.1 not loaded; Home still runs with so.1 renamed away on
the device (renamed back after the check); Home scrolling at 30 fps with frames within 36 ms; idle and video power as
RC4l6POhv3; the speed test within noise (Home < 750 ms; boot-to-game not slower). Boot may gain the so.1 load time.

Questions for review:
1. Software drawing for the v1 fallback (item 2): is that acceptable until milestone 6 removes it? The alternative
   hands the GPU connection back and forth between the two clients.
2. Copy rather than share (item 1): the OS module gets its own copy of the client code, and so.1 is left untouched
   until it is deleted. Sharing one source would mean a UI 1 release (1.31.0-r3) only to delete it later.
3. Colours: keep `mp_theme_color` (SDK core) for Home's background and roles in this milestone, and move them to
   UI 2 tokens with the theme-scene cleanup in milestone 6?

Owner answers on milestone 1 (2026-12-08, "approved"):
1. Yes: the v1 Home fallback draws in software until milestone 6 removes it.
2. "No copy": the client code moves to the OS module and leaves so.1. so.1's GPU client becomes stubs (its exported
   symbols stay and return 0, ABI kept) in a UI 1 release, since nothing uses it once the fallback draws in software.
3. "If needed yes": Home keeps `mp_theme_color` (SDK core) now; moving to UI 2 tokens is revisited in milestone 6.

Milestone 1 results (2026-12-08, build 09ncCgnZv3 on the MP1): UI 2 Home composes through the launcher's
`gpu-compose.c` ("GPU composed host frame"); so.1 is not loaded during a Home session (no first call through the
bridge) and loads on demand when Settings opens; the v1 fallback flag switches to software v1 and back. Launcher RSS
on Home 39.0 MB. Speed test: Home 674 ms (baseline 666.5), boot-to-game 2154 ms (2372). A first build failed to
start UI 2: the late phase had also been waiting for the system image through the so.1 load, so it now waits for
UI 2's library in `/usr/lib`. Not yet measured: idle and video power, Home scrolling frame times.

Milestone 1 exit checks (2026-12-08, 09ncCgnZv3; phase 6 references from build nIm1hw9l, same scripts):
- Home scrolling, UI 2: 30 fps, 95 % of frames within 36 ms, launcher 20.7 %, GPU worker 3.4 % (phase 6: 30 fps,
  97 %, 21.5 %, 3.8 %).
- Battery, on battery, ABBA 10 min blocks: UI 2 idle 1,721 mW, UI 2 preview video 2,331 mW (phase 6: 1,834 and
  2,427; this run at 42-32 % charge, so absolute values are not strictly comparable; in the same run UI 2 is below the
  v1 fallback in both).
- so.1 hidden (bind mount) and the launcher restarted: UI 2 Home starts, composes on the GPU and scrolls; Settings
  opens blank (still on so.1 until milestone 4). Restored afterwards.
- The v1 fallback, now in software, scrolls at 12 fps (14 % within 36 ms) and plays preview video at 2,717 mW. It is
  only the failure path and goes in milestone 6.
Exit met for Home. Image size and memory before/after are reported at milestone 6.

## Milestone 2 design (draft, 2026-12-08, for review)

What the code does today:
- The v1 bar (`status-bar.c`, 544 lines, with `indicators/*.c` and `style.c`) is a container of providers: clock,
  Wi-Fi and battery are named by the theme's `status.indicator_order` and reserve their width at the right; any other
  provider (activity, the font-size and inspector developer readouts) is a "bag" item shown newest first while it
  fits. Providers paint palette-indexed pixels (theme art 1-12, status text 13, critical 14) into a cached raster.
- The launcher paints that raster on the CPU into every frame it draws, after the page: over v1 pages, over app frames,
  and over UI 2 Home's GPU frame (`paint_home_status`). It is hidden over emulators and when an app asks.
- `mp_status_bar_wait_ms` drives the launcher's wakeups (the clock minute, battery and Wi-Fi changes, item motion).

Proposed work:
1. **StatusBar component in UI 2** (minpocketui, a new release and feature flag, with a test, golden, docs and
   example). Props, not pixels: an ordered list of items, each a clock (text), Wi-Fi (level, connected), battery
   (level, charging, percentage shown, critical) or a generic item (icon and text). Named items keep their reserved
   width at the right; other items behave like v1's bag items (newest first, shown while they fit, animated in and
   out). Drawn with UI 2 tokens and icons; the theme keeps `indicator_order` and maps its status colours to tokens.
2. **Launcher host `native/status-ui2.c`** replaces the painting side. The providers keep their data sources (battery
   monitor, Wi-Fi status, clock, activity, developer readouts) and hand values instead of pixels. The host renders the
   bar into its own small ARGB buffer only when a value or an animation changes, damage-limited (a clock tick redraws
   the clock's box).
3. **Where it shows** (question 1): on its own display plane, the one the v1 volume panel used (`MP1_OVERLAY_VOLUME`;
   the UI 2 Hud is on the system plane since phase 4). The bar then costs nothing per frame, stays the same over Home,
   Settings and apps without each page repainting it, and is hidden with the plane over emulators. The alternative
   keeps v1's way: blit the cached bar into every frame.
4. **Fallback**: if UI 2 cannot load, the v1 bar keeps drawing (removed with the other fallbacks in milestone 6).

Exit (device): the bar matches its v1 capture on Home, Settings and an app, or each difference is approved; clock,
Wi-Fi, battery (charging, low, critical) and a bag item verified; launcher CPU per clock tick and idle wakeups per
second no higher than v1; idle power not worse; speed test within noise.

Questions for review:
1. Its own display plane (proposed), or painted into every frame as v1 does?
2. Look: the same layout, icons and sizes as v1 first, with any improvements proposed separately once it runs? Or do
   you already have improvements in mind for this rebuild?
3. Keep the v1 bar as the fallback until milestone 6 (proposed)?

### Milestone 2 plan: the tray standard (owner choices, 2026-12-08)

The tray is system chrome, not part of any screen. The owner chose:
- **Placement: its own display plane.** UI 2 renders the tray into a small buffer on a spare hardware plane above
  every screen and redraws only the changed part (the clock's box each minute). Pages, apps and Home never draw it;
  it costs nothing per frame and looks the same everywhere. Hidden with the plane over emulators and when an app asks.
- **Look: the approved one, unchanged.** Transparent, top right with 10 px margins; battery percentage and the Cyan
  Edge battery with its charging sweep, Wi-Fi, then the clock; 30 px icons, 27 px text, 18 px gaps, 800 ms out-cubic
  slides; the availability rules of the theme brief. Checked against the frozen reference pixels
  (`design/themes/minpocket-default/status-bar-reference.json`) and v1 device captures. Improvements are later,
  separate proposals.
- **Theming: tokens only.** Themes set colours, sizes, gaps, item order and which items show, through UI 2 tokens like
  Home. One system component.
- **Items:** battery, Wi-Fi and the clock, plus four kinds of extra items shown left of them while there is room,
  newest first (today's bag rule): background task progress (scraper, installs, downloads: icon and percentage),
  app items posted through the SDK (one temporary icon-and-text item per app, rate-limited), audio output
  (headphones or another output, muted), and the developer readouts (font size, inspector, activity).

Order of work inside milestone 2:
1. **2a, parity.** The StatusBar component in UI 2 (a release with feature flag, test, golden against the reference
   frames, docs, example) for battery, Wi-Fi, clock and generic extra items; the launcher host on the plane; the
   developer readouts as extra items; the v1 bar kept only as the fallback when UI 2 cannot load (removed in
   milestone 6). Exit as in the draft above: captures match, CPU per tick and idle wakeups no higher than v1, idle power
   not worse, speed test within noise. Owner confirms the build.
2. **2b, new items.** Background task progress (from the launcher's task and install state), audio output (from the
   audio service), then the SDK call for app items (public API in the SDK core client, a limit per app, docs, example,
   check, release bump). Each is shown to the owner on the device.

## Milestone 3 design (draft, 2026-12-08, for review)

What still uses v1 here (survey):

- **Session keyboard (PocketKeys v1, `mp_keyboard_*` in so.1).** The session opens it for one caller only: the Network
  editor in Settings (`settings-network-controller.inc`): network name, join (name and password), device name, and the
  manual IPv4 form (address, prefix, gateway, DNS: up to five fields in one keyboard). The launcher paints it into its
  frame (`mp_session_paint_text`). No app asks the session for text: UI 2 apps use their own TextField.
- **Install review dialog** (`install-flow.inc`, T046): a confirm or info modal (`mp_ui_dialog_*`, v1 workspace modal)
  with the package verdict; painted the same way.
- **Automation dialog** (`automation.inc`): a confirm modal (Turn on / Turn off) for a background service, using the
  same v1 dialog.

Proposal:

1. **Dialogs as system modals.** The install and automation dialogs become a third system modal next to the power
   dialog and the switcher (`system-overlay.c`, `MP_SYSTEM_MODAL_DIALOG`): UI 2 `mp_ui_confirm_dialog` or
   `mp_ui_info_dialog` over the Backdrop, the same look and motion as the power dialog. The session keeps the flow and
   decisions; the overlay draws and reports accept or cancel. The v1 `mp_ui_dialog_*` stays only as the fallback when
   the overlay cannot load (removed in M6).
2. **The keyboard.** UI 2's keyboard edits one field (`mp_ui_text_dialog`). Two ways:
   - (a) *Recommended:* move the Network editor's text entry with Settings in M4: on UI 2 each field is a TextField row
     on the Network page (name, password, device name, address, prefix, gateway, DNS) and Save applies the form, so the
     multi-field keyboard is not needed. M3 then covers only the dialogs, and the session keyboard goes in M6.
   - (b) Now, as a fourth system modal: one keyboard per field in turn (join asks the name, then the password; the IPv4
     form asks five times), drawn over the v1 Settings page until M4 replaces it.
3. **Exit.** Dialog goldens against v1 captures (install confirm, install info, automation), a device check of each
   (an install review from a side-loaded package, the automation toggle of a service), the speed test within noise,
   and the owner's confirmation.

Owner answer (2026-12-08): the keyboard moves with Settings in M4 (option a). M3 covers the install and automation
dialogs as a system modal.

## Milestone 4 design (draft, 2026-12-08, for review)

What Settings is today (survey):

- **Data, already separate from drawing.** `settings-catalog.c`, `settings-sound.c`, `settings-network.c` and
  `settings-appearance.c` turn a snapshot of the system (`struct mp_sv_snapshot`) into rows for each of the 12
  categories (Display, Sound, Power, Network, Controls, Appearance, Library, Games, Apps, Storage, Language, System)
  and their sub-pages (8 Network pages, Sound diagnostics, controllers and key bindings, Advanced). A row has a kind
  (read, slider, switch, choice, open, advanced), a label, a value and an action; a key returns an action event
  (`mp_sv_event`) that the launcher carries out.
- **Drawing and input in v1.** The v1 workspace (`sdk/ui/workspace.c`, used through `settings-view.c`) draws the
  category rail, at most 9 visible rows, the info line, and five modals: info, choice (with a live preview while
  browsing, e.g. the theme), slider, confirm, and the refresh-rate preview (keep or revert with a countdown); the
  status-size preview (`status-scale-preview.c`) draws over it. The theme scene "settings" positions it.
- **Text entry** (moved here from M3): the Network editor's multi-field keyboard (name, password, device name, IPv4
  address, prefix, gateway, DNS).

Proposal (owner answer 3: Settings in markup a theme can replace; only the default built now):

1. **Default Settings markup.** A `settings` markup document in the default theme: the category rail and a row
   collection per screen (one screen per category and sub-page, opened with `screen:` and left with Back, so the
   markup's history gives the v1 back behaviour). The look is v1's (rail, row sizes, fonts, colours, info line), checked
   against v1 captures of every category.
2. **Rows stay data.** The catalog functions keep producing the rows; the host binds them to the collection and
   declares each row's UI 2 component in its `setting` node: slider row, switch row, select row (choice), nav row
   (open, advanced), value row (read), and TextField rows for the Network editor's fields (one row per field, Save
   applies the form; no multi-field keyboard). The actions and their handling in the launcher stay as they are.
3. **Modals with UI 2 dialogs.** Info, choice and confirm with the UI 2 dialogs; the slider modal goes away where the
   slider row edits in place (as v1 rows do now) or stays as a dialog where v1 has one; the refresh-rate preview
   becomes a confirm dialog with the countdown in its message; the live choice preview and the status-size preview
   keep their behaviour (the preview is applied while browsing and reverted on Back).
4. **Rendering.** A UI 2 instance draws Settings into the launcher's frame (rotated target, software, damage-aware:
   a moved focus repaints the two rows), like the system modals. The v1 workspace stays only as the fallback when UI 2
   cannot load (removed in M6).
5. **Work in three parts**, each shown on the device: 4a the shell (rail, screens, Back) with the simple categories
   (Display, Sound, Power, Appearance, Library, Games, Apps, Storage, Language, System) and their modals; 4b Network
   (8 pages and the TextField editor); 4c Controls (controllers, key bindings), Sound diagnostics and the previews.
6. **Exit.** Every screen matches its v1 capture or the difference is listed and approved; navigation keeps v1's
   rules (wrap, Back, the info key); the speed test within noise; Settings open-to-first-frame no slower than v1.

Owner answer (2026-12-08): plan approved; start 4a.

### 4a finding: rows in markup (2026-12-08)

The default theme already declares Settings in markup (`screens.settings` in `native/themes/N.json`, compiled into the
`.mpl` Home loads): a category collection, a row collection whose items are `setting` nodes, the section title, footer
and hints. v1 interprets it with `workspace-scene.c`, which binds those names to the v1 workspace (state, input, modals)
and draws each `setting` node with the v1 row painter. UI 2's markup interpreter already supports the same document and
hands each `setting` node to the host with its focused state; collection moves, Accept, Back and Left/Right edits come
back as actions.

The gap: the UI 2 rows (`mp_ui_slider_row`, `_switch_row`, `_select_row`, `_nav_row`, `_value_row`) are focusable
components that read input themselves; inside a markup collection item the collection holds focus and the host
handles the edits, so the item needs a row that only draws a given state. Proposed: a presentational
`mp_ui_setting_row()` in UI 2 (pre.28: label, value text or track or switch, focused and disabled states, the same
look as the row family; public API, docs, golden, test), used by the host for `setting` nodes. The v1 workspace keeps
the settings state machine (selection per category, modals, the refresh preview) behind the markup until M6 moves that
state into an OS module without drawing.

Owner answer: build it (pre.28 setting row).

### 4a as built (2026-12-08)

- UI 2 2.0.0-pre.28: `mp_ui_setting_row()` (ceec9fc), sharing the slider and switch drawing of the row family.
- Launcher `native/settings-ui2.c`: a second UI 2 engine shows the theme's `settings` screen and renders it in software
  into the launcher frame (an upright canvas repainted where it changed, copied turned). It follows a snapshot of the
  v1 workspace (`settings-view.c` fills it): category, rail focus, rows as the v1 painter shows them, notes, footer,
  hints, and the modal.
- Input stays with the v1 workspace's own key rules (the path v1 used without a scene), so navigation keeps v1's rules
  by construction; the markup gets no keys and its focus follows the workspace.
- Modals: info, choice and confirm with the UI 2 dialogs; the slider modal and the refresh preview are confirm dialogs
  (value or "Reverting in N seconds." as the text, Apply or Keep). Their focus follows the workspace's choice.
- Still v1 (4b, 4c): Network, Controls' sub-pages, Sound diagnostics. `/run/minpocket-ui1-settings` selects v1 for
  every page (captures, fallback); without UI 2 or a settings screen the launcher draws v1.
- Known differences to check against v1 captures: one-line dialog titles (ellipsis), the slider value in the dialog's
  small text, a choice list shows every choice (v1 scrolls after 8), and the choice preview legend (Y) is in the hint
  bar under the scrim rather than a footer over it.

### 4b as built (2026-12-08)

- Network pages are drawn by the UI 2 Settings host like every other category (title from the Network page, SSH
  Running/Error note, Working/error footer).
- Option (a): every field is its own row and opens the UI 2 Keyboard (`mp_ui_text_dialog`) for that field alone:
  Add network = Network name, Security, Password (masked, shown as `********` once entered), Connect, Save network;
  IP and DNS = Address, Subnet prefix (number pad), Gateway, Primary DNS, Secondary DNS, then Apply. Each field is
  validated on Start; nothing changes until Connect, Save or Apply (Device name and a saved network's new password
  apply at once, as before). "Edit addresses" and the multi-field keyboard are gone.
- Picking a secured network from the scan list opens its Password field at once; Start there connects.
- While the keyboard is open the launcher sends every button to the Settings host (press and release; held
  directions repeat through the launcher). The password buffer is wiped after use.
- With `/run/minpocket-ui1-settings` (v1 drawing) the same one-field flow uses the session keyboard, which leaves in M6.

### 4c as built (2026-12-08)

- Every Settings page is now drawn by UI 2: the Controls pages (controllers with their player choice, keyboard
  shortcuts) and Audio diagnostics joined; v1 draws only with `/run/minpocket-ui1-settings` or when UI 2 cannot load.
- Keyboard shortcuts show each assignment as its button glyph, and the button choice puts the glyph before each
  button, as v1. For that UI 2 2.0.0-pre.29 adds `mp_ui_setting_row_props.value_glyph` and
  `mp_ui_choice_dialog_glyphs()` (`MP_UI_FEATURE_SETTING_GLYPHS`).
- Previews: the theme choice preview and the refresh-rate keep/revert were done in 4a; the status-size preview
  (`status-scale-preview.c`) is not built into the launcher (a development leftover), so nothing to move.

## Milestone 5 design (draft, 2026-12-08, for review)

What is drawn by UI 1 today (survey, captures in the private workspace):

- **Apps page (U4).** `session/session.c` `mp_session_paint_apps()`: the theme's v1 scene "apps" (`apps-theme.inc`,
  bound to `apps.items`), falling back to a native grid. Installed apps first, then pending-install cards (the review
  card of each archive). Title "Apps" with the brand mark, the parent page name ("Home") at the top right, a 3-column
  grid of image tiles with the name under the picture, and Open / Back legends. Also "Waiting for apps" and "No apps
  installed / Copy .app bundles to the Apps folder to install them.". Keys stay in `mp_session_apps_key()`.
- **"Starting application" (U4).** `mp_session_paint()` while an app has not sent its first frame: the surface colour
  and the text in the accent colour at the top left.
- **Placeholder pages (U5).** Search, Favorites, Collections and Discovery (reachable from the Home rail): the page
  title and "This feature is not available yet." with a Back legend, drawn in `launcher.c` `draw()`.
- **Dead pages (U5).** The launcher's NETWORK and DISPLAY pages are never entered (Display opens Settings; Network is
  part of Settings since 4b), and their drawing and key code are unused.
- **Charging screen (U7).** `power-hold.c` + `sdk/ui/charging-screen.c` (so.1 Clay layout and the v1 pixel font):
  a pixel battery with five segments that fill in steps, a title, a status line and diagnostics, shown at boot when
  the power key must be held; it needs no files.

Proposal:

1. **One launcher page host.** The Settings host (`settings-ui2.c`) becomes the host of every launcher page drawn
   from the theme's markup: it keeps its engine, canvas, damage tracking and rotation, and shows the screen the page
   asks for (`settings`, `apps`, `placeholder`). No second UI 2 instance; Settings is unchanged.
2. **Apps in markup.** Every theme (0-3) already has an `apps` screen, compiled into its `.mpl` like `settings`: a
   header (brand, "Apps", a Home button bound to `apps.close`), the `apps.empty` text and a 3-column collection bound
   to `apps.items`. The host binds those (picture and name of each app; a pending install shows its review card's
   text) and UI 2 draws it; the look follows the v1 capture. Keys stay with `mp_session_apps_key()` (focus follows it,
   as in Settings), so starting, installing and closing apps do not change. Waiting/empty messages use the existing
   `apps.empty` text.
3. **Placeholder pages in markup.** A `placeholder` screen: the page title over an EmptyState ("This feature is not
   available yet."), Back legend. Used by Search, Favorites, Collections and Discovery until they are built.
4. **Starting application.** Drawn by the same host as a short `starting` screen (surface colour, the text in the
   accent colour), so `mp_session_paint()` no longer calls the v1 font.
5. **Dead pages deleted.** The NETWORK and DISPLAY pages, their key handling and `network_selected` go.
6. **Charging screen in UI 2, declared in C.** It runs before the theme and the GPU host, and must not need files, so
   it is not markup: a small UI 2 declaration (battery as boxes, title, status, diagnostics) in software with the
   built-in Monogram font, same layout and timing as today; the v1 drawing goes. UI 2 is loaded from the system
   image like the other launcher hosts; if it cannot load, the screen draws nothing and the hold logic is unchanged.
7. **Fallback.** As in M4: `/run/minpocket-ui1-settings` (renamed `/run/minpocket-ui1-pages`) keeps v1 for these pages
   until M6 removes v1.
8. **Exit.** Each page matches its v1 capture or the difference is listed; the Apps flows work on the device (open an
   app, Back, a pending install card); the speed test within noise. The charging screen is checked on the host
   harness and, when the owner can, at a real low-battery boot.

Work in two parts, each shown on the device: 5a Apps, Starting application, placeholders, dead pages; 5b the
charging screen.

Owner answer (2026-12-08): plan approved; start 5a.

### 5a as built (2026-12-08, confirmed)

- The Settings host shows four screens: `settings`, the theme's `apps`, and the OS's `placeholder` and `starting`
  (added to `theme-system-screens.json`, so every theme has them unless it declares its own).
- Apps: the markup takes the keys (`mp_settings_ui2_key`); the launcher acts on `apps.close`, `app.open` and
  `app.install` and keeps the selection. Checked on the device: grid as v1, Right/Up to the Home button, open File
  Manager and return to Apps, close.
- Placeholder pages use the Library screen's layout: title in the theme's title colour and a 32 px margin, where v1 had
  white and 60 px (owner accepted as is).
- The launcher's dead NETWORK and DISPLAY pages and their helpers are gone; the v1 flag is `/run/minpocket-ui1-pages`.

### 5b as built (2026-12-08, confirmed)

- The launcher's power-hold charging screen is a UI 2 declaration in C (`native/charging-ui2.c` in minpocket): its own
  dlopen of seven engine symbols, the engine's default theme, no files. Battery boxes, title, status and detail as v1;
  same 450 ms fill and 600 ms blink. The launcher no longer links the v1 charging screen (the v1 SDK function stays in
  libminpocket-ui.so.1 until M6).
- Differences: text at UI 2 whole font scales (one step larger: title 45 px tall where v1 was 42); status and detail
  in the Storm muted grey (v1's greys are not in the palette). Checked on the host harness; on the device the normal
  boot and the speed test only, as no low-battery boot was available. M5 done.

## Milestone 6 design (draft, 2026-12-08, for review)

After M1-M5 every screen is drawn by UI 2: on the device (pT4Hc94yv3, after boot and Home) the launcher maps only
`libminpocket-ui.so.2`, and `/run/minpocket-scene-runtime-calls` (the M1 log of calls into so.1) is never created.
What remains of UI 1 in the OS is of three kinds:

- **v1 drawing still feeding UI 2.** The tray's battery icon is painted by the v1 indicator (`indicators/battery.c`
  through `status-bar.c` and `status-tray.c`) into an ARGB picture that UI 2 shows. `status-bar.c` also owns the tray
  items: it registers and ticks the indicators (battery, Wi-Fi, clock, activity, inspector).
- **Data and policies that live in v1 files but do not draw.** The theme catalogue and selection (`sdk/theme.c`,
  `theme-default.c`: ids, names, the palette the Settings host passes as roles), the controls policy (confirm/back swap,
  glyph names: `sdk/ui/controls.c`), the appearance policy (animation durations) and the font and icon style choice
  (`style.c`).
- **Fallbacks and dead code.** The flags `/run/minpocket-ui1-home`, `-tray` and `-pages` and everything behind them:
  v1 Home (`home-view.c` v1 drawing, `home.c`, `home-preview.c`, the v1 work in `prepare_cache`), the v1 Settings
  workspace (`sdk/ui/workspace.c`), the v1 Apps scene (`session/apps-theme.inc`), the session keyboard
  (`sdk/keyboard/*.c`, `keyboard-input.c`), the overlay fallbacks (`power-backdrop.c`, `action-dialog.c`,
  `task-switcher.c`, the v1 toasts in `notifications.c`), the v1 branches of the launcher's `draw()`, the snapshot
  tool's v1 path, `scene-runtime.c`, `scene.c`, `ui.c`, `paint.c`, `collection.c`, `form.c`, `component-input.c`,
  the v1 font renderer once nothing calls it, the v1-only theme scenes, and the unbuilt `status-scale-preview.c`.

Proposal, in two parts, each shown on the device:

1. **6a: nothing UI 2 shows comes from v1.**
   - The tray model moves into an OS module (`status-tray.c` grows into it). It owns the items, reads battery, Wi-Fi,
     clock and activity state directly (the indicators keep their sampling code and lose their painters) and hands UI
     2 plain values. `status-bar.c` and the indicator painters go.
   - The battery is drawn by UI 2: an SDK addition (2.0.0-pre.30): a tray item gains a battery value (level 0-100,
     charging, alert) that the TrayItem draws as a pixel battery in the item's tone, the same 26-pixel glyph and
     fill steps as v1. With public API, docs, example, a check, a golden and a release bump, per `rules/sdk-ui.md`.
   - The non-drawing data and policies move into OS modules named for what they do (`theme-catalog.c`,
     `controls-policy.c`, `appearance.c`), with no v1 headers. Behaviour unchanged.
   - Exit: the tray matches its 4c capture (battery levels, charging, low alert, Wi-Fi, clock); speed test; tray CPU
     per clock tick no higher than now.
2. **6b: the v1 code leaves the OS.**
   - The three flags and every v1 path behind them are deleted, with the files listed above. The launcher and
     `minpocket-library` no longer compile `native/sdk/ui/*.c`, `ui.c`, `scene.c`, `style.c` or `status-bar.c`.
   - **When a UI 2 host cannot load** (no fallback left): the launcher fills that layer with the theme's surface
     colour, logs one line to the kernel log and `/run/minpocket-ui2-failures`, and keeps running so the session,
     games and SSH still work. Home also tries the load again at the next page change. (Question 1.)
   - `libminpocket-ui.so.1` stays in the image until M7, unused by the OS.
   - Exit, on the device: the launcher, Home, Settings, Apps, every overlay and dialog, a game launch and exit, with
     so.1 hidden (a bind mount of an empty file over it for the test, nothing written to the system image); every
     screen as its M2-M5 capture; speed test; launcher binary size, image size and launcher memory reported before
     and after; idle power and Home scrolling not worse than pT4Hc94yv3.

What stays: the SDK core `libminpocket.so.1`; the v1 SDK sources in `native/sdk/` that M7 removes with so.1 (M6 only
stops the OS from compiling them); the theme files and their formats.

Questions for review:

1. **Failure behaviour.** With no v1 fallback, a UI 2 host that cannot load shows a plain screen and logs (above).
   Alternative: also keep one emergency line of text drawn without any UI library ("Home could not start - see
   log"), which needs a small text painter in the OS. Proposed: the plain screen, as the SDK and UI 2 ship in the same
   image and the load is checked at every build.
2. **Battery in UI 2.** A battery value on the tray item (proposed), or a general `Battery` icon component other
   screens could use too (the charging screen draws its own large one)?
3. **Split.** 6a then 6b as above, each confirmed on the device.

Owner answer (2026-12-08): "Approve, start 6a": the design as proposed, with the proposed answers (plain screen and a
log line on a failed load; a battery value on the tray item; 6a then 6b).

### 6a as built (2026-12-09, confirmed)

- Owner choice: UI 2 draws the tray's battery and Wi-Fi. 2.0.0-pre.30 adds StatusBar meters: the Pixelarticons
  battery (0-3 bars, critical, blank) and Wi-Fi (0-3 arcs, joining fade, offline) drawn from plain values in the
  theme's icon palette; the launcher's tray passes those values, not pictures painted by UI 1. On the device both
  icons are pixel-identical to the 5b capture. The developer inspector item became one line of text.
- Found while building it: the Wi-Fi icon was also UI 1 art, and both icons follow the icon style setting, which UI 2
  does not use (it draws Pixelarticons, the style on the device). The Icons setting is decided in 6b.
- Moved to 6b: `status-bar.c` becomes the tray model (the UI 1 tray fallback still needs it until 6b), and the theme,
  controls and appearance data move into OS modules.

### 6b as built (2026-12-09, confirmed)

Built in four steps, each on the device: 6b-1 tray, 6b-2 pages and overlays, 6b-3 Home, 6b-4 sources.

- **Gone from the OS:**
  - the v1 tray, the power dialog and its blurred backdrop, the volume panel, the v1 switcher, text entry and
    notification painters, and the root keyboard;
  - the v1 Home (painters, layout, captions, scene draw and keys, font tuner, developer inspector), `home.c`, and the
    `/run/minpocket-ui1-home` flag;
  - `scene-runtime.c` (the so.1 bridge);
  - 15 v1 Home tests.
- **What the launcher and `minpocket-library` compile now:** no `native/sdk/ui/*.c`, `ui.c`, `scene.c`, `style.c` or
  `status-bar.c`.
  - The controls policy (A/B swap, repeat timing), the appearance policy (animations, reduced motion, button hints)
    and the task switcher's key model are in one OS module, `native/ui-policy.c`, not the two files proposed.
  - The keyboard settings codec (`sdk/keyboard/settings.c`) stays, because the Settings rows still use it.
  - Theme colours stay on the SDK core's `mp_theme_color`.
  - Owner decision: the Typeface and Icons rows, values and packs stay; UI 2 font and icon styles come later.
- **Failure path:** a UI 2 host that cannot load leaves a plain theme background and writes one line to the kernel
  log and `/run/minpocket-ui2-failures` (`ui2-failure.c`). Unlike the proposal, Home does not retry at the next page
  change; it retries only when the launcher restarts.
- **Install and automation dialogs:** now UI 2 action dialogs. A accepts and B cancels; the v1 dialog started on
  Cancel.
- **Device results, build 0WyQDJjhv3:**
  - Home boots snapshot → UI 2 in software → UI 2 on the GPU, with no UI 2 failures, and so.1 is never mapped.
  - Every screen matches its earlier capture apart from the clock.
  - With so.1 hidden (an empty file bind-mounted over it, launcher restarted), Home, Settings and the switcher work.
    A game launch and exit was tested in the normal speed test, not with so.1 hidden; so.1 is not mapped in either
    case.
  - Home scrolling: 30 fps, 95 % of frames within 36 ms, launcher 14.0 % of a core (M1: 30 fps, 95 %, 20.7 %).
  - Launcher RSS on Home: 32.7 MB (6b-3: 35.3 MB; M1: 39.0 MB).
  - boot_a: 5,520,896 bytes (6a: 5,611,520). system_a: 10,215,424 bytes (6a: 10,248,192). The launcher binary is
    unchanged in size, since the linker already dropped the unused v1 code.
  - Speed test: Home 673.5 ms (baseline 666.5), boot-to-game 2132 ms (2372).
- **Not measured (owner, 2026-12-09: deferred):** idle and video power. They need the device on battery.

## Milestone 7 design (draft, 2026-12-09, for review)

Survey (2026-12-09, after 6b):
- **Who builds or ships so.1:**
  - `native/sdk/Makefile` builds it from `native/sdk/ui/*.c`, `keyboard/*.c`, `native/ui.c` and `native/scene.c`,
    with its examples and tests.
  - `minpocket-app-platform.mk` installs it.
  - `pack-system-image.py` packs it (the `minpocket-ui` 1.31.0 runtime entry, the on-demand list and the required
    list).
  - `package-sdk.py` puts it in the SDK package, with `minpocket-ui.pc` and `abi/libminpocket-ui.so.1.abi`.
- **Who links or loads it:** nothing. First-party apps (File Manager, Gallery, Input Plus, Scraper), the Lua, Python
  and Rust bindings and UI 2 do not use it. UI 2 has its own controls and appearance policy reading.
- **What the OS still takes from its headers:**
  - path and struct definitions from `minpocket-controls.h`, `minpocket-appearance.h` and
    `minpocket-keyboard-settings.h` (implemented in `ui-policy.c` and `sdk/keyboard/settings.c`);
  - `minpocket-document.h` (the document API Home and the session use);
  - the `mp_ui_scene_value` type in `home-theme.inc`/`runtime-home.c`;
  - the task-switcher types in `minpocket-ui.h`.
- **Unchanged:** the SDK core `libminpocket.so.1` (client, theme, font, media, storage) and the UI 2 app host
  `libminpocket-ui2-host.so.1`.
- **minpocketui:** 19 local commits since the phase 6 push (pre.25 to pre.30 and the 0007 notes). There is no app
  template yet; the docs are DESIGN, COMPONENTS and MARKUP.

Work, in two parts, each shown to the owner:

1. **7a, so.1 leaves the OS and the SDK (minpocket).**
   - Delete:
     - `native/sdk/ui/`, `keyboard/keyboard.c`, `keyboard/session.c`, `native/ui.c`, `scene.c`, `style.c`;
     - the v1 UI headers;
     - `minpocket-ui.pc.in`, `exports.map` for so.1, its ABI file, its examples and tests, and the native tests
       that still link them.
   - What the OS still needs moves into OS-private headers next to `ui-policy.c`: the controls, appearance and
     keyboard-settings definitions, the document API it calls, and its own scene-value and task-switcher types.
     `sdk/keyboard/settings.c` becomes OS code.
   - The Makefile, app-platform, `pack-system-image.py` (the `minpocket-ui` entry goes; a guard fails the image if
     `libminpocket-ui.so.1` reappears) and `package-sdk.py` drop it.
   - `native/sdk/README.md` and `UI.md` point app developers to UI 2 and the app host.
   - Exit, on the device:
     - an image with no so.1 file;
     - the launcher, Home, Settings, Apps, the overlays and dialogs, the switcher, and a game launch and exit;
     - the four first-party apps start;
     - every screen as its 6b capture;
     - speed test, image size and launcher memory.
2. **7b, UI 2 `2.0.0` (minpocketui).**
   - Add an app template (`examples/app-template`: a small app on the MinPocket UI 2 host with a Page, a list,
     a dialog and the hint bar, building with the SDK package, plus a docs page that walks through it).
   - The README says UI 2 is the only MinPocket UI.
   - The version becomes `2.0.0`, with a CHANGELOG entry; the OS image takes `minpocket-ui2` 2.0.0.
   - Tag `v2.0.0` and push the phase 7 commits only after the owner's yes.

Questions for review:

1. **The policy headers.** The OS keeps the controls, appearance and keyboard-settings definitions private (proposed),
   since UI 2 apps read the same `/run` files through UI 2. Alternative: keep them as SDK core API in
   `libminpocket.so.1` for apps that do not use UI 2.
2. **Template place.** In minpocketui `examples/app-template` (proposed, with the library it shows), or in the
   MinPocket SDK package next to the app host?
3. **Power.** The idle and video power run deferred from 6b runs at the 7a device check if the MP1 is on battery then,
   or stays deferred?

Owner answer (2026-12-09): "Approved": the M7 design with the proposed answers (policy definitions private to the
OS; the template in minpocketui `examples/app-template`; the deferred power run at the 7a device check if the MP1 is
on battery then).

### 7a as built (2026-12-09, confirmed by the owner)

- The OS, the SDK and the system image no longer contain `libminpocket-ui.so.1`, its headers, `.pc`, ABI file,
  examples or tests. The scene interpreter (`scene.c`), `ui.c`, `style.c`, the PocketKeys and SDK keyboard sources and
  the vendored `clay.h` are gone. The never-linked UI 1-era screen framework (`native/screen`, `framework/screens`)
  went too, because it was built only from those sources.
- What the launcher still uses moved into OS-private headers: `ui-policy.h` (controls and appearance policy),
  `task-switcher-model.h` (`mp_switcher_*` key model), `keyboard-settings.h/.c`, `home-model.h` (Home binding values).
- The system-image packer fails the build if `libminpocket-ui.so.1` reappears. System image 9,986,048 bytes (6b:
  10,215,424).
- Device (build h4HHQ114): no so.1 file; renderer ends in `ui2`, no UI 2 failures; launcher RSS 32.6 MB; Home, rail,
  Library, Settings, Apps captures match 6b except the clock; switcher dialog unchanged; File Manager, ScreenScraper,
  Screenshots and Input+ start and close. Speed test medians: Home 673 ms (baseline 666.5), boot-to-game 2135 ms
  (2372); all 6 runs good. The power run stays deferred (charger online).

### 7b as built (2026-12-09, confirmed by the owner)

- minpocketui 2.0.0: `examples/app-template` (Screen, list, info and confirm dialogs, hint bar; `app.c` on the UI 2
  host, `preview.c` on a desktop, `manifest.json`, Makefile `preview`/`app`/`package`), test `app-template`,
  `docs/APP-TEMPLATE.md`, README status, CHANGELOG 2.0.0 (API/ABI of pre.30, frozen for 2.x). 74/74 tests.
- The OS ships it as runtime `minpocket-ui2` `2.0.0-r1` (sorts after every `2.0.0-pre.N`).
- Device (build j1CtAebT): no so.1; renderer ends in `ui2`, no failures; RSS 32.7 MB; screens = 7a apart from the
  clock; the four first-party apps start and close. The template, cross-built with the OS toolchain, installs from
  `Data/Apps` through the Apps page's install prompt, runs (list, Open and Remove dialogs, Back to Home) with an empty
  log. Speed: Home 673.5 ms (baseline 666.5), boot-to-game 2236 ms (2372); all 6 runs good. Power run still deferred.
