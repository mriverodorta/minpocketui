# Proposal 0005: phase 5, apps

Status: **done 2026-12-07** (approved: "Approve as recommended"; answers below; see "Phase 5 closed"). Scope: roadmap phase 5 in
`docs/DESIGN.md` §12 (file manager, scraper, transfers, input tester, gallery, picker). Like 0001-0004, the API shape
and the order of work are reviewed before anything is built.

## Where these apps are today

All of them are MinPocket OS apps on the v1 SDK. Each runs as its own process on the session's client protocol
(`mp_client_*`) and declares the v1 display integration in its manifest. Their look and controller behaviour are the
bar for the port.

| App | Today | UI built from |
|---|---|---|
| File manager | folders and files with icons and sizes, rename, copy/move/delete, choice and confirm dialogs | a hand-built Clay list, the SDK directory model, v1 keyboard and dialogs |
| Transfers | a background service with a progress page, conflict choice and the tray text | a v1 form, percent or busy progress, v1 dialogs |
| Scraper | options, account (user name and password), a job page with stage, done/total and percent | a v1 form, v1 keyboard (password mode), custom text drawing |
| Input tester | sticks, d-pad, face and shoulder buttons drawn live, stick calibration | custom drawing (rectangles, circles, chamfers, plots) in a form callback |
| Gallery (Screenshots) | a 4-column thumbnail grid with dates and paging, a full-screen viewer (Left/Right, hide strips, delete) | the SDK gallery and image viewer, asynchronous decode with hardware scaling |
| Picker | file/folder picker in the SDK; no first-party app uses it yet | the SDK picker widget |

## What UI 2 already has, and what is missing

Already there: Page, Rail, the row family, dialogs, the action dialog, toasts, the legend bar, TextField with the
keyboard (plain, password, PIN), images and vertical scrolling.

Missing for these apps:
1. **List and ListItem** for long collections: leading icon, title, secondary text or size on the right, ellipsis,
   virtualised so a folder of thousands of entries declares only what is visible; multi-select for copy/move.
2. **Grid** (tile grid): 2-D focus, columns from the container width, each cell's size reported so thumbnails decode
   at that size, virtualised or paged.
3. **Progress** (determinate and busy) and **Spinner**.
4. **Canvas**: a painter callback with a clip rectangle on the engine's target, and small fill/frame/circle/text
   helpers, for drawing that is not layout (the input tester). Already planned in §4.
5. **ImageViewer**: full screen, step through a collection, a caption strip that hides, a low-resolution placeholder
   while the image loads. Zoom and pan stay out (v1 has none).
6. **Picker**: a file/folder picker block built on List and a directory model the app supplies.
7. **EmptyState**: icon, title and hint for an empty folder or no screenshots.

Not UI: decoding, the directory model, jobs and the tray stay with the OS SDK. A UI 2 app keeps using `mp_client`
for the session and renders into its surface through a small host adapter, as the phase 2-4 test apps did. That
adapter becomes part of the SDK (an "app host" for UI 2), so apps do not each write one.

## Goal and exit

The six apps run on UI 2 with the same features and controller behaviour, and every component they need is a
UI 2 component (no private widgets in an app). Exit, measured on the MP1:
- pixel comparison of each app's main screens against today's captures, with the differences listed for approval;
- per-update CPU and idle wakeups at least as good as the v1 app; power A/B on the file manager and the gallery;
- large collections: a 5,000-entry folder and 1,000 screenshots scroll at 30 fps without stalls;
- the speed test unchanged (apps are not on the boot path, but the shared libraries are).

## Order of work

Each milestone ends with tests and goldens, and the ones marked *device* with an MP1 measurement.

1. **Reference captures of today's apps** (device) and a UI 2 app host in the SDK (the adapter the test apps used,
   made public with docs and an example), plus the manifest value for a UI 2 display integration.
2. **List/ListItem with virtualisation, EmptyState, Progress and Spinner.** Goldens and a long-list benchmark.
3. **File manager on UI 2** (device), then **Transfers** (same package).
4. **Grid and ImageViewer; Gallery on UI 2** (device), keeping the OS decode path.
5. **Canvas; Input tester on UI 2** (device).
6. **Scraper on UI 2** (device), with the password TextField.
7. **Picker** on List, with an example; v1 apps keep the v1 picker.
8. **Device run**: all six apps, pixels, CPU, power, long collections, speed test.

## API sketch

```c
/* A virtualised list: the engine asks for the rows it shows. */
typedef void (*mp_ui_list_row_fn)(mp_ui *ui, unsigned index, void *user);
bool mp_ui_list(mp_ui *ui, const char *key, unsigned count, unsigned *focused, mp_ui_list_row_fn row, void *user,
                const mp_ui_list_props *props);           /* props: row height, multi-select set, empty state */
void mp_ui_list_item(mp_ui *ui, const mp_ui_list_item_props *props); /* icon, title, detail, selected, disabled */

bool mp_ui_grid(mp_ui *ui, const char *key, unsigned count, unsigned *focused, mp_ui_grid_cell_fn cell, void *user,
                const mp_ui_grid_props *props);            /* props: columns or min cell width, cell aspect */
void mp_ui_progress(mp_ui *ui, const char *key, int percent /* < 0: busy */, const mp_ui_style *style);
void mp_ui_canvas(mp_ui *ui, const char *key, mp_ui_paint_fn paint, void *user, const mp_ui_style *style);
bool mp_ui_image_viewer(mp_ui *ui, const char *key, bool *open, unsigned count, unsigned *index,
                        mp_ui_viewer_image_fn image, void *user, const mp_ui_image_viewer_props *props);
bool mp_ui_picker(mp_ui *ui, const char *key, bool *open, const mp_ui_picker_props *props);
void mp_ui_empty_state(mp_ui *ui, const char *key, const mp_ui_empty_state_props *props);
```

New functions go in a new symbol-version node; existing structures keep their meaning.

## What stays out

- Home (phase 6), the OS's own Settings, and removing the v1 library (phase 7).
- New app features (zoom in the viewer, new file operations, new scraper sources).
- Moving decoding, jobs or the directory model into UI 2.

## Questions for review

1. Order: file manager first (the most-used app and the List it brings), or gallery first (the Grid and viewer)?
2. Should a UI 2 app link the library from the system (a new `requires` entry and runtime minimum), or bundle its
   own copy until phase 7?
3. Multi-select in the file manager: keep today's behaviour exactly, or take this chance to change it?
4. Differences from today's look: allow small token-driven ones listed for approval, as in phase 4?

## Owner's answers (2026-12-06)

1. File manager first: it is the most-used app and brings the List that most of the others need.
2. UI 2 apps link the library installed with the system (a `requires` entry and a runtime minimum), as the owner's
   rule for UI 2 says: apps use whichever version is available.
3. The file manager keeps today's multi-select behaviour exactly.
4. Small token-driven differences from today's look are allowed, each listed for approval, as in phase 4.

## Milestone 1 results (2026-12-06)

- **Reference captures** of today's file manager, scraper, input tester and gallery (main screens, menus, viewer and
  the delete question) were taken on the MP1 for the side-by-side checks of later milestones. Transfers opens only
  from a file operation, so it is captured in milestone 3.
- **UI 2 app host** in the MinPocket SDK: `libminpocket-ui2-host.so.1` with `<minpocket-ui2-host.h>` (runtime
  `minpocket-ui2-host` 1.0.0-r1, symbol node `MINPOCKET_UI2_HOST_1`). It renders the engine straight into the
  session's surface buffers with `MP_UI_ORIENT_270`, presents only the damage, tracks each buffer's age, feeds the
  controller with the system's controls policy (ignoring the session's own repeats) and repaints everything on a
  return to the foreground. `mp_ui2_host_frame()` and `mp_ui2_host_event()` fit an app's own loop;
  `mp_ui2_host_run()` is the whole loop. The SDK has its documentation, an example (a settings-style page) and a
  check against a fake session (whole first frame, damage-only presents, swallowed repeats, app events, focus
  repaint, run loop).
- **Manifest**: the display integration stays `minpocket-v1` (same session protocol). A UI 2 app names the runtimes
  `minpocket-ui2` (this library, 2.0.0-pre.5 on the device) and `minpocket-ui2-host` in `requires` with
  `runtime_minimums`. Version strings compare like `strverscmp`, so the final release will be named `2.0.0-r1`.
- **Device**: the OS image now installs both runtimes. Speed test unchanged: Home 675 ms (median of 6),
  boot-to-game 2138 ms.

## Milestone 2 results (2026-12-06)

- **List and ListItem** (`mp_ui_list()`, `mp_ui_list_item()`): the list is one focusable element that keeps the
  focused index, declares only the rows that fit and scrolls by whole rows, with a scrollbar, hold-to-repeat, optional
  wrap and L1/R1 paging, an Accept legend and a callback for the screen's own row actions (mark, actions menu). Up and
  Down on the first and last row are left to the screen unless the list wraps. ListItem has an icon or small image,
  the title with an ellipsis, a detail on the right and a multi-select mark.
- **EmptyState**, **Progress** (determinate and busy) and **Spinner**; the busy bar and the spinner time their own
  frames, so hosts need no timers.
- **Long-list benchmark** (`tests/test-collections.c`, Linux aarch64 container on the development Mac): a Down step
  costs 31.2 us with 50 entries and 33.2 us with 5,000; both declare the same 13 rows.
- **Golden** `collections`; tests pass with gcc and clang (warnings as errors), clang ASan+UBSan and musl.
- New in the API: `MP_UI_FEATURE_COLLECTIONS` and the size token `row-list` (39, the v1 file manager's row). Look
  differences for the milestone 3 review: the focused row uses the settings rows' focus colours (light background,
  dark text) rather than v1's darker highlight, and the built-in icons have no file-type icons yet (needed in
  milestone 3).
- One limit: the layout engine fits rows to the width only when they are not clipped, so a list lays itself out once
  before it declares rows: its very first frame is empty for one step.

## Milestone 3 results (2026-12-06)

- **File manager 1.8.0 on UI 2** (device): the v1 folder logic with the screen declared from Screen, Pane, List,
  ListItem, EmptyState and the menu, action, info and text dialogs; folders come from the OS SDK's directory model
  (MinPocket SDK 1.15.0), so the app no longer loads the v1 UI library. Multi-select, Places, Actions, Rename, copy and
  Exit behave as before. Headless check: first frame 1.5-2.0 ms, 31-39 us per Down step. On the MP1 the Home speed
  test is unchanged (674.5 ms).
- **Transfers 1.7.0 on UI 2** (device), checked in a real copy: progress, the cancel question, the name-conflict menu
  and the result line.
- Added for them: list `pages` on L2/R2 (`MP_UI_LIST_PAGES_TRIGGERS`) and `scroll_titles`, `mp_ui_menu_dialog()`
  (every pick reported), legends for Select, L2 and R2, Screen, Pane, `mp_ui_text_dialog()` and `MP_UI_ICON_FILE`.
- Look differences approved by the owner for both apps: a taller title row (11 list rows instead of 12), 16 px row
  icons, integer text scales, the UI 2 legend order and glyphs, a check for marked rows, menus without wraparound, and
  in Transfers a thinner full-width progress bar with the percentage at the row's end and clearer cancel legends
  ("Cancel copy", "Keep copying"). The actions menu gets its own redesign later.

## Milestone 4 results (2026-12-07)

- **Screenshots on UI 2** (device), redesigned with the owner over the milestone (round 3 mockups, then the compact
  drawer of round 5): a 3-column flow grid of pictures without names (`MP_UI_GRID_FLOW`), a compact screen title in
  the tray row, a viewer that opens with the UI hidden (A toggles it), and a right info drawer fed by the picture's
  EXIF data (`mp_ui_info_title()`, `mp_ui_info_fact()`), sliding in over 500 ms. Play asks a Yes/No question.
- On the OS side (not UI 2): in-process JPEG decode with the system's libjpeg-turbo (~15 ms instead of ~110 ms for a
  960x720 picture), a 4-picture cache with read-ahead, the tray hidden over the picture alone, and the app as the
  system's picture viewer for other apps (File Manager's A on a `.jpg`, B returns to the opener).
- 2.0.0-pre.7 (Grid, GridTile, ImageViewer), pre.8 (flow grid, compact screen, Drawer) and pre.9 (compact info rows,
  two-line ellipsis, drawer duration token and slide fixes). Speed test on the MP1 unchanged: Home 679.5 ms.
- Left for the milestone 8 device run: the gallery's power A/B and the 1,000-screenshot scroll.

## Milestone 5 results (2026-12-07)

- **Canvas** (2.0.0-pre.10, `MP_UI_FEATURE_CANVAS`): `mp_ui_canvas()` with a paint callback, its data and a
  revision, and the painter (`mp_ui_paint_fill`, `_frame`, `_circle`, `_disc`, `_text`, `_text_width`, `_color`). It is
  clipped to its box and repainted only when its revision or box changes; scale, orientation, layers and fades are
  handled by the engine. Test `paint`, golden `canvas`.
- **Input+ 1.2.1 on UI 2** (device): Screen and legend bar, the controller diagram and the stick plot in two canvases
  with theme colours. The app reads every button and stick event itself (the controller is its subject) and takes
  the A/B policy from the engine. On the MP1: held buttons light, the test and calibration flows work, the Home speed
  test is unchanged (678.0 ms). Look differences approved by the owner: the UI 2 Screen frame, integer text sizes in
  the diagram, theme role colours, the UI 2 legend order and a one-item Select + Start legend in test mode.

## Milestone 6 results (2026-12-07)

- **Scraper 1.7.0 on UI 2** (device), with no new component: Screen, TextField (password kind for the password),
  select, slider, switch and nav rows, a List with EmptyState for the systems, and Progress on the job page. The
  worker and its protocol did not change (its binary is byte-identical to 1.6.1). On the MP1: start page, systems,
  content, other settings, account and the password keyboard, read-only. Look differences for the owner (the filter
  page became a select row, notices in the uncoloured status line, the TextField value width) are listed in the
  private review notes.

## Milestone 7 results (2026-12-07)

- **Picker** (2.0.0-pre.11, `MP_UI_FEATURE_PICKER`): `mp_ui_file_picker()` built on Screen, List, ListItem,
  EmptyState and the menu dialog. The app keeps the directory model; the picker reports enter, up, place, chosen file,
  chosen folder or cancelled. It is named `mp_ui_file_picker` rather than the sketch's `mp_ui_picker` so that its
  names never clash with the v1 picker (`mp_ui_picker` is the v1 picker's type), which v1 apps keep. Test `picker`,
  golden `picker`, example `examples/picker` (opendir model) with a headless smoke test. No first-party app uses it
  yet.

## Milestone 8 results (2026-12-07)

Device run on the MP1, each UI 2 app against its v1 version (installed side by side and swapped with the store's
rollback).

- **Idle wakeups** (app in front, 30-65 s): File Manager 4.0/s (v1 4.1), Screenshots 4.1 (v1 1.0), Input+ 4.1 (v1 1.0),
  Scraper 1.1 (v1 1.1). Input+ and Screenshots are worse: their loops wait in `mp_client_poll()`, whose transport
  caps every wait at 250 ms, while the Scraper waits in `mp_client_wait()` until the 1 s heartbeat. The UI 2 host's
  own loop has the same cap. Whole-device idle power shows no difference beyond drift (1.51-1.53 W either way).
- **CPU per Down tap**: File Manager 13.7 ms (v1 2.7), Screenshots 2.0 (v1 2.3), Input+ 28.7 (v1 34.0), Scraper 5.3
  (v1 5.7). The File Manager's cost is its animated focus and scroll (several frames per tap instead of one).
- **5,000-entry folder**, Down held 10 s: File Manager 30.0 fps, no frame gap over 33.5 ms, 24 % CPU, 1.77 W (v1:
  12.6 fps, 100 ms gaps, 44 % CPU, 1.96 W).
- **1,000 screenshots**, Down held 10 s: 16.9 fps, gaps up to 100 ms, 90 % CPU, bound by thumbnail decoding (v1, with
  a smaller four-column grid: 25.9 fps). Not met.
- **Speed test** on the same build: Home 678.5 ms, unchanged.
- Pixels: every app's differences were listed during its milestone; all are approved except two Scraper questions.

Not met, so phase 5 stays open: the idle wakeups of Input+ and Screenshots (and the host loop), and the gallery's
1,000-picture scroll. Proposed fixes, for review: wait in `mp_client_wait()` (or let the transport sleep until the
heartbeat) when nothing is animating; profile the gallery's held scroll (decode scheduling, cache size, per-frame
cost of the grid) before changing it.

## Phase 5 closed (2026-12-07)

The open items, measured on the MP1 with the same methods:

- **Idle wakeups**: the SDK's UI 2 host and the apps sleep in `mp_client_wait()` when nothing animates: File Manager,
  Input+ and Screenshots 1.0 per second each (were 4).
- **1,000 screenshots**, Down held 10 s: 30.0 fps with no slipped frame in five runs, 12.5-14.5 % CPU. The flow grid
  eases its scroll (2.0.0-pre.12), Screenshots pauses decoding while the grid moves, and the OS raises the CPU clock
  only while the screen moves on input (SDK motion boost).
- **File Manager per Down tap**: 2.3-3.0 ms (v1 2.7). The owner chose to drop the focus fade (2.0.0-pre.14): focus
  looks change at once, so a step draws one frame instead of about seven. The same release fixes layout slowing over
  a session (Clay's records of undeclared clip elements are now dropped).
- **Scraper questions**: the Screen status line takes a tone (`mp_ui_screen_end_tone`) and TextField values may be
  400 px wide (2.0.0-pre.13); the owner chose both.
- **Speed test**: Home 678.0 ms, unchanged.

Every exit criterion above is met. Released as 2.0.0-pre.14; phase 6 follows proposal 0006.

