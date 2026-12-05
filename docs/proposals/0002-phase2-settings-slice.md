# Proposal 0002: phase 2, a settings screen on UI 2

Status: **approved 2026-12-05; built in 2.0.0-pre.3** (milestones 1-7; the MP1 run is recorded under "Device
results": pixels and idle power meet the exit, navigation power is re-measured in phase 3). Scope: roadmap phase 2 in `docs/DESIGN.md` §12. It follows the pattern of proposal 0001:
the API shape is reviewed before the components are built on it. The headers and `docs/COMPONENTS.md` are now the
reference; "Implementation notes" at the end records where they differ from the sketch below.

## Goal and exit

Build everything a settings screen needs, and nothing more: Page, PageHeader, Rail, List, ListItem, Switch, Slider,
Select, Dialog and a derived LegendBar, with focus scopes and motion (snappy focus, presence on Dialog).

The bar is today's MinPocket Settings: the same look (rail of 12 categories that expands with labels, page title with
icon, rows with value/slider/switch/chevron, choice and info dialogs over a dimmed screen, legends at the bottom
right), the same controller behaviour (hold-to-repeat 400/80 ms, A/B swap from the controls policy, Y Info only when a
description exists) and the same modal ownership.

Exit, measured on the MP1:
- pixel comparison with today's Settings captures (status bar excluded, it stays OS-owned);
- power A/B: idle and navigation at least as good as today;
- per-update CPU at least as good as the phase 1 comparison suggests.

## Order of work

Each milestone ends with tests and goldens, and the ones marked *device* with an MP1 measurement.

1. **Layout engine decision (device). Done 2026-12-05: Clay stays.** The timed Clay vs Yoga test the owner's RFC
   decision placed in phase 1 ran on the MP1 with the same settings tree in both (204-1994 nodes, depth 10-15, deep
   `fit` nesting), Clay 0.14 against Yoga v3.2.2 (newest tag, no CSS Grid), both built with gcc/g++ 12.2 -O2:

   | Median per layout | 204 nodes | 544 | 993 | 1994 |
   |---|---|---|---|---|
   | Clay (every frame is a full layout) | 0.29 ms | 0.78 ms | 1.5 ms | 3.5 ms |
   | Yoga, every node changed | 5.7 ms | 19.5 ms | 40.7 ms | 83.5 ms |
   | Yoga, one text changed | 0.45 ms | 0.87 ms | 1.6 ms | 3.6 ms |
   | Yoga, nothing changed | 0.016 ms | 0.05 ms | 0.09 ms | 0.34 ms |

   Yoga's full layout is 19-27x slower; its dirty tracking only reaches Clay's full-frame cost when a single text
   changes, and skipping layout for an unchanged declaration is something the engine can do with any solver. Yoga
   also costs 725 KB against Clay's 134 KB (stripped shared object, static libstdc++), C++ in the device toolchain,
   and 7x the cold start (process start to first layout: 16 ms against 2.4 ms at 204 nodes). Components are built on
   the internal `mp_layout_*` interface, which keeps the solver replaceable. Owner decision (2026-12-05): Yoga is set
   aside and UI 2 continues on Clay; Yoga is revisited when it ships CSS Grid in a tagged release.
2. **Input, actions, focus and scrolling.** API below. Includes the Scroll container a long list needs.
3. **Motion.** Springs and tweens on paint properties, presence (enter/exit), and `mp_ui_step()` returning the next
   deadline while something animates (33 ms pacing), `MP_UI_IDLE` otherwise.
4. **Layers.** A modal layer above the page with a dimmed backdrop, z-ordered in the render list, owning a focus scope.
5. **Icons and button glyphs.** Pixelarticons (MIT) as 1-bit masks for the rail and titles; an original pixel glyph
   set for the A/B/X/Y/Start/Select legends (today's button glyphs are private and are not reused).
6. **Components.** Each one: recipe on the tokens, public API, docs, example, golden and checks.
7. **Example settings screen and device run.** A public example with synthetic data and the same categories and
   rows, run on the MP1 for the pixel comparison and the power A/B.

## API sketch

Names are not final; the headers are the reference once approved. Everything stays C, token-only, size-first
structs, no Clay or Yoga types.

### Input and actions

```c
typedef enum mp_ui_action {
  MP_UI_ACT_NONE, MP_UI_ACT_UP, MP_UI_ACT_DOWN, MP_UI_ACT_LEFT, MP_UI_ACT_RIGHT,
  MP_UI_ACT_ACCEPT, MP_UI_ACT_BACK, MP_UI_ACT_INFO, MP_UI_ACT_SECONDARY, MP_UI_ACT_MENU,
  MP_UI_ACT_PAGE_PREV, MP_UI_ACT_PAGE_NEXT,
} mp_ui_action;

/* Host loop: feed logical actions (press/release); the engine owns hold-to-repeat
   (policy: delay 400 ms, interval 80 ms by default) and asks for a wakeup through mp_ui_step(). */
int mp_ui_input(mp_ui *ui, mp_ui_action action, bool pressed, uint64_t now_us);

/* Optional helper: Linux evdev button code -> action, with the A/B convention. */
typedef struct mp_ui_controls { uint32_t size; bool confirm_b; uint16_t repeat_delay_ms, repeat_interval_ms; }
    mp_ui_controls;
void mp_ui_set_controls(mp_ui *ui, const mp_ui_controls *controls);
mp_ui_action mp_ui_action_from_evdev(const mp_ui *ui, uint16_t code);
```

Routing: an action goes to the focused element and bubbles to the root until an element that declared it takes it.
Directional actions that nobody takes move focus. Global chords stay with the OS.

### Focus and actions in the declaration

Immediate-mode style: a component returns what happened to it since the last declaration.

```c
/* Style flag: the element can take focus. */
.focus = MP_UI_FOCUSABLE,
/* Declares that the last element handles an action; the label feeds the LegendBar. */
void mp_ui_handles(mp_ui *ui, mp_ui_action action, const char *legend);
/* True once when that action reached the last element. */
bool mp_ui_took(mp_ui *ui, mp_ui_action action);
bool mp_ui_is_focused(const mp_ui *ui);                /* last element */
void mp_ui_focus(mp_ui *ui, mp_ui_id id);              /* programmatic focus */
```

- Roving focus inside lists and rows; directional by geometry between regions (rail and content).
- Focus scopes: an element with `.focus_scope = 1` traps focus; closing it returns focus to the opener.
- Focus scrolls into view.

### Scroll

`MP_UI_SCROLL(ui, key, ...)` is a clipping box with an offset kept in the state store; focus moves inside it scroll it.

### Motion

```c
/* Style: animate paint properties of this element when they change. */
.transition = MP_UI_MOTION_SNAPPY,     /* SNAPPY 0.20/0, SMOOTH 0.30/0, GENTLE 0.45/0, BOUNCY 0.35/0.15 */
/* Presence: element fades/slides in and is kept until its exit ends. */
.presence = MP_UI_PRESENCE_FADE,
```

Only colour, opacity, offset and clip animate. Reduced motion sets every duration to 0.

### Layers

```c
MP_UI_LAYER(ui, "dialog", .z = MP_UI_Z_MODAL, .backdrop = MP_UI_C_OVERLAY) { ... }
```

A modal layer dims what is below it, owns a focus scope, and takes Back.

### Components (L5)

Controlled by default: the screen owns the value; a component returns true when input changed it.

```c
MP_UI_PAGE(ui, "page", .title = "Display", .icon = MP_UI_ICON_MONITOR) { ... }     /* header + scroll body */
MP_UI_RAIL(ui, "rail", &category, items, count);                                  /* collapses to icons */
MP_UI_LIST(ui, "rows") {
  mp_ui_slider_row(ui, "brightness", "Brightness", &brightness, 0, 100, 5, &(mp_ui_row_props){.info = "..."});
  mp_ui_select_row(ui, "refresh", "Refresh rate", &rate, choices, 2, NULL);        /* opens a choice dialog */
  mp_ui_switch_row(ui, "dim", "Dim before screen off", &dim, NULL);
  if (mp_ui_nav_row(ui, "reset", "Reset display settings", NULL)) open_confirm = true;
}
mp_ui_info_dialog(ui, "info", &open, "Brightness", "Changes the screen backlight.");
mp_ui_confirm_dialog(ui, "reset", &open_confirm, "Reset display?", "...", "Reset");
mp_ui_legend_bar(ui);   /* derived from the focused path; nothing to configure */
```

Behaviours (focusable, toggle, range, listbox, dialog, presence) are separate internal state machines, so a third-party
recipe can reuse them; their public API comes with phase 4 or when an app needs it.

## Device presentation in phase 2

UI 2 has no device backend before phase 3 (RGA, planes). For phase 2 the example runs as a normal MinPocket app and
presents its CPU-rendered damage through today's SDK app client (the same path the v1 workspace example uses). This
touches neither the launcher nor the boot path, so the speed test is unaffected. Replacing the real Settings inside
the launcher is a separate, later decision.

## Questions for review

1. Answered: the Clay vs Yoga test ran first (milestone 1); Clay stays, so C++ does not enter the build.
2. (Merged into 1.)
3. Phase 2 runs on the device as an example app through the existing SDK presenter, without touching the launcher's
   Settings?
4. Original button glyphs in the public repo, and Pixelarticons (MIT) vendored for icons?
5. The action/focus shape above: components return what happened (`mp_ui_took`, `bool` from `*_row`), and legends are
   derived from `mp_ui_handles`?

## Implementation notes (2.0.0-pre.3)

Differences from the sketch, found while building and comparing with the Settings captures:

- Focus scopes are modal layers (`.layer = MP_UI_LAYER_MODAL`) instead of a separate `.focus_scope`; focus groups
  (`MP_UI_FOCUS_GROUP`) remember the last focused element. Scrolling is a style (`.scroll = MP_UI_SCROLL_Y`) on any
  column rather than an `MP_UI_SCROLL` block.
- `MP_UI_PAGE` takes the element Back returns to; `mp_ui_rail()` is a function, not a block, and takes the element
  Accept focuses. `mp_ui_id_child()` was added so a screen can name an element declared later.
- The legend bar takes props: v1 Settings divides a 560 px width into equal slots, while app screens size items to
  their text, so both layouts exist (`MP_UI_LEGEND_SLOTS`, `MP_UI_LEGEND_COMPACT`).
- `MP_UI_PX(n)` lengths exist for measured or animated sizes (rail width, slider parts).
- Engine fixes: a single-line ellipsis text can now shrink below its width (it clips horizontally for Clay), a
  vertical scroller clips only vertically so rows still fit the width, and "focus within" is answered from the
  previous declaration pass when the focused element is declared later in the tree (a dialog inside its row).

Headless comparison of `mp-ui-settings` with the captures (960x720, status bar y < 52 excluded, pixels whose
channels differ by more than 24):

| Capture | Different pixels | Main cause |
|---|---|---|
| Rail open on Display | 5.6 % | Pixelarticons are drawn at 24 px; the private v1 icons are 28 px |
| Display page focused | 3.6 % | icons, and v1's fractional text sizes moving rows by 1-3 px |
| Choice dialog | 0.5 % | text placement |
| Info dialog | 2.6 % | v1 draws body text at a larger fractional size, so its panel is wider |

Legend glyphs, legend text and the slot positions match v1 to the pixel; row, header, dialog and switch geometry
match within the 1-3 px that v1's fractional text sizes move them.

## Device results (MP1, 2026-12-05)

The example screen ran as an app on the MP1 through the v1 SDK app client (shared-memory surface, double-buffered
presents of the changed area), driven by injected button events, and was captured from the display scanout.

- **Pixels:** below the status bar the device captures are identical to the headless renders (0 differing pixels in
  all four screens), so the table above is also the device comparison.
- **Power A/B** against a v1 SDK app with a similar screen (rail and rows, fewer categories), each measured twice from
  `/proc` (CPU in 10 ms ticks), with the charger connected, so battery draw itself was not measured:

| | UI 2 | v1 |
|---|---|---|
| Idle 60 s: app CPU | 50 ms | 40-50 ms |
| Idle 60 s: app wakeups | ~240 | ~240 |
| Idle 60 s: system busy | 0.64 % | 0.63-0.65 % |
| Navigation 20 s (Down/Up every 0.5 s): app CPU | 520-530 ms | 720-730 ms |
| Navigation 20 s: compositor CPU | 4970-4980 ms | 3900-3910 ms |
| Navigation 20 s: system busy | 7.8-7.9 % | 6.7-6.8 % |
| Presents for 160 button events | 270 | 160 |

Battery draw, measured later the same day on battery (charger disconnected; mean power from the fuel gauge's voltage
and current, cross-checked with its coulomb counter; 120 s windows, 2 UI 2 and 3 v1 rounds, foreground app checked
around every window):

| | UI 2 | v1 |
|---|---|---|
| Idle | 1921-1934 mW | 1917-1923 mW |
| Navigation | 2343-2344 mW | 2262-2268 mW |

Idle is equal (the ~4 wakeups/s are the v1 client's own polling); navigation draws about 3.4 % more power. Per update, UI 2 uses about 28 % less CPU in the
app. In navigation the system as a whole costs about 16 % more: the springs (focus colour, rail width) present
intermediate frames, and on the v1 app path each present costs the compositor about 20 ms of CPU. The navigation exit
criterion is therefore not met on this path. Decision (2026-12-05): no present capping or reduced-motion workaround;
navigation power is measured again once phase 3's layer path presents, where a present is a cheap blit.
