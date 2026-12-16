# MinPocket UI 2: design

Status: **2.0.0-pre.2**. This document describes the target architecture. The foundations exist (tokens, recipes,
engine, primitives, damage, headless goldens; API in [proposal 0001](proposals/0001-pre2-foundations-api.md)); other
sections describe planned behaviour unless they say otherwise.

MinPocket UI is a native C UI framework for handheld game devices and their apps. Think of it as Tailwind CSS
(tokens and utility-style props), shadcn/ui (styled, copyable recipes) and Radix (headless behaviours), rebuilt as a C
library with a pixel-art renderer, gamepad focus and a power-aware retained engine.

## 0. Goals, non-goals and constraints

**Goals**

- Developers (system screens, first-party apps and third parties) write screens by composing components in flex and
  grid layouts, with style from tokens. No pixel coordinates in screens or apps.
- One component tree, written either in C or in theme markup.
- Gamepad focus, input actions and button legends belong to the framework, not to each screen.
- Smooth 30 fps with many animations, and near-zero work when nothing changes. Power use is a design goal and is
  measured.
- A stable 2.0 API once the pre-release ends.

**Non-goals**

- No CSS cascade or selectors.
- No vector-animation runtimes (Rive, Lottie).
- No general text shaping (RTL or complex scripts). UTF-8 with a CJK bitmap fallback is enough.
- No GPU-only design: the CPU and 2D-blitter paths stay first-class.

**Constraints**

- The native pixel/text renderer is the drawing backend. GPU and 2D blitters are accelerators behind it.
- Pixel-art look: Monogram bitmap font, integer geometry, integer scale factors.
- Hosts can defer loading the library until after their first frames, so boot paths never wait for it.

## 1. Layer model

```
 L7  Screens / apps        (content, state, actions only)
 L6  Blocks / templates    Page, MasterDetail, SettingsList, FormPage, TileGrid
 L5  Styled components     Button, ListItem, Switch, Slider, Select, Dialog, Toast, Card, Tabs ...  ("shadcn")
 L4  Headless behaviours   focusable, pressable, toggle, range, listbox, roving focus, dialog/presence ("Radix")
 L3  Layout primitives     Box, Row, Col, Stack, Grid, Scroll, Spacer, Text, Image, Canvas, Layer
 L2  Style system          tokens -> style props -> variants -> state styles ("Tailwind")
 L1  Engine                tree + ids + state store, layout, render list, damage, layers, compositor,
                           frame scheduler, motion clock, input router
 L0  Backends              CPU pixel renderer, 2D blitter, GLES, display planes; SDL2 and headless for development
```

Rules:

- Each layer uses only the layers below it.
- A screen (L7) never calls L0 or L1 directly. The one exception is `Canvas`, a sanctioned slot for custom painting
  inside a flex box (for example a controller diagram).
- L5 components are built from L3 and L4 parts plus tokens. Third parties get exactly the same components as the
  system.
- Only things used in two or more places become components.

## 2. Style system (L2)

### 2.1 Tokens

The tokens are one set of resolved values, `mp_ui_theme`. The default tokens are written in
`themes/default/tokens.json` and match the MinPocket Default look: the
[Tokyo Night Storm](https://github.com/tokyo-night/tokyo-night-vscode-theme) palette, Monogram text and square corners.

*As built (2.1.0):* the build compiles `tokens.json` into the library (`tools/gen-tokens.py` writes
`default-tokens.h`), and `mp_ui_theme_default()` returns it. There is no token file to load at run time:
`mp_ui_theme_load()` is reserved for one and fails with `ENOSYS`, and a host cannot build an `mp_ui_theme` of its own,
so every engine uses the default tokens. What a host can change at run time is the text face and the icons (§9,
`glyphs.h`) and, through markup (§8), the layout and colours of the screens it declares that way, such as the OS
Home. A loadable token file (its format, a compiler and checks) needs its own proposal before it is built.

Colours have two layers, as in Tailwind: a **palette** of named hues, and **roles** that point at palette entries.
Components only ever use roles, so a theme can recolour everything by changing the palette or the role mapping.

| Group | Tokens |
|---|---|
| palette (default: Storm) | `background #24283b`, `recess #1f2335`, `deep #1b1e2e`, `shadow #414868`, `edge #565f89`, `foreground #c0caf5`, `muted #a9b1d6`, `blue #7aa2f7`, `cyan #7dcfff`, `mint #73daca`, `green #9ece6a`, `lavender #bb9af7`, `coral #f7768e`, `amber #e0af68`, `orange #ff9e64` |
| color (roles, not hues) | `bg`, `surface`, `surface-2`, `overlay`, `border`, `border-strong`, `fg`, `fg-muted`, `fg-subtle`, `accent`, `accent-fg`, `focus`, `focus-bg`, `focus-fg`, `selection`, `info`, `danger`, `warning`, `success` |
| space (px, integer) | `0 1 1.5 2 2.5 3 4 5 6 8 10 12 16` on a 4 px scale (3 = 12 px, 1.5 = 6 px) |
| radius | `none sm md lg full`; all 0 in the default theme (square corners) |
| type | `xs sm md lg xl 2xl` = Monogram at ×2 ×3 ×4 ×5 ×6 ×8 of its 12 px cell |
| border | `0 1 2 3` widths (focus uses 3) |
| elevation | `0 1 2`: backdrop dim level and outline; no soft shadows |
| motion | durations `instant fast base slow page`, springs `snappy smooth gentle bouncy`, easings `linear out in_out step(n)`, `stagger` |
| size | `icon-sm/md/lg` (30/42/54), `row-sm/md/lg` (52/56/72), `rail` 60, `rail-expanded` 288, `header` 48, `page-top` 80, `inset` 32, `legend` 24 |
| breakpoints | container widths `sm md lg` (see 3.3) |

The engine enforces pixel rules: every resolved length is an integer, radii and borders are integers, font sizes snap
to allowed multiples, and motion values snap to whole pixels at paint time.

### 2.2 Style props

Every L3 node accepts the same small set of props. Values are tokens or fractions; raw pixels are allowed only in
`Canvas` and in tokens.

```
layout   dir row|col, gap, wrap, align (start|center|end|stretch), justify (start|center|end|between|around)
size     w/h: fit | grow(n) | fixed(token) | pct(n) | min/max
spacing  p, px, py, pt, pr, pb, pl   (tokens)
look     bg, fg, border, border_color, radius, opacity, elevation
text     type, weight, lines, overflow (clip|ellipsis|marquee), align
scroll   clip, scroll (x|y), snap (start|center), fit_rows
layer    layer (cache boundary), z (named layer, see 6.4)
```

### 2.3 Recipes: variants and states

A component's look is a **recipe**: a base style, variant axes and state overlays. The library defines recipes; a
theme may override a recipe's token values but not its structure.

```c
/* sketch; names are not final */
static const mp_ui_recipe button = {
  .base     = { .px = MP_UI_SP_4, .py = MP_UI_SP_2, .radius = MP_UI_R_MD, .type = MP_UI_T_MD },
  .variants = { [MP_UI_V_PRIMARY] = { .bg = MP_UI_C_ACCENT, .fg = MP_UI_C_ACCENT_FG },
                [MP_UI_V_GHOST]   = { .bg = MP_UI_C_NONE,   .fg = MP_UI_C_FG } },
  .sizes    = { [MP_UI_S_SM] = { .py = MP_UI_SP_1 }, [MP_UI_S_LG] = { .py = MP_UI_SP_3 } },
  .states   = { .focused  = { .border = 2, .border_color = MP_UI_C_FOCUS },
                .disabled = { .opacity = 128 },
                .pressed  = { .bg = MP_UI_C_SURFACE_2 } },
};
```

State styles change *paint* properties by default (colour, border, opacity, offset), so they never trigger relayout.
When a state does change geometry (for example a focus "grow"), it is a render-time transform with FLIP, not a
relayout (see 7).

## 3. Layout (L3)

### 3.1 Primitives

| Primitive | Implementation | Notes |
|---|---|---|
| `Box` / `Row` / `Col` | flex element: direction, padding, gap, sizing, alignment | the flexbox |
| `Stack` | children placed over the parent at the same box | layered content (art + gradient + text) |
| `Grid` | built by the library: a column of rows of fixed-fraction cells | `cols`, `gap`, `span`, `auto_rows (fit\|fixed)`, `flow (row\|dense)` |
| `Scroll` | clip plus child offset, windowing (only visible children are declared), own scrollbar | `snap`, `follow_focus`, `fit_rows` |
| `Spacer` | grow(1) element | |
| `Text` | text element with wrap, ellipsis and marquee | measure cache keyed by (content hash, type, width) |
| `Image` | image with `fit cover\|contain\|stretch`, async decode, placeholder | |
| `Canvas` | custom render command with a painter callback | escape hatch, sized by flex |
| `Layer` | any node with `layer=1` | cache boundary (see 6.3) |

**Layout engine.** Flex layout is solved by [Clay](https://github.com/nicbarker/clay) 0.14, vendored under
`vendor/clay/` and used as a *private* solver behind an internal `mp_layout_*` interface. No Clay type appears in the
public API or ABI, so the solver can be replaced (for example by Yoga) without breaking applications. The library owns
grid and wrap as a deterministic pre-pass that turns tracks and spans into fixed-size children, and its own text-measure
cache with a two-pass min/max-content measure, so a frame needs a single layout pass.

### 3.2 Example (C authoring, sketch)

```c
void display_page(mp_ui *ui, const display_model *m) {
  MP_UI_PAGE(ui, .title = "Display") {                   /* L6 block: header + scroll body + legend */
    MP_UI_LIST(ui, .key = "display") {                    /* L5: Scroll + roving focus */
      mp_ui_list_item(ui, &(mp_ui_list_item_cfg){ .key = "brightness", .label = "Brightness",
          .trailing = MP_UI_SLIDER(.value = m->brightness, .min = 0, .max = 100, .on_change = set_brightness) });
      mp_ui_list_item(ui, &(mp_ui_list_item_cfg){ .key = "hz", .label = "Refresh rate",
          .trailing = MP_UI_SELECT(.value = m->hz_index, .options = hz_options, .on_change = set_hz) });
      mp_ui_list_item(ui, &(mp_ui_list_item_cfg){ .key = "dim", .label = "Dim before screen off",
          .trailing = MP_UI_SWITCH(.checked = m->dim, .on_change = set_dim) });
    }
  }
}
```

There are no coordinates. The legend bar ("Y Info, A Change, B Back") is generated from the focused item's actions
(see 5).

### 3.3 Adaptivity

- **Container sizes, not screen sizes.** `Grid` columns and `MasterDetail` collapse use the container's width
  breakpoints (`sm`, `md`, `lg`). The same UI works on a 4:3 handheld panel, in portrait, on HDMI output at an integer
  scale, and inside a dialog.
- **Integer UI scale factor.** A global scale (for example 1 on the panel, 2 on 1080p) multiplies every token, so pixel
  art stays crisp.

## 4. Component model

- **Immediate-mode declaration, retained engine.** Screens are plain C functions that declare the tree (like Clay or
  Dear ImGui), which keeps code simple. The engine keeps the results: IDs, state, layout, render list and layers.
- **IDs** are a hash of (parent ID, `key`). Lists must give keys. IDs carry focus, state, motion and damage across
  frames.
- **State.** Components are *controlled* by default: the screen passes the value and gets `on_change`. Purely visual
  internal state (scroll offset, pressed, open/closed, marquee phase, motion values) lives in the engine's state store,
  keyed by ID: a fixed arena with no per-frame allocation, evicted when an ID is unseen and settled.
- **When to declare.** The declare function runs only when the screen is invalidated: its model changed
  (`mp_ui_invalidate(screen)`), input changed focus or state, the theme or locale changed, or the container size
  changed. Animations do not re-declare (see 6 and 7).
- **Slots and composition.** Components take children through block macros (`MP_UI_PAGE(...) { ... }`) and typed slot
  configs (`.leading`, `.trailing`, `.footer`). Higher components are compositions:
  - `ListItem` = Row(Leading, Col(Label, Sublabel), Spacer, Trailing)
  - `Dialog` = Layer(z=modal, Card(Col(Header, Body, Actions)))
- **Headless behaviours (L4)** are reusable state machines with no look: `focusable`, `pressable`, `toggle`, `range`
  (slider/stepper), `listbox` (single or multi select, roving focus), `disclosure`, `dialog` (focus trap, dismiss,
  return focus), `presence` (enter/exit), `typeahead`. Styled components bind a recipe to a behaviour; third parties can
  bind their own recipe to the same behaviour.

### 4.1 Component set for 2.0 (starting list)

- **Primitives:** Box, Row, Col, Stack, Grid, Scroll, Spacer, Text, Image, Canvas, Icon.
- **Inputs:** Button, IconButton, Switch, Checkbox, Radio/RadioGroup, Slider, Stepper, Select (inline value + listbox
  sheet), TextField (opens the on-screen keyboard), Progress, Spinner.
- **Data display:** ListItem, List, Card, Tile, Badge, Tabs/Segmented, KeyValueRow, EmptyState, Skeleton, Notice,
  Marquee text.
- **Overlays:** Dialog (sm, md, lg; alert/confirm), Sheet (bottom, side), Menu, Toast/ToastStack, Hud (volume,
  brightness), Keyboard.
- **Navigation:** Rail/NavList, PageHeader, LegendBar (derived), Breadcrumb, TaskSwitcher.
- **Blocks:** Page, MasterDetail, SettingsList, FormPage, TileGrid, Carousel/Shelf, Picker (file/folder).

## 5. Focus, input and actions

- **Focus tree.** Focusable nodes form a tree. Navigation is roving inside containers (lists, grids, rows) and
  directional between sibling regions (rail ↔ content) by geometry when no explicit link exists. Wrap and edge rules are
  container props; focus always scrolls into view; key-repeat timing comes from the controls policy.
- **Focus scopes.** A Dialog, Sheet, Menu or Keyboard traps focus. On close, focus returns to the element that opened
  it. Scopes stack, and the stack is how modal ownership is expressed.
- **Actions, not key codes.** Components declare actions such as `{ACCEPT, "Change"}`, `{INFO, "Info"}` or
  `{SECONDARY, "Rename"}`. The input router maps buttons to semantic actions (A/B swap is handled here, once), then
  bubbles them from the focused node to the root until one handles them.
- **The legend bar is derived** from the handled actions on the focused path, so legends can never disagree with
  behaviour.
- **Global chords** belong to the system session and can never be captured by apps.

## 6. Rendering pipeline and power

### 6.1 Pipeline

```
 invalidated? ─► declare tree ─► layout ─► render list ─► diff vs previous (by id) ─► damage rects
                        (only when dirty)                                                   │
 motion clock ─► paint props on retained nodes/layers (offset, opacity, clip, colour) ──────┤
                                                                                            ▼
                      layers: re-raster only dirty layers ─► compose damaged region ─► page flip / plane commit
```

### 6.2 Damage

- Keep the previous render list keyed by ID (plus a sub-index).
- A changed, added or removed command damages its old ∪ new box. Text compares by content hash.
- Merge damage into at most 16 rects; above about 50% of the screen, repaint everything.
- Every back buffer has an age; repaint the union of damage since that buffer was last presented.
- Debug mode flashes damage rects and can force a verification full repaint.

### 6.3 Layers (repaint boundaries)

- `layer=1` renders a subtree into a cached offscreen buffer, re-rasterised only when the subtree is damaged.
- Its position, opacity and clip are compositor properties, so moving, fading or scrolling a layer is a blit.
- Candidates: carousel strips, background art, rails, the status bar, dialogs, toasts, the HUD, the focus highlight.
- A memory budget with LRU eviction; a layer is cached only after it has been stable for a few frames.

### 6.4 Z layers and process model

- Named z layers: `base`, `raised`, `modal`, `toast`, `system-hud`.
- Apps render `base` to `modal` in their own process. The system session owns `toast` and `system-hud` and composes
  them over apps and games, using the same components and tokens.
- Over games, the system HUD can use its own display plane so the game frame is never touched.

### 6.5 Composition backends

On devices with a 2D blitter (for example the Rockchip RGA), the blitter does every operation it supports: fills,
copies of cached layers, rotation to a portrait-mounted panel, alpha blending, image scaling and format conversion. The
CPU rasterises text and glyph runs and does small fills below the blitter's job setup cost. The GPU is used only where
the blitter cannot do the job (many transformed layers at once, shader effects) or where measurement shows it is
cheaper. Blitter jobs are batched per frame (one per layer or rect, never per glyph). Display overlay planes carry
system surfaces where available.

The engine picks the path per frame from measured cost tables and reports the choice in the perf HUD and logs. On the
desktop, the SDL2 backend presents frames; the headless backend writes images for tests.

**2.8.0, the standard path on MinPocket (proposal 0014):** images are composed by the host's GPU and everything else
is painted by the CPU. A host that composes images calls `mp_ui_set_external()` with pictures, images and levels; the
engine then lists every image (and the plain fills it lands on) per level with `mp_ui_level_pictures()`, and paints
each level's UI with `mp_ui_render_level()` into a transparent buffer of its own, damage only. The host draws, level
by level, the pictures and then the UI, turns the frame for the panel and presents it. A new level starts only where a
picture would cover UI drawn before it, so the composed frame is exactly the software render (the goldens check this
for every component). A component keeps a small, rarely changing image on the CPU with `mp_ui_set_placement()`.
Hosts without a GPU leave composition off and get the same frame from the CPU.

### 6.6 Frame scheduler

- **Idle:** block in `poll()` with no timeout cap; wake only on input, timers the screen asked for (for example a clock
  minute), IPC or flip events.
- **Animating:** deadline pacing at 33.3 ms (every second vblank at 60 Hz), with rendering started at the deadline minus
  the measured render time. A screen may request 60 fps only while its active motion is on the cheap path.
- **Settling:** present the last frame, then go idle.
- Missed deadlines are counted and reported.

### 6.7 Budgets (to confirm by measurement)

| Item | Target |
|---|---|
| Idle wakeups, nothing animating | ≤ 1 per minute (clock) + input |
| Declare + layout of a full screen | ≤ 3 ms, one layout pass |
| Animating frame, cached-layer path | ≤ 8 ms CPU at 30 fps |
| Animating frame, images composed by the host (2.8.0) | ≤ 10 ms CPU p90 and ≤ 8 ms GPU, no frame missing 33.3 ms |
| Full repaint worst case | ≤ 25 ms |
| Layer memory | ≤ 16 MB |

## 7. Motion

- **Implicit transitions on paint props.** A component states a target and a token; the engine animates from the
  current value *and velocity*, so retargeting while a direction is held stays smooth.
- **Closed-form damped springs** are the default, authored as (duration, bounce). Presets: `snappy` 0.20/0 (focus),
  `smooth` 0.30/0 (panels, layout), `gentle` 0.45/0 (pages), `bouncy` 0.35/0.15 (confirmation only).
- **Tweens** with `linear`, `out`, `in_out` and `step(n)` for fades and fixed-time sequences. `step(n)` gives
  pixel-art-friendly idle loops at 4–8 updates per second.
- **Durations:** instant 0, fast 100 ms, base 167 ms, slow 267 ms, page 333 ms (3, 5, 8 and 10 frames at 30 fps).
- **Presence.** Exiting nodes are kept until their exit motion ends.
- **FLIP layout animation.** A box change on a node with `animate_layout` becomes a render-time offset that springs to
  0, with no second layout. `shared_id` moves an element between containers (a focus highlight, a tile opening into a
  page).
- **Choreography:** delay and stagger (first, last or centre; 33 ms per item, at most 8 items), and simple sequences.
  No timeline engine.
- **Cheap properties only:** offset, opacity (blend or ordered dither), clip/reveal, colour. Size changes become
  clip-reveals of content laid out once at its final size. No animated text reflow, non-integer scale, rotation or
  blur.
- **Settle** at 0.5 px and small velocity, then snap. Reduced-motion and battery-saver settings are applied here.
- **Illustrative motion** uses indexed sprite sheets on the same clock.

## 8. Markup: one tree for themes and C

- Theme scene files (`.mpl`, [MARKUP.md](MARKUP.md)) use their own node types, each declared through the C API:
  `column`, `row`, `overlay`, `text`, `image`, `icon`, `collection`, `shelf`, `carousel`, and slots (`component`,
  `setting`, ...) in which the host declares a UI 2 component. They are compiled offline to `MPSCENE1`, so there is no
  JSON parsing at run time.
- Screens bind to the host's models (for example Home's games and apps). Themes can restructure layout (L3/L6) and
  colour each node with a token role or a literal (`#rrggbb`), or with roles from a colour table the host supplies;
  they cannot change the tokens themselves (§2.1), behaviour (L4) or actions.
- The compiler (`tools/mp-ui-markup.py`) rejects unknown props, missing assets and targets, unreachable focus and
  documents over its size limits ([MARKUP.md](MARKUP.md), "Rejections"). It does not check pixel rules; the
  components keep to them.
- The C API and the markup compile to the same internal node records, so there is one interpreter.

## 9. Text, assets and i18n

- UTF-8 with a font chain: the host's text face if one is set (2.1.0, `glyphs.h`), then Monogram; a CJK bitmap
  fallback is still to come. The tray keeps Monogram.
- Measurements are cached. Wrap, ellipsis and marquee are text props.
- Strings in system screens go through a string table; nothing is hard-coded in components.
- Images decode asynchronously into a size-capped cache, with a skeleton or placeholder until ready.

## 10. Tooling

- **Viewer (playground):** renders any component or screen with live token and theme reload, a state knob panel and a
  gamepad or keyboard, using the SDL2 backend.
- **Inspector overlay** (development builds): box outlines, padding and gap, focus path, element IDs, damage flashes,
  layer boundaries, per-frame timings.
- **Golden tests:** a headless renderer draws every component and story and pixel-diffs against approved images. The
  repository holds synthetic fixtures only.
- **Scripted input tests** for focus, actions and modals.
- **Perf HUD and logs:** layout time, damaged pixels, commands replayed, compose path, missed deadlines; power A/B
  scenarios (idle, carousel scroll, clock only).
- **Docs:** one page per component (API, recipe, actions, example) and an app template.

## 11. Packaging, versioning and compatibility

| Item | Decision |
|---|---|
| Licence | LGPL-2.1-only |
| Library | `libminpocket-ui.so.2`, version `2.0.0-pre.N`, symbol version map |
| Headers | `<minpocket/ui/...>`, prefix `mp_ui_` (internal `mp_ui__`) |
| Build | Meson; SDL2 desktop backend and headless backend for development and tests |
| Contributions | Developer Certificate of Origin sign-off |
| Ships with | default tokens, the Monogram font (CC0) and this document; no icon set yet |
| CI | Linux x86_64 build and tests, aarch64 cross build, headless goldens, ABI check, source audit |

**Update model.** The library is an OS-independent runtime that the system can update on its own. A system path such
as `/usr/lib/libminpocket-ui.so.2` points at the current runtime, switched atomically with a trial and a fallback.
Apps link the SONAME only, never a specific version. They use `mp_ui_has()` feature checks, or an optional minimum
version (a floor, never a pin).

**Compatibility.** Breaking changes are allowed during `2.0.0-pre.N`. From 2.0.0 final:

- the SONAME stays `.so.2`, and existing exported symbols, structures and token or scene fields keep their meaning;
- new functions go into a new symbol version node;
- public configuration structs have zero-value defaults and only gain appended fields;
- replacing something adds a new symbol or field and a deprecation note while the old one keeps working;
- scene-format additions raise the required library release, recorded in the release notes.

## 12. Roadmap

1. **Foundations:** tokens and recipes; Box, Row, Col, Stack, Text, Image; IDs and state store; damage diff; frame
   scheduler with uncapped idle; perf HUD; headless golden renderer. Exit: component goldens pass, idle wakeups
   measured. *Done in 2.0.0-pre.2 (the perf HUD is `mp_ui_set_perf_hud()`). Measured on the MP1 (RK3566, 960x720, software
   render, `mp-ui-bench`): a 50-element settings page steps in ~0.12-0.18 ms, repaints a changed value in ~0.01 ms
   and a focus move in ~0.14 ms; the first full 960x720 paint takes ~9 ms; idle for 30 s costs 1 wakeup and 0.16 ms
   of CPU.*
2. **Vertical slice: a settings screen.** Page, PageHeader, Rail, List, ListItem, Switch, Slider, Select, Dialog,
   derived LegendBar, focus scopes, motion (snappy focus, presence on Dialog). *The timed device comparison of Clay
   and Yoga ran first (2026-12-05): Yoga v3.2.2 was 19-27x slower per full layout and 5x larger, so Clay stays behind
   the solver interface (proposal 0002). Owner decision: revisit Yoga when it ships CSS Grid in a tagged release. The components, input, focus, motion,
layers and icons are in 2.0.0-pre.3 with the `mp-ui-settings` example. On the MP1 the screen matches its headless
renders to the pixel and idles like v1; navigation costs about 16 % more system CPU on the v1 app path because
animation frames are presented (proposal 0002, "Device results").*
3. **Layers and composition:** layer cache, 2D-blitter blit/rotate path, overlay plane for system HUD and toasts. *Proposal
   0003 (approved 2026-12-05). Done: portrait in-place rendering and damage-aware presents (MinPocket SDK 1.14.0), a
   layer cache that stays off by default because painting measured cheaper, NEON blending, and a general overlay plane
   in the launcher; on the MP1 navigation costs 8 % less power than v1 with pixel-identical output.*
4. **Overlays:** Toast/ToastStack, Hud, power dialog, task switcher, keyboard. *Proposal 0004 (approved 2026-12-05).
   All five are components; the launcher draws toasts, the Hud, the power dialog and the switcher with them, and on
   the MP1 they match their headless goldens to the pixel. Done 2026-12-06: reviewed on the MP1, open items closed (proposal 0004).*
5. **Apps:** file manager, scraper, transfers, input tester (Canvas), gallery, picker. *Proposal 0005. Done 2026-12-07:
   every first-party app runs on UI 2.*
6. **Home screen in markup:** shelves and carousel with layers and FLIP focus. *Proposal 0006. Done 2026-12-08: the
   OS Home is a markup screen.*
7. **2.0.0:** remove the previous UI library from the system, finish docs and the app template, tag `2.0.0`.
   *Proposal 0007. Done 2026-12-09: tagged `v2.0.0`.*
8. **2.1.0: font and icon styles.** Host text faces and icon sources, so the OS's Typeface and Icons settings and
   theme fonts reach every UI 2 screen and app (proposal 0008). *Done 2026-12-09: tagged `v2.1.0`.*

Each phase is tested on hardware (goldens, timing, power A/B) before the next one starts.
