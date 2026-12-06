# Proposal 0004: phase 4, overlays

Status: **approved 2026-12-05** (owner: "Approved"; answers to the review questions below); **done 2026-12-06**: milestones 1-7 built and measured (5-7 in the overnight run of 2026-12-06), reviewed by the owner on the device, and the open items of milestone 7 closed (last section). Scope: roadmap phase 4 in `docs/DESIGN.md` §12 (Toast/ToastStack, Hud, power dialog,
task switcher, keyboard), with the design in §4.1 (overlay components), §5 (focus scopes) and §6.4 (z layers and
process model). Like 0001-0003, the API shape and the order of work are reviewed before anything is built.

## Where these overlays are today

All five exist in the MinPocket OS as v1 code. They are the approved appearance and behaviour that phase 4 rebuilds
as UI 2 components.

| Overlay | Today | Drawn by |
|---|---|---|
| Toasts | `mp_client_notify()`: neutral, info, alert, warning, error; up to 384 bytes and a 32x32 alpha icon; upper right; 3 visible, 8 queued; 2-5 s by length; duplicates dropped; no focus | the launcher (`native/session/notifications.c`), into its frame |
| Volume indicator | 380x54 level panel near the top left, slides down from the top edge and back | the launcher; on the overlay plane over Home and apps since phase 3 milestone 6; RetroArch's own panel over games |
| Power dialog | Power off / Restart / Cancel over a blurred copy of the screen; opens over a paused game's last frame | the launcher (`mp_action_dialog_draw()` plus `native/power-backdrop.c`) |
| Task switcher | running apps, the selected one's name under its icon, over the blurred screen | the launcher (`native/sdk/ui/task-switcher.c`, laid out with Clay) |
| Keyboard (PocketKeys) | QWERTY, shift, numeric, symbols, accent popups, dock at y 480; captures input while open | the app's process (`native/sdk/keyboard/`), painted by `mp_client_present()` |

The launcher does not link UI 2 yet: the library ships only inside the example apps.

## Goal and exit

The five overlays are UI 2 components that apps and the system share. The system session draws toasts, the HUD,
the power dialog and the task switcher with them; apps get Toast, Hud-style feedback and the Keyboard as ordinary
components inside their own tree.

Exit, measured on the MP1:
- appearance: each overlay's device render matches its headless golden, and the goldens match the v1 renders or an
  owner-approved difference;
- a toast or the HUD over a running game never touches the game's frame (scanout capture of the primary plane
  unchanged), and the volume key reaches the screen as fast as today;
- an animating overlay frame within the §6.7 budget (≤ 8 ms CPU at 30 fps) and no extra wakeups while nothing is
  shown;
- the OS speed test unchanged within noise (UI 2 starts in the launcher only after the second display refresh);
- the launcher's added memory reported, and the existing v1 calls (`mp_client_notify()`, `mp_keyboard_*`) keep
  working and show the new components.

## Order of work

Each milestone ends with tests and goldens, and the ones marked *device* with an MP1 measurement.

1. **Reference renders of today's overlays.** A host test renders each v1 overlay (toast types with and without icon,
   one to three stacked, the volume panel, the power dialog and its pending states, the task switcher, each keyboard
   layout and an accent popup) into images. They are the appearance the UI 2 goldens are checked against; any
   difference is listed for the owner instead of silently accepted.
2. **Toast and ToastStack.** A Toast (type, message, optional icon, the length-based duration) and a ToastStack that
   queues, drops duplicates, shows at most three and animates presence and reflow with the existing motion tokens.
   Toasts never take focus. Apps can use it inside their own tree; the system uses the same component for system
   toasts.
3. **Hud.** A level indicator (volume, brightness; icon, value, track) with slide presence and a hide timer that
   restarts on each change. Value changes animate the track without re-running presence.
4. **System overlays in the launcher (OS, device).** The launcher links the library and draws system toasts and the
   HUD with these components into one system overlay surface on the plane from phase 3 milestone 6. Because the MP1
   has a single usable overlay plane, the surface covers the union of what is visible (toast stack, HUD, or both) and
   is resized as they come and go, rather than giving the plane to one and drawing the other in the frame. Over games
   this replaces RetroArch's own volume panel only if the owner wants it (question 3). The library is initialised
   lazily, after the second display refresh, so boot is not touched. This is an OS change and follows the OS's SDK
   release rules; the speed test runs before it ships.
5. **Power dialog and TaskSwitcher.** The power dialog is an action dialog with three actions and pending states over a
   Backdrop (a new primitive: a blurred, dimmed copy of what is below, captured once when it opens). TaskSwitcher is
   a horizontal collection of app icons with the selected name, using focus and the derived legend bar. Both own a
   focus scope while open; the launcher shows them in place of the v1 drawing, including over a paused game's last
   frame.
6. **Keyboard and TextField.** A Keyboard component with the PocketKeys layouts, accent popups and dock position,
   opened by TextField as a focus scope in the app's own tree, so focus returns to the field on close. The v1
   PocketKeys stays for v1 apps until phase 7 removes the previous library.
7. **Device run.** The pixel comparison of every overlay against its goldens; volume-key-to-scanout latency against
   today; a game running with the HUD and a toast up (game frame untouched, power and frame pacing against the same
   game without them); overlay animation budgets; idle wakeups; the OS speed test and the launcher's memory.

## API sketch

Names are not final; the headers are the reference once approved. Same style as the phase 2 components: controlled,
keyed, declared inside `mp_ui_step()`, size-first props structs, a new feature flag `MP_UI_FEATURE_OVERLAYS`.

```c
/* components.h */
typedef enum mp_ui_toast_type {
  MP_UI_TOAST_NEUTRAL = 0, MP_UI_TOAST_INFO, MP_UI_TOAST_ALERT, MP_UI_TOAST_WARNING, MP_UI_TOAST_ERROR
} mp_ui_toast_type;
typedef struct mp_ui_toast {
  uint32_t size;         /* sizeof(mp_ui_toast); 0 is accepted for literals */
  uint8_t type;          /* mp_ui_toast_type */
  const char *message;   /* up to 384 bytes */
  const uint8_t *icon;   /* optional 32x32 alpha mask */
  uint32_t duration_ms;  /* 0 = 2-5 s by length, as today */
} mp_ui_toast;
/* Queues a toast on the stack named key; false for a duplicate or a full queue (8). Callable outside the declare
 * callback, so a system event can post at any time. */
MP_UI_API bool mp_ui_toast_post(mp_ui *ui, const char *key, const mp_ui_toast *toast);
/* Declares the stack: at most three shown, upper right, never focused. */
MP_UI_API void mp_ui_toast_stack(mp_ui *ui, const char *key);

typedef enum mp_ui_hud_kind { MP_UI_HUD_VOLUME = 0, MP_UI_HUD_BRIGHTNESS } mp_ui_hud_kind;
/* Shown while *visible; it clears *visible after hide_after_ms without a change of value. */
MP_UI_API void mp_ui_hud(mp_ui *ui, const char *key, bool *visible, uint8_t kind, int value, int minimum, int maximum,
                         uint32_t hide_after_ms);

/* A modal layer's background: a blurred, dimmed copy of the screen below, captured when it opens. */
MP_UI_API void mp_ui_backdrop(mp_ui *ui, const char *key, const mp_ui_backdrop_props *props);
/* A dialog with up to three actions; returns the chosen action once (MP_UI_DIALOG_ACCEPT, _ALTERNATE, _BACK). */
MP_UI_API int mp_ui_action_dialog(mp_ui *ui, const char *key, bool *open, const mp_ui_action_dialog_props *props);
MP_UI_API bool mp_ui_task_switcher(mp_ui *ui, const char *key, bool *open, unsigned *selected,
                                   const mp_ui_task *tasks, unsigned count);
/* A text row that opens the Keyboard as a focus scope; returns true when the text was committed. */
MP_UI_API bool mp_ui_text_field(mp_ui *ui, const char *key, const char *label, char *text, size_t capacity,
                                const mp_ui_text_field_props *props);
```

The power dialog is not a component of its own: it is the action dialog (the existing dialog layer with three
actions and pending states) over a Backdrop, so the system and apps share one dialog. The Keyboard is internal to
TextField; a public `mp_ui_keyboard()` can follow if an app needs the keyboard without a field.

## What stays out

- Replacing Home or the OS's own Settings with UI 2 (phase 6 and a later decision).
- Removing v1 toasts, PocketKeys or the v1 dialogs from the SDK (phase 7); v1 apps keep them.
- Sheet and Menu (§4.1 overlays not listed for this phase); they can follow when an app needs them.
- New system behaviour (toast actions, notification history, brightness keys): this phase rebuilds what exists.

## Questions for review

1. Should the launcher link the UI 2 library now (initialised after the second refresh) so the system session draws
   its overlays with the same components as apps? The alternative is a separate overlay process, which costs a
   process and IPC for every toast.
2. With one usable overlay plane, should the system compose toasts and the HUD into one surface covering whatever is
   visible (milestone 4), or give the plane to the HUD and draw toasts in the frame (not possible over a game)?
3. Over games, should the system HUD replace RetroArch's own volume panel, or leave the game's panel as it is today?
4. Appearance: rebuild each overlay to match today's renders exactly, or allow small token-driven differences that
   you approve from the milestone 1 comparison?

## Owner's answers (2026-12-05)

1. The launcher links the UI 2 library now, initialised after the second display refresh.
2. Toasts and the HUD share one system overlay surface covering what is visible.
3. Over games, the system HUD replaces RetroArch's own volume panel.
4. Overlays may differ slightly from today's look; the differences are listed from the milestone 1 comparison for
   approval.

## Milestone 1 results: reference renders (2026-12-05)

The OS's own drawing code rendered today's overlays on a desktop host, 960x720 over a synthetic backdrop, 20
images: each toast type, a toast with an icon and long text, a stack of three with a fourth queued, the volume
indicator at 0, 5 and 100 %, the power dialog with its default message, another message and the pending state (over
the radius-6 backdrop blur), the task switcher on a plain task and on one with a background job, and PocketKeys in
each of its four layouts plus the accent popup. The images stay in the private MinPocket workspace (they show the
product UI and are not part of this repository); the UI 2 goldens are compared against them, and differences are
listed for approval.

Limits: the renders use the built-in default theme rather than the theme loaded on a device, task icons are initials
instead of app artwork, and the toast icon is a synthetic mask. Colours on the device are checked in milestone 7.

## Milestone 2 results: Toast and ToastStack (2026-12-05)

`mp_ui_toast_post()`, `mp_ui_toast_stack()`, `mp_ui_toast_count()` and `mp_ui_toast_clear()` (2.0.0-pre.5,
`MP_UI_FEATURE_OVERLAYS`), as sketched, with three additions the component needed:

- `MP_UI_LAYER_TOAST`, a layer above modal layers that holds neither focus nor actions. Focus scopes, action routing
  and the legend bar now look for modal layers only.
- Engine timers: a declaration can ask to run again at a given time, and `mp_ui_step()` returns the time until then.
  A toast costs no frames while it is simply shown; the engine wakes when one is due, fades it (200 ms) and sleeps.
- Images fade with `style.presence`. Before, an image in a fading element appeared and disappeared at once, which
  a toast's icon would have shown.

Tests: `test-toasts` (validation, the queue of eight, duplicates, durations counted from when a toast is shown, the
wakeup times, the page and an open dialog keeping focus and actions, idle once all are gone, the icon half-way
through its fade) and the `toasts` golden. Linux gcc, clang and clang with ASan and UBSan: 34 of 34 tests pass.

Compared with today's toasts, rendered at 960x720 with the same messages below a 46-pixel status area:

- Same: the corner, the 16-pixel right margin and 8-pixel gap, the rows (y 54, 118, 182), the 56-pixel height of a
  one-line toast, the 3-pixel accent bar, the 32-pixel glyph or icon cell, the glyphs, three shown and eight held,
  the durations and duplicate rule.
- Different, for approval:
  - The text is Monogram at twice its size (the `xs` type token), crisp and about 10 % narrower than today's 17-pixel
    text, so each toast is a little narrower.
  - Colours come from the UI 2 tokens: the panel is `surface` with a `border` outline (today: the panel colour with
    the lighter boundary colour), info uses `accent` (cyan) and alert uses `info` (blue) for the bar and glyph.
  - Toasts fade in and out and the others move up, where today they appear and disappear at once.

## Milestone 3 results: Hud (2026-12-05)

`mp_ui_hud(ui, key, &visible, &props)` with `kind`, `value`, `minimum`, `maximum`, `hide_after_ms` and `x` in a props
struct (the sketch had them as arguments). The panel sits in the toast layer; it slides down from the top edge by
opening a clipped box with the panel pinned to its bottom, on the snappy spring (today: 180 ms in, 155 ms out). It
hides 2 s after the last change, as today, and the engine sleeps until then. A new value restarts the time and moves
the fill on the same spring.

Tests: `test-level-hud` (hidden until shown, the slide, the position and size, the wakeup time, a new value
restarting it, the fill at 50 % and 100 %, "100%" fitting its place, focus and actions left to the page, idle after
hiding) and the `level-hud` golden. Linux gcc, clang and clang with ASan and UBSan: 36 of 36 tests pass.

Compared with today's indicator at 5 % (960x720):
- Same: position (96, 0), size 380x54, the label, the track's place and height, the percentage and its place, the
  2-second hide.
- Different, for approval: the panel has an outline on all four sides (today the top edge has none); the track is the
  `track` colour (lighter than today's recess colour) and the fill is `accent` (cyan; today a light blue); the fill
  moves on a spring when the value changes, where today it jumps.

## Milestone 4 results: the launcher draws its overlays with UI 2 (2026-12-06)

- Library: `mp_ui_target.flags` with `MP_UI_TARGET_TRANSPARENT` (straight alpha, damage cleared to 0) and
  `mp_ui_painted_bounds()`. The launcher declares a root without a background holding the toast stack and the
  volume Hud, renders it into a 960x720 transparent buffer, and shows only the painted bounds, converted to
  premultiplied ARGB, on the one overlay plane that takes linear buffers. Toasts and the Hud share that surface: with
  both visible it spans their union (848x117 over Home and apps, 848x72 over a game, where no status bar sits above
  the toasts).
- Loading: the launcher opens `libminpocket-ui.so.2` with `dlopen` the first time a toast or a volume change needs
  it, which is always after the second refresh. Boot never maps the library (checked on the device after the speed
  test's six boots). If it does not load, the launcher keeps its own drawing.
- Over games the RetroArch volume panel stays hidden; the Hud on the plane replaces it (the panel's area of the game
  frame holds only game pixels while the Hud shows).
- MP1, Home, a v1 app and a game in RetroArch: the Hud slides in, hides 2 s after the last change, and the plane is
  released afterwards; a toast shows below the status bar (over the game at the top margin) and leaves after its
  duration. Captured plane contents composed over the scanout match the approved milestone 2 and 3 looks.
- Speed test (3 boots to Home, 3 boots into a resumed game) against the build before: Home median 674.5 ms (was
  673.5), boot-to-game 2145 ms (was 2152): no change beyond run-to-run noise.
- Known difference: over a game, a toast wider than about 470 px can overlap the Hud while both show, as the v1
  drawing did.
- Not measured: the one-time cost of the first load (library mapping, engine creation, first render).

## Milestone 5 results, part 1: power dialog, task switcher and Backdrop in the library (2026-12-06)

- `mp_ui_backdrop()`: the source copied once (alpha forced opaque), a two-pass box blur of radius 6 with the end
  pixels repeated (as today), the sharp copy below and the blurred copy fading in on presence. The copies stay a
  second after the last declaration, so an exit fade never draws freed pixels, and the engine wakes once to free
  them. About 4 ms for the copy and blur at 960x720 on the host; not yet measured on the MP1.
- `mp_ui_action_dialog()` and `mp_ui_task_switcher()` as described in COMPONENTS.md; both open a modal layer
  holding the backdrop and a centred panel, so they own focus while open and return it when they close.
- Fix found on the way: floating children of a stack inside a modal layer took zIndex 0 and drew below the layer's
  first child; they now take the layer's.
- Tests: `test-overlay-dialogs` (A and X returned with the dialog open, pending ignoring every button, B closing and
  focus returning to the page; switcher clamping, wraparound, actions per task flag, force only with SELECT held, a
  hidden Accept, B closing; the blur spreading the grid and the copies freed after one long wait) and the `power` and
  `switcher` goldens. Linux gcc (-Dwerror, 39 of 39), clang (-Dwerror) and gcc with ASan and UBSan (37 of 37 each,
  without the SDL smoke tests).

Compared with today's drawing (960x720, same synthetic screen below):
- Same: the backdrop's blur and its look; the power panel's width and place (180-780) and its 24 px padding; the
  title; the pending state hiding the legends; the switcher panel (100-860, 240-478), the cells' size, gaps and
  places, the initials and the selected cell's 3 px frame; legends right-aligned and shown per task.
- Different, for approval:
  1. Message, task name and legend text use the body text size, a little larger than today's 20 px: the power panel
     is 154 px tall (today 150) and its legends extend further left.
  2. Button glyphs are the UI 2 glyphs: a thin circle with a smaller letter, 8 px from the label (today a heavier
     ring nearer the label).
  3. The selected switcher cell is filled with the `selection` colour, a little lighter than today's, and its frame is
     the `focus` colour.
  4. The task name sits about 10 px lower and the cells 5 px lower in the panel.
  5. The blur fades in on the snappy spring (about 200 ms) instead of today's 500 ms linear cross-fade, and fades out
     with the dialog when it closes.
- Owner approved these differences (2026-12-06, "Approved").
- Not yet done: the launcher integration (part 2) and the device trial.

## Milestone 5 results, part 2: the launcher draws the power dialog and the switcher with UI 2 (2026-12-06)

- The launcher keeps its input handling and state (the v1 key maps, L1/R1 moves, SELECT+X); each loop it passes the
  power dialog's or the switcher's state to the system overlay, which declares the action dialog or the task
  switcher over a Backdrop in a second engine and renders it with orientation 270 straight into the launcher's back
  buffer, with that buffer's real age. A library without these symbols leaves the v1 drawing in place.
- The screen below is what is already scanned out (a paused game's last frame, else the front buffer), copied upright
  in 16-row bands; the page below is not painted again first.
- Measured on the MP1 (kernel log, one line per frame for the first two frames of each opening):
  - First trial: first frame 194-296 ms after the dialog opened (capture 97-130 ms, copy and blur in the first step
    52 ms, render 10 ms).
  - The blur now runs one step later and reads memory in order (38-41 ms to 15.5 ms, identical pixels), and the
    capture copies in bands: first frame 53-80 ms after opening.
  - The blur then faded in as a second full-screen image over the first, inside a full-screen layer that also faded;
    blending those into uncached scanout memory read it back and took ~146 ms per frame. The Backdrop now composes
    the cross-fade itself from its cached copies and declares one opaque image, and with a Backdrop only the dialog
    fades: 26-29 ms per frame.
  - Speed test with the trial: Home median 677.0 ms, boot-to-game 2154 ms (before: 674.5 / 2145).
- Difference 5 above changed again on the device: the blur now cross-fades over 500 ms linearly, as today, and on
  closing it disappears at once while the dialog fades out (today the page is repainted at once). Recorded for the
  owner's review.

## Milestone 6 results, part 1: TextField and Keyboard in the library (2026-12-06, overnight run)

- `mp_ui_text_field()` with the Keyboard (PocketKeys) as described in COMPONENTS.md, ported from the v1 keyboard's
  editing rules (`native/sdk/keyboard/keyboard.c`): layouts, the PIN pad, accents on a 400 ms A hold, the
  suggestion cross with the 280 ms double tap, text focus and selection on L2 (300 ms hold), copy/cut/paste, X
  delete repeat (375 ms, then 65 ms), R2 space, L/R layouts, Start to commit, Select help (five pages) and the 300 ms
  password reveal. The panel and the dock keep the v1 geometry (panel at 224,119, 512 wide; keys 63x51 on a 69 px
  step from y 497; dock 716 wide from y 480).
- Input: `MP_UI_ACT_SELECT`, `MP_UI_ACT_L2`, `MP_UI_ACT_R2` and `mp_ui_action_down()`, so holds and releases reach
  the component without host timers; glyphs L2 and R2.
- Tests: `test-keyboard` (typing, the accent hold, suggestions and the double tap, delete repeat timing, layouts, the
  PIN pad, validate keeping the keyboard open, cancel, text focus and word delete, selection with copy, cut and
  paste across openings, help and reveal, rendering every state) and a headless run of the settings example through
  the keyboard. Linux gcc (-Dwerror, 41 of 41), clang (-Dwerror) and gcc with ASan and UBSan (38 of 38 each, without
  the SDL smoke tests). Renders for comparison with the v1 references (private): keyboard lower, upper, numbers,
  symbols, accents, suggestions, selection, help.

Decisions taken in the overnight run (for the owner's review):
1. One field per TextField. v1's keyboard could hold up to eight fields and move between them with Up/Down; a screen
   that needs several fields shows several rows.
2. The clipboard is the engine's (lasts until the engine is destroyed). v1 offered an optional shared clipboard
   callback; none is offered yet.
3. No shortcut remapping. v1 read keyboard settings that could move Space/Delete/Cut/Accept to other buttons; the
   UI 2 keyboard uses the default buttons (A/B still follow the controls policy).
4. "Copied", "Cut" and "Pasted" show under the text for 1.5 s instead of a callback to the app.
5. The keys stay sharp (quieter colours) while the text has focus; v1 blurred them.

Compared with today's PocketKeys (same synthetic screen below):
- Same: the panel's place and width, the accent bar, title and label; the dock's place, size and accent line; the
  keys' size, step, rows and colours; the focused key; the accent picker's place; the suggestion cross; the legends'
  order and labels; the help pages' text.
- Different: key letters sit a few pixels lower (UI 2 centres the line box, v1 the ink); the text box is about 17 px
  lower and the panel a little taller; legends and the help use the UI 2 glyphs (Start and Select pictograms instead
  of "STA"/"SEL"); the help's footer names Left/Right in words; the page under the keyboard is dimmed by the new
  `scrim-light` colour (v1's 30 % dim) without v1's dark band across the bottom 64 px.

## Milestone 6 results, part 2: the keyboard on the MP1 (2026-12-06, overnight run)

- The settings example (with its "Display name" TextField) ran on the MP1 as an installed app, with the library
  built for the device, and was driven with the real buttons through the controls input device. Opening the field
  with A, the four layouts on R1, X delete, R2 space, typing, the accent picker on a held A and choosing an accent,
  B closing the picker, text selection with L2 held and Left, the help on Select, Start saving and B cancelling (the
  saved text came back) all behaved as in the host tests. The saved text stayed through suspending the app (Back on
  the rail returns Home) and resuming it.
- The captured screens look like the host renders over the example's page; the pixel comparison with goldens is part
  of milestone 7.

## Milestone 7 results: the device run (2026-12-06, overnight run)

Goldens for the system overlays were rendered by running the OS's own system-overlay code headless against this
library (a stub display), and the keyboard's by the settings example's `--headless` mode with the same buttons.

- Appearance: the toast, the Hud (over Home and over a game) and the power dialog captured on the MP1 are identical
  to their goldens, pixel for pixel; so are eight keyboard states below the status bar. The task switcher was not
  compared (its icons are the device's app art).
- Game frame: toasts and the Hud use the overlay plane only; the primary plane keeps the game's buffer.
- Volume key to the plane taking the Hud: 30-69 ms, median 38 ms (19 presses; the first, which loads the library,
  39-42 ms). No v1 build was left on the device for a side-by-side.
- Over a game, every plane update costs the game one frame: the launcher and the game both commit to the one CRTC,
  so one of them misses the vblank. Two OS fixes followed:
  - The plane's buffers now have room to spare (64 px steps) and a surface that changes size is shown through a
    smaller crop of them. Before, each of the Hud's 17 size changes per appearance hid the plane with a blocking
    commit and reallocated it, which flickered and cost a frame each time.
  - While a game owns the screen, the system overlay runs with reduced motion: toasts and the Hud appear, change and
    leave in one update each. A Hud now costs a game two frames (show, hide) plus one per volume step, measured
    exactly so on the device; over 30 s with twelve volume presses the game lost 18 frames, against 51 before.
  Battery draw with and without the Hud was the same.
- Budgets: a Hud cycle costs the launcher about 2-3 ms per update. The power dialog does not meet the 8 ms budget:
  its first frame shows about 95 ms after it opens, then each cross-fade frame takes 25-27 ms to render (rotated
  full-screen writes into scanout memory).
- Idle: the launcher's wakeups and CPU at Home are the same before and after the library loads. In the 30 s right
  after closing the power dialog they are higher (about 100 more wakeups); not yet explained.
- Memory: the launcher's Pss grows by 0.7 MB when the library loads and shows the Hud, 1.6 MB after a toast and the
  power dialog.
- OS speed test: unchanged (Home within run-to-run noise; boot to a resumed game the same).

Open for the owner: accept two lost game frames per volume press, or let RetroArch draw the volume panel into its own
frame over games (no extra commits; reverses the answer to question 3); the power dialog's frame cost; the wakeups
after it closes.

## Closing the open items (2026-12-06)

The owner reviewed the overlays on the MP1 during the day. The three open items of milestone 7 were closed as
follows; the first two by changes in the MinPocket OS, outside this library.

- **Game frames lost to the Hud.** The launcher now presents the game's frames itself, in one commit with the
  system overlay, instead of the game and the launcher committing to the CRTC separately. With the Hud shown over a
  game, no frame is late (13 per 30 s before). It costs about 2.4 % of one core, and on battery about 79 mW (3 %),
  which the OS tracks separately. Question 3's answer stands: the system Hud replaces RetroArch's panel.
- **The power dialog's frame cost.** The dialog is drawn once, at full strength, and the display fades the screen
  behind it by plane alpha (30 steps in 500 ms at 60 Hz) instead of the library rendering every cross-fade frame. It
  is on screen 71-106 ms after the power hold is recognised (130-155 ms before). The owner approved the look.
- **The wakeups after the dialog closes.** Measured again (launcher, per 30 s at Home): 222-227 context switches and
  340-360 ms CPU before; 309 / 620 ms in the 30 s after closing; 227-236 / 350-360 ms after that. Per second, the
  extra work is one burst 3-4 s after closing (about 110 switches, 190 ms) on the launcher's main thread. That is the
  Home screen's preview-video offer, whose legend fades in a set delay (3 s here) after Home gets focus back. The
  dialog took focus away, so closing it starts the delay again, as moving the selection does. It is Home's behaviour,
  not the library's or the overlay's, and it is outside phase 4. Otherwise the launcher idles at 5-10 switches per
  second as before.
