# Proposal 0006: phase 6, Home

Status: **done 2026-12-08** (approved 2026-12-07, owner: "Approved proposal 0006"; results per milestone below). Scope: roadmap phase 6 in `docs/DESIGN.md` §12
("Home screen in markup: shelves and carousel with layers and FLIP focus"), with the design in §7 (motion, FLIP), §8
(markup) and §6 (layers). Like 0001-0005, the API shape and the order of work are reviewed before anything is built.

## Where Home is today

Home is the MinPocket launcher's main screen and the one screen on the boot path. It has three ways to reach the
display, all in the OS (not in this library):

| Path | When | How |
|---|---|---|
| Startup snapshot | first frame at boot | a stored 960x720 frame of the last Home (LZ4, in a reserved slot) copied to the screen; re-rendered offline ~1.5 s after the selection settles and at shutdown |
| Native fallback | until the SDK scene is ready (after the second display refresh) | hand-written C painters over a compiled default layout, with the v1 motion helpers |
| Live theme scene | normally | the v1 SDK's scene interpreter (Clay inside it): the theme's compiled `layout.mpl` (`MPSCENE1`) binds semantic models (selected game, shelves, navigation) to node types `overlay`, `row`, `column`, `panel`, `image`, `icon`, `text`, `spacer`, `collection`, `shelf`, `carousel`, `preload`; drawn by the GPU compositor, with the preview video sampled from NV12 buffers |

What the default theme shows: full-screen background art with a curved mask and fades, the preview video, a 60 px
navigation rail that opens into a 288 px drawer, the selected game's title, metadata and description, and two shelves
(games, consoles) of 224x160 cards that grow to 108 % with a 3 px accent border on focus, captions that fade on the
unfocused cards, an R2 play/stop legend, and an M-hold shortcut legend placed by hand. Four themes ship
(0-3); users pick one in Settings > Appearance. Shelves scroll at 220 ms; the launcher presents at 30 fps.

Constraints that phase 6 must keep (owner rules): Home in front in under 750 ms (today ~675-680 ms), nothing new
before the second display refresh, the startup snapshot, the approved look of every theme, controller behaviour
(D-pad, repeat 400/80 ms, R2 preview, shortcut keys), battery use while idle and while the video plays.

## Goal and exit

Home is declared with UI 2: the theme scenes become UI 2 markup that compiles to the same node records as the C API
(DESIGN §8), the shelf/carousel/rail become UI 2 components that apps can use too, and the v1 scene interpreter is no
longer needed by Home. Exit, measured on the MP1:
- every shipped theme's Home matches its v1 device capture, or each difference is listed and approved;
- carousel and shelf scrolling at 30 fps with no missed frames, CPU per frame within the §6.7 budget, and the preview
  video at its own rate with no extra copies;
- idle and video-playing power not worse than v1 (A/B on battery);
- the speed test unchanged within noise (Home < 750 ms; the snapshot path untouched);
- the offline snapshot rendered by the same UI 2 tree, pixel-identical to the live first frame.

## The main open question: who draws Home

Live Home today is composited by the GPU (background art, cards and the NV12 video as textures). UI 2 renders in
software with NEON blending and a layer cache, which measured cheaper than the GPU for app screens, but Home is the
heaviest screen: a full-screen picture, eight to ten large cards moving every frame and a video under them.
Three ways:

1. **UI 2 software rendering for everything but the video**, the video kept on its own hardware plane or GPU texture
   under a transparent UI 2 layer. Simplest model; needs a measurement that full-screen scrolling fits 33 ms.
2. **UI 2 lays out and the GPU compositor draws** (a UI 2 render backend that emits textured quads for images and the
   layer cache). Keeps today's frame costs; a new backend to maintain.
3. **Hybrid**: UI 2 layers (cached) for text, rail and legends; the GPU composes those layers with the art and the
   video. Closest to DESIGN §6 (layers), most moving parts.

Proposed: decide by measurement in milestone 1 (a prototype of the default Home scene in UI 2, timed on the MP1 in
options 1 and 3), then the owner picks.

## Order of work

Each milestone ends with tests and goldens, and the ones marked *device* with an MP1 measurement.

1. **Reference captures and the draw-path prototype** (device): v1 captures of every theme (Home, drawer open,
   preview playing, empty library); the default theme declared in C with UI 2 and timed while scrolling in the draw
   paths above. Owner chooses the path.
2. **Components:** Shelf/Carousel (horizontal virtualised collection with focus growth via FLIP, `focus-start`
   scrolling, caption fades), Rail with an expanding drawer, background art with masks and fades, a Preload hint, and
   a ShortcutLegend for the M-hold legend. Goldens and a scroll benchmark.
3. **Markup:** the scene format as UI 2 markup (same node types and props as the C API), a compiler that reads today's
   theme JSON so the four shipped themes and user themes keep working, and the rejection rules (unknown props, missing
   tokens, unreachable focus). Goldens of each shipped theme against the reference captures.
4. **Home in the launcher on UI 2** (OS, device), after the second refresh as today; the native fallback and the
   snapshot copy stay. Speed test, pixels, frame timing, power A/B.
5. **Snapshot renderer** (`minpocket-library refresh`) on the same UI 2 tree; pixel identity with the live frame.
6. **Detail and Library pages** (open items in the OS inventory): the game detail page as a scene screen; the legacy
   Library page moved or removed after a reachability check.

## API sketch

```c
/* A horizontal collection of cards; the focused card grows (FLIP, no relayout) and the row scrolls to keep it at the
 * start. card(ui, index, user) declares one card; only the visible ones and the preload window are declared. */
bool mp_ui_shelf(mp_ui *ui, const char *key, unsigned count, unsigned *focused, mp_ui_shelf_card_fn card,
                 void *user, const mp_ui_shelf_props *props); /* item size, spacing, focus percent, border, scroll */
void mp_ui_rail(...);            /* exists (settings); gains the expanding drawer with labels and a wordmark */
void mp_ui_backdrop_art(mp_ui *ui, const char *key, const mp_ui_image *art, const mp_ui_art_props *props);
                                 /* mask (curved), left/bottom fades, cross-fade on change */
int  mp_ui_markup_load(mp_ui *ui, const void *compiled, size_t bytes, const mp_ui_markup_bindings *bindings);
void mp_ui_markup_declare(mp_ui *ui, const char *screen);   /* declares a compiled screen inside the tree */
```

New functions go in a new symbol-version node; the `MPSCENE1` reader stays in the v1 SDK until phase 7.

## What stays out

- New Home features (search, favourites screens, collections) beyond what themes already show.
- Changing the boot path: the snapshot copy and the native fallback stay as they are.
- Removing the v1 library and the v1 scene interpreter (phase 7).

## Questions for review

1. Draw path: decide by the milestone 1 measurement, or do you already prefer one (software, GPU backend, hybrid)?
2. Themes: must user-made themes in today's JSON keep working unchanged (a compatible compiler), or may the format
   change with a converter and a new `runtime_minimums` entry?
3. Order: Home first and the detail/Library pages after (as above), or the pages first as smaller steps?
4. Differences from today's look: allow small token-driven ones listed for approval, as in phases 4 and 5?

## Owner answers (2026-12-07)

Approved as proposed:

1. Draw path: decided by the milestone 1 measurement (UI 2 software rendering vs hybrid on the MP1); the owner then
   picks.
2. Themes: today's theme JSON keeps working through a compatible compiler (milestone 3); no format break.
3. Order: Home first, the detail and Library pages after (milestone 6).
4. Look: small token-driven differences are listed for approval, as in phases 4 and 5.

Phase 6 starts after phase 5 is closed (its open items: File Manager per-tap CPU, the push of phase 5).


## Milestone 1 results (2026-12-07)

Reference captures of v1 Home for all eight themes on the device (Home, menu/drawer, list and preview states) are
kept with the private workspace; the empty library was not captured (no way to empty it without touching the owner's
catalog), and the preview video sits on a plane the capture does not read.

Prototype: `examples/home-proto` (`mp-ui-home-proto`) declares the default Home with the public API — background art,
rail, details, the games shelf (focus on the third card, 248 px steps with a 220 ms ease-out, 108 % focus growth with
a 3 px border, fading captions), "Recently added", consoles and the R2 legend — with synthetic pictures of the real
sizes, and holds Right at a real 30 fps (`--paced`) into two flipped 720x960 buffers at 270 degrees. On the MP1 it ran
against the installed 2.0.0-pre.14 library; v1 was measured on the live launcher with the same kind of hold.
CPU as a share of one Cortex-A55 core, schedutil, three rounds:

| | CPU while scrolling | GPU | Frame (median / p95) |
|---|---|---|---|
| v1 (GPU compositor): launcher + GPU worker + driver | 35 % (12.8 s window; at most ~46 % per held second) | 600-800 MHz | — |
| Path 1: UI 2 draws everything but the video | 53 % | idle | 19.6 / 22.0 ms (1 frame of 1,080 over 33 ms) |
| Path 1, background changed only once the shelf rests | 46 % | idle | 15.7 / 20.7 ms |
| Path 1 into an upright buffer (no rotation) | 47 % | idle | 15.8 / 22.8 ms |
| Path 3: UI 2 layer only (text, rail, captions, borders, legend) | 21 % + the GPU compositing (~10-20 % in v1) + layer upload | as v1 | 7.0 / 11.5 ms |

Findings:
- Both paths keep 30 fps. Path 1 uses more CPU than v1 and leaves the GPU idle; power was not measured.
- Path 1's cost follows the picture pixels drawn more than the damaged area (art on rest cuts the damage by 73 % but
  the CPU by 13 %); the rotated target adds 10-30 %. A cheaper path 1 needs faster rotated and scaled image drawing.
- Path 3's UI 2 part is small; its total is today's GPU compositor plus a per-frame texture upload of the layer's
  damage (about 0.7 MB), which was not measured.
- Milestone 2 inputs: a horizontal scroll container for the Shelf (the prototype crops the card leaving on the left
  itself), and caption fades that move with their card (a `presence` fade-out stays where the element was).

The owner picks the draw path from these figures.

### Owner decision (2026-12-07)

Draw path 3, hybrid: UI 2 lays out the whole Home and draws its own layer (text, rail, captions, focus borders,
legends) with the layer cache; the GPU compositor composes that layer with the background art, the card pictures and
the preview video. Milestone 2 builds the Shelf, Rail drawer, background art and legend components for this split,
and measures the layer upload that milestone 1 left out.

## Milestone 2 design (2.0.0-pre.15, `MP_UI_FEATURE_HOME`)

Built for path 3; every piece also draws in software, so the snapshot renderer (milestone 5) and apps without a GPU
use the same tree.

- **Style opacity** (`mp_ui_style.opacity`, appended): 0 = unset (opaque), 1-255 = the element and its children at
  that opacity. Caption fades use it, so they move with their card (a `presence` fade-out keeps its last place).
- **Picture** (`mp_ui_picture()`): an image element with a host handle, edge fades (percent of the box per side) and
  an optional curved mask (the v1 background: an elliptical fade from the right-middle, clear `mask_left` percent
  from the left edge, `mask_inset` percent top and bottom). In software the factors are computed per pixel (a column
  table per draw) and ordered-dithered; a prepared masked copy is left for later if path 1 is ever needed.
- **External pictures** (`mp_ui_set_external_pictures()`, `mp_ui_pictures()`): pictures are not drawn; each clears
  its box in the UI layer (so UI drawn before it does not cover it) and is listed bottom to top with its box, clip,
  final opacity, fit, fades and mask for the host's compositor. The layer then holds only text, fills and icons.
- **Shelf** (`mp_ui_shelf()`): a horizontal, virtualised row of fixed-size cards. Left and Right move focus (Left on
  the first card is not taken, so it can reach the rail); the row scrolls by pixels with a spring so the focused card
  rests at the last whole slot (v1), the first slot or anywhere in view; the focused card grows by `focus_percent`
  around its centre, eased; cards cut at the edges are clipped. The view reports the cards in view and a preload
  window around them (the Preload hint). `mp_ui_shelf_card()` is the default card: a picture, a 3 px focus border
  and a caption band that fades out on the focused card.
- **Nav rail** (`mp_ui_nav_rail()`): the Home rail of icons with a logo; when focus enters it, it opens into a drawer
  with labels and the open logo over the content (eased width). Up/Down select (and keep focus in the drawer at
  the ends), Accept returns the item, Right and Back close it and return focus to the content. `show_shortcuts` fades in a button glyph beside each icon on a band
  (the M-hold shortcut legend).
- **Backdrop art** (`mp_ui_backdrop_art()`): fills the open element with a picture; a changed picture cross-fades
  with a spring (0 = at once, as v1).

## Milestone 2 results (2.0.0-pre.15)

The components above, with `examples/home-proto` rebuilt on them, held Right on the MP1 for 12 s at 30 fps (paced,
engine key repeat 400/80 ms, 109 focus steps), 3 rounds each; % of one core is the process CPU over the wall time.

| Path | CPU (3 rounds) | Frame median / p95 | Frames over 33 ms | Notes |
|---|---|---|---|---|
| 1, everything in software | 42.4, 41.7, 41.8 % | 18.4 / 24.6 ms | 11, 3, 7 of 360 | milestone 1 prototype: 53 % |
| 3, UI layer + upload | 17.9, 17.8, 18.2 % | 6.3 / 12.0 ms | 0 | milestone 1 (no upload): 21 % |

Path 3's frame includes the layer upload, modelled as copying the damaged rectangles into a texture-sized buffer (a
CPU write into a shared-memory texture): median 2.6 ms, p95 5.2 ms, for a median damage of 197,088 pixels. The host
gets 10.2 pictures per frame from `mp_ui_pictures()`. Not measured: the GPU compositing of those pictures (the
compositor is not written yet; v1's GPU worker used about 10 % of a core and ran the GPU at 600-800 MHz), power, and
the preview video. v1 Home under the same hold used 35 % of a core (milestone 1).

## Milestone 3 design (2.0.0-pre.16, `MP_UI_FEATURE_MARKUP`)

Owner answer 2 rules out a format break, so UI 2 markup **is** today's theme scene format:

- **Source:** the `screens` of a theme JSON, as themes write them now (node types `column`, `row`, `overlay`, `panel`,
  `text`, `button`, `image`, `icon`, `spacer`, `collection`, `shelf`, `carousel`, `preload`, `component` and the
  settings kinds; pixel geometry; v1 colour roles or `#rrggbb`; bindings; navigation; actions). `docs/MARKUP.md`
  documents every type with the C call it becomes and every prop with the style field it sets.
- **Compiled form:** `MPSCENE1`, unchanged (version 1, the same records). Installed user themes, which carry only a
  compiled `layout.mpl` next to their JSON, load without recompiling, and v1 and UI 2 read the same file while the
  launcher moves (milestone 4).
- **Compiler:** `tools/mp-ui-markup.py` (moved here from the OS's `compile-theme-layout.py`). For every theme it
  accepts its output is byte-identical to the OS compiler's (checked on all nine shipped themes). New rejections, on
  top of the existing ones (unknown props and types, bad values, limits):
  - *missing tokens*: `asset:` names the theme does not define, `screen:` and `focus:` targets and navigation ids that
    do not exist, an initial focus that is not focusable;
  - *unreachable focus*: a focusable node that no path from the screen's initial focus reaches. Edges are explicit
    navigation targets, `focus:` actions and, for a direction left `auto`, every focusable node of the screen (spatial
    moves cannot be decided offline, so `auto` is treated as able to reach anything).
- **Interpreter** (`src/markup/`): validates the binary as the v1 loader does (CRC, bounds, limits, string pool) and
  declares the current screen through the public C API, so markup and C produce the same engine nodes and one
  layout, paint, focus and motion path serves both:

  | Markup | Declared as |
  |---|---|
  | `column`, `row`, `panel` | `mp_ui_open()` (direction by type) |
  | `overlay` | `mp_ui_open_stack()`; children placed at their `x`/`y` (`anchor_y: bottom` from the bottom) |
  | `position: absolute` | the new style `position`: out of flow at `x`/`y` from the screen |
  | `text`, `button` | `mp_ui_text()` (a button is a focusable box holding its text) |
  | `image` | `mp_ui_picture()` (fit, fades, curved mask; the host gives image and handle) |
  | `icon` | `mp_ui_icon()` or a mask picture from the binding |
  | `spacer` | `mp_ui_spacer()` |
  | `collection` | a grid of `columns` x `rows` item templates, paged or `follow` scrolled, `fit_rows`, `empty` text |
  | `shelf` | `mp_ui_shelf()` with the item template as the card |
  | `carousel` | `mp_ui_shelf()` scrolled to the start (the centred, wrapping mode is a listed difference) |
  | `component` and the settings kinds | the host declares a UI 2 component there (bindings callback) |
  | `preload` | not drawn; passed to the host as a hint |

  Navigation keeps v1's rules: explicit targets (with `always`), collections moving their selection first, `none`,
  and `auto` left to the engine's spatial move; `accept`/`back` actions run `focus:`, `screen:` and `back` inside
  the interpreter (with v1's 16-deep history) and hand the rest to the host. Focus sizes (`focus_width`/`height`)
  ease with `transition_ms`; `opacity`, `opacity_from`, `background_opacity`, `visible`/`unless`, `item.*` and
  `asset-of:` behave as in v1.
- **Bindings** (`mp_ui_markup_bindings`): `value(binding, source, index)` (text, number, flags, picture or icon),
  `count(source)`, `selection(source)`, `select(source, index)`, `action(action, source, index)`, `component(...)`,
  `asset(name)` and an optional table of the theme's 24 colour roles (the OS passes the theme profile it loads today;
  without it roles map to the engine theme's tokens).
- **Pixel props in the C API** (appended to `mp_ui_style`, documented "prefer tokens", like `MP_UI_LEN_PX`): a
  `exact` mask saying which exact values are given (gap, padding, radius, border width), those values,
  `position` with `x`/`y`, `anchor`, literal colours (`bg_argb`, `fg_argb`, `border_argb`) for `#rrggbb` and
  `background_opacity`, and `shrink` (a grow or percent box keeps its share when its children need more). Theme geometry stays exact; tokens remain the way C code writes it.
- **Known differences, for the owner's approval with the goldens:** text is Monogram at whole-number scales
  (`round(px / 7)`, the nearest type token) instead of v1's smooth arbitrary sizes, so text widths and line heights
  move; `overflow: sentence` ellipsizes like `ellipsis`; anything else found by the goldens is added to the list.
- **Goldens:** public goldens use a synthetic markup fixture covering every node type. The shipped themes (four
  native, five ES-DE ports with third-party assets) are compared privately: each Home-path screen rendered by the v1
  interpreter and by UI 2 from the same synthetic model at 960x720, pixel-diffed, with the device captures from
  milestone 1 as the visual check that the v1 render is the reference. The list of differences goes to the owner.

## Milestone 3 results (2.0.0-pre.16)

- **Compiler:** `tools/mp-ui-markup.py` writes byte-identical files to `production/compile-theme-layout.py` for the
  four native themes, the five ES-DE ports and the test fixture. New rejections: unknown props are named, `asset:`
  names outside the theme's assets, unreachable focus. The reachability rule also treats a host action as able to
  reach any focusable node of the screen: themes 1 and 3 focus `settingsRows` from the host after `item.action`.
- **Interpreter:** `src/markup/markup.c`, eleven public functions; tests `markup` (loading errors, geometry, colours,
  pictures, navigation, screens and back history, `fit_rows`, host focus, empty collections) and `markup-compiler`;
  public goldens `markup-home` and `markup-menu` from the synthetic fixture.
- **Shipped themes:** rendered privately by the v1 interpreter and by UI 2 from one synthetic model at 960x720.
  Pixels that differ (more than 24/255): theme 0 11.0 % (drawer open 9.6 %), theme 1 4.5 %, theme 2 4.4 %, theme 3
  2.3 % (menu 3.7 %). Layout, colours, pictures, focus and navigation match; the rest is text. All five ES-DE ports
  load and declare without an engine error.
- **Engine changes found by the comparison:** `clip` became drawing-only (Clay patches 0002 and 0003; golden
  `drawer-compact` now shows its scrollbar); `shrink`; fixed-height text caps its lines; text_align places the text;
  centred or end-aligned overflowing single-line text ellipsizes from its start; shelves show their empty text.
- **Differences for the owner (answer 4):**
  1. Line height: UI 2 lines are 12 font rows, v1's 10. Multi-line text is taller and what follows moves down:
     on theme 0 about 50 px, enough to push the Consoles shelf below the screen; theme 1's description shows two
     lines instead of three and theme 2's metadata one instead of two (both ellipsized). A line-height style field
     would remove this; it is a separate engine change.
  2. Glyph width: Monogram at whole scales is up to 10 % wider than v1's smooth sizes; some labels ellipsize a few
     characters earlier (theme 2 "Favo..."), others fit better (theme 1 "Collections").
  3. Not reproduced yet, with no visible effect on the shipped Home screens with this model: `layer`, `anchor:
     last-line`, `reserve_lines`, `overflow: sentence`, v1 icon bytes, the carousel's centred wrapping mode, shelf
     `always` navigation, the focus-start column's scrollbar, and `opacity: 0` (drawn at 1/255).
- **Owner decision on difference 1 (2026-12-07): "Yes, add line height".** 2.0.0-pre.17 adds `mp_ui_style.line_rows`
  (`MP_UI_FEATURE_LINE_HEIGHT`) and markup sets 10 rows on each screen. Theme 0's Consoles shelf is back on screen
  and theme 1's description shows three lines. Pixels that differ now: theme 0 7.2 % (drawer open 6.8 %), theme 1
  4.0 %, theme 2 4.3 %, theme 3 2.1 % (menu 3.6 %), all from glyph size (difference 2). Theme 2's metadata still
  shows one line, because its whole-scale glyphs are taller than v1's.

## Milestone 3 close (2.0.0-pre.18, 2026-12-08)

- **Owner decision on difference 2 (2026-12-08): "letter size approved".** Monogram at whole scales stays; no
  smooth-size text renderer.
- **Themes in flow layout:** the owner asked for the shipped themes to use the UI 2 layout system (padding, gaps,
  grow, alignment) instead of fixed positions, with the margins measured from v1. Themes 0, 1 and 3 were rewritten
  that way and stay pixel-identical in v1 for every theme and state (theme 2 already was). The OS ships them as
  `minpocket-themes` 1.3.5; they were installed on the MP1 (owner: "do the new theme files on device") and its Home
  matched the previous build.
- **The options that were accepted and ignored now work** (difference 3), as SDK pieces any app can use
  (`MP_UI_FEATURE_MARKUP_OPTIONS`): `overflow: sentence` (`MP_UI_OVERFLOW_SENTENCE`, v1's sentence rule),
  `focus-start` columns (`MP_UI_SCROLL_Y_START`, the focused child eased to the top, no scrollbar), `layer`
  (`style.z` for floating elements, below modal and toast layers), `opacity: 0` (`style.hidden`), `reserve_lines`
  (`style.min_h_px`), `anchor: last-line` (one line tall, the lines above reach up) and the carousel
  (`MP_UI_SHELF_CENTER` with `wrap`: the focused card centred, the row looping the short way). The comparison found
  and fixed one engine bug: a stack's floating children ignored their parent's clip, so a shelf card cut by the row's
  edge drew its caption band over the rail.
- **What remains different, none visible on the shipped Home screens:** a carousel and a focus-start column ease with
  the engine's spring or base duration instead of `transition_ms`; `layer` values above 99 draw at 99; v1's icon
  bytes are drawn as the SDK's icons; `when: always` on a shelf's Left or Right is not honoured while the shelf can
  still move (no theme uses it; Up and Down work).
- **Comparison now** (flow themes, one synthetic model): theme 0 9.1 % (drawer open 8.2 %), theme 1 4.0 %, theme 2
  4.3 %, theme 3 2.1 % (menu 3.6 %); theme 0 was 7.2 % with its fixed positions. The new options change none of
  these states (the synthetic description has no sentence end on its last line; Consoles is not focused).
- **Left for milestone 4:** the speed test on the build with the new theme files (needs the MP1 on USB), and the
  battery A/B, which belongs to milestone 4's exit.

## Milestone 4 design (draft for review, 2026-12-08)

**Where the OS is today.** Live Home is drawn by the v1 theme scene interpreter (libminpocket-ui.so.1) for every
theme; the launcher's hand-written layout is only a fallback. The interpreter hands its whole scene to the OS GPU
compositor (a separate GLES process): pictures, text as alpha masks, and the preview video imported without a copy.
The first frame is a snapshot rendered offline by the same v1 interpreter; the live scene takes over once the catalog
is loaded. UI 2 (libminpocket-ui.so.2) is already loaded after the second refresh, but only for toasts, the Hud, the
power dialog and the task switcher; nothing in the OS uses markup or external pictures yet.

**The change (path 3, as decided).** After the second refresh the launcher's Home host declares the theme's compiled
screen with `mp_ui_markup_declare()` (the same `.mpl` files) and external pictures on. Per frame:
1. `mp_ui_step()` with Home's input; `mp_ui_render()` into a transparent layer buffer, which returns its damage.
2. `mp_ui_pictures()` gives the pictures bottom to top (background art with its curved mask, the cards in view with
   their boxes, clips, opacity and fades); the host maps them to compositor image commands, using the compositor's
   existing upload cache keyed by the picture handle.
3. The layer goes to the compositor as one texture, updated only in the damaged rectangles, drawn over the pictures;
   the preview video stays an imported texture under the layer, as today.
4. What the launcher draws after Home today (status bar, shortcut legend, session text) stays as it is.

The bindings, counts, selection and actions come from the launcher's existing Home model (the same values the v1
adapter resolves), so the library, the shelves, the rail and the menu behave as now. If so.2 or the markup does not
load, or the compositor rejects a frame, Home falls back to the v1 path for the session, as the software fallback
does today. The v1 interpreter stays for Settings, Apps and the snapshot until their own milestones.

**Steps** (each ends with the device checks named):
1. Ship UI 2 2.0.0-pre.18 in the image; no behaviour change. *Device: speed test, overlay surfaces unchanged.*
2. The compositor gains the two inputs it lacks: a layer texture updated by damage rectangles, and picture fades
   (the curved mask already exists). *Host test with a synthetic layer; device frame-time check.*
3. The Home host behind a switch (v1 stays the default): markup, bindings, input, external pictures to the
   compositor. *Device: every theme's Home, drawer and menu against the v1 captures; scrolling at 30 fps; CPU and GPU
   load against v1's 35 % of a core while holding Right.*
4. Exit measurements with UI 2 Home on: speed test, frame timing, and the battery A/B (idle Home and Home with the
   preview playing). Then the owner decides whether UI 2 becomes the default.

**Questions for the owner:**
1. Boot handover: the first frame stays the v1-rendered snapshot until milestone 5, so with UI 2 Home the text
   changes size slightly when the live screen takes over (glyph size, approved). Accept that until milestone 5, or
   move the snapshot renderer to UI 2 first?
2. Default: keep v1 Home as the default behind a switch until step 4's measurements, then decide? (proposed)
3. Battery A/B for step 4: idle Home and Home with the preview video, each against v1; how long per run?

### Owner answers (2026-12-08)

1. Boot handover: the small text change when the live UI 2 screen replaces the v1 snapshot is accepted until
   milestone 5.
2. Default: v1 Home stays the default until step 4's measurements.
3. Battery: the owner unplugged the MP1 for the battery test deferred from phase 5 (the motion boost's held scroll in
   Screenshots); the Home battery A/B stays part of step 4.

### Step 1 result (2026-12-08)

The OS image ships UI 2 2.0.0-pre.18 (build B8stKC3gv3, confirmed by the owner). Overlay surfaces (Home, volume
Hud, toast, power dialog, task switcher and the frames after each closes) are pixel-identical to pre.14 on the device
outside the status bar clock; speed test Home 678.5 ms (unchanged), boot-to-game 2211 ms (2142-2308, previous 2170).

### Step 2 result (2026-12-08): the layer is a dmabuf, not an updated texture

The compositor already had picture fades (per-edge percentages, the same rule as `mp_ui_picture_props.fade`) and the
curved mask (a host-made alpha texture), so step 2 came down to the layer. Measured on the MP1 (Mali-G52) with a
synthetic 960x720 layer, medians of 60, one run:
- A texture updated in damaged rectangles (a first version with a new update packet) saved almost nothing: a
  900x300 scroll strip cost 2.4-3.0 ms, a whole re-upload 2.1-2.8 ms, a 250x180 focus area 1.0 ms (Mali converts
  the whole texture on a partial update). That packet was removed.
- An ARGB8888 dmabuf imported once and sampled in place costs the compositor nothing per changed frame; the host
  draws into it between frames (each frame finishes on the GPU before the compositor replies) and only syncs the
  CPU cache (writing the same strip plus the sync: 1.5 ms, which UI 2's own render replaces). The frame itself (fill
  plus full-screen layer) costs the same either way, 4.8-5.9 ms depending on the CPU clock.

Graphics runtime 1.4.0-r1 therefore adds: kind 7 (ARGB with straight alpha, as UI 2's transparent target writes it)
for an upload or a dmabuf, and the type 4 import of a single-plane ARGB8888 dmabuf. Older compositors refuse both
(status 14 and 41), so the Home host can fall back to v1. Checks: the protocol guards (host, ASan/UBSan) and a device
test that composes both layer forms against a CPU reference (largest channel difference 1), confirms only written
rectangles change, refuses a wrong kind, and checks the preview video's NV12 import still draws correctly. The
runtime is built but not installed: installing it re-pins RetroArch's graphics runtime and belongs to step 3, when
the launcher uses it. Step 3's host renders UI 2 into the dmabuf (`mp_ui_target` over its mapping, age 1).

### Step 3 plan (2026-12-08)

What the v1 Home path does today (launcher.c redraw block, home-view.c, home-theme.inc, so.1 scene-gpu.c) and what
the UI 2 host needs, in order; each sub-step ends tested and the switch keeps v1 the default throughout.
- 3a. UI 2 icons Home uses that the library lacks (search, home, star, deno, sliders vertical, play, stop, volume 2,
  the R2 button outline), as library icons so markup `icon` values tint them like v1 (release 2.0.0-pre.19).
- 3b. One GPU client. The compositor serves a single connection, held by so.1 with the art upload cache (palette
  and memfd art, curved and rounded masks). Rather than a second client, so.1 gains a small exported call that sends
  a host's picture list plus the ARGB layer dmabuf through that connection and cache (SDK release, new symbol node).
- 3c. The Home host in the launcher: loads so.2 at the second refresh (gated on HOME, MARKUP, MARKUP_OPTIONS),
  declares the theme's .mpl with bindings that mirror home-theme.inc's keys, renders into a dmabuf layer
  (MP_UI_TARGET_TRANSPARENT, 270 degrees), lists pictures (art handles map to the v1 art) and the preview video,
  and draws the screen background under them; input goes from the launcher's own repeat into mp_ui_input (UI 2's
  repeat off) and actions map back to the existing destinations. Status bar, session text and toasts stay drawn
  after the composition, as now.
- 3d. The switch: a developer flag (/run/minpocket-ui2-home, as the other render flags) plus fallback to v1 for the
  session on any load, markup or compositor failure.
- 3e. Device checks: graphics 1.4.0-r1 installed (appctl re-pins RetroArch), every theme's Home, drawer and menu
  against v1 captures, scrolling at 30 fps, CPU and GPU load while holding Right.

### Step 4 results (2026-12-08): exit measurements with UI 2 Home on

Device: MP1 on battery, OS build nIm1hw9l (UI 1.31.0-r2, UI 2 2.0.0-pre.21), theme 0, brightness 18, volume 5. The
launcher reads the UI 2 Home switch from a file on Data as well as /run, so the speed test can restart with it on, and a
frame UI 2 cannot compose yet (the compositor right after boot) is drawn by v1 and retried instead of ending UI 2 for
the session (30 misses in a row still fall back).

| Measurement | v1 Home | UI 2 Home |
|---|---|---|
| Boot to Home, median of 6 | 674.5 ms | 675.0 ms |
| Boot to game (Metroid Fusion resume), median of 3 | 2137 ms (2136-2138) | 2170 ms (2154-2170) |
| Holding Left/Right: frame rate, frames within 36 ms | 30 fps, 93 % | 30 fps, 97 % |
| Holding Left/Right: launcher / GPU worker CPU | 21.9 % / 8.8 % of a core | 21.5 % / 3.8 % of a core |
| Battery, Home idle (10 min) | 1,781 mW | 1,834 mW (+53 mW, +3.0 %) |
| Battery, preview video playing (10 min) | 2,346 mW | 2,427 mW (+81 mW, +3.5 %) |

- Boot to Home is the v1 snapshot either way (milestone 5); UI 2 takes over after the second refresh.
- Battery blocks ran v1-idle, v2-idle, v2-video, v1-video (ABBA); per-minute means spread 21-49 mW (standard error of
  a 10-minute mean about 7-15 mW), so the +3 % is a real cost, not noise. CPU time is the same at idle and lower with
  UI 2 while the video plays (32.6 % vs 36.0 % of a core), so the extra power is likely GPU composition: UI 2 Home
  blends a full-screen ARGB layer over the pictures on every composed frame, where v1 draws text and fills directly.
- The decision whether UI 2 becomes the default is the owner's (owner answer 2).

### Milestone 4 close (2026-12-08)

Owner: "make the ui 2 home the default ... move the ui 1 to a flag". UI 2 draws Home in every build (v1 only behind
/run/minpocket-ui1-home or after a UI 2 failure). Until the GPU host is up (~2.7 s after boot) UI 2 draws in software
into an upright canvas of its own, copied turned into the frame, and hands over to the GPU when it is still. Boot
showed three layouts in a row before this (snapshot, v1, UI 2); now snapshot then UI 2 only. Confirmed builds:
KEZKo0VD (default switch, Hud during video), then 9zasUENj (owner "Looks smooth").

## Milestone 5 results (2.0.0-pre.22 to pre.24, 2026-12-08)

- The boot snapshot (`minpocket-library` publish) is drawn by UI 2 in software from the same markup; it matches the
  live first frame apart from the status bar and R2 legend, which the launcher draws over it.
- pre.22: an outside focus frame declares again once it has a box (was a dot in the snapshot).
- pre.23: `mp_ui_step` declares again within the step when a declaration needs its layout's boxes (the first live
  frame after boot showed an empty card row).
- pre.24: scaled images find their source columns once per draw (a full-screen faded picture 25.5 -> 19.3 ms on the
  MP1). With the canvas, frames while the status bar loads take 9-16 ms (were ~100 ms).
- Speed test (9zasUENj): Home 677.0 ms, boot-to-game 2140 ms.

Open: milestone 6 (detail and Library pages). Phase 7 is proposed in 0007.

## Milestone 6 design (draft for review, 2026-12-08)

Neither page is in any theme today: both are drawn by the launcher with UI 1 helpers and hand-placed text
(`native/home.c`, `launcher.c` `draw()`), outside the Home scene.

| Page | Reached from | Shows |
|---|---|---|
| Game detail | A on a game card that cannot start: the built-in preview catalog (no ROM) or a game with no default core (`launch_library_game` returns 0) | header, title, metadata line, art in a framed window, a 9-line excerpt, "Catalog preview", "Game runtime not installed. Play is unavailable.", B Back |
| Library | the rail's Library item, M+B, the "Game Boy Advance" console card, the empty-library card (`MP_HOME_OPEN_LIBRARY`) | "Library" and "Games load from your SD card." only; A on it opens a second placeholder (`game_parent = LIBRARY`) |

Proposed:
- 6a. **System screens in markup.** The OS ships a default markup for screens that are not Home (here `detail`;
  phase 7 adds Settings the same way). The theme compiler adds them to each theme's `.mpl` unless the theme declares a
  screen of the same name, so themes can replace them later (owner answer 3 of 0007) without building any now.
- 6b. **Game detail on UI 2.** The Home host shows the `detail` screen (`mp_ui_markup_show`) instead of switching the
  launcher to its GAME page: the selected game's art as a picture, title, metadata and description from the bindings
  Home already has, the reason it cannot start ("Install RetroArch to play this game." / "Game runtime not installed")
  and the legend (B Back). Same look as today (v1 capture is the reference), with UI 2 type sizes. B returns to the
  card it came from (markup history).
- 6c. **Library.** It has no content today. Proposed: remove the page; `library.open` focuses Home's games shelf
  (the first card), and the empty-library card shows the "add games to the Roms folder" hint in place, as it does now.
  The second placeholder (Library -> A) goes with it. Alternative: an EmptyState page on UI 2 until a real Library
  (all games by system) is designed in a later stage.
- 6d. **Removal.** `home.c` drawing (`mp_home_draw`, `mp_home_game_draw`, the test-catalog variants), the GAME and
  LIBRARY pages and `game_parent` leave the launcher.
- 6e. **Device checks.** The detail page against its v1 capture (preview catalog and a game without a core), B back to
  the same card, Library from all four entry points, speed test, scrolling unchanged.

Then phase 6 closes: results here, minpocketui pushed (owner answer 5 of 0007), phase 7 starts.

### Questions for review

1. Library: remove it and send `library.open` to Home's games shelf (proposed), or keep an empty Library page on UI 2
   until a real Library is designed?
2. Game detail: keep it only for games that cannot start (as today, proposed), or also open it on purpose (for
   example with Y on a card) to show a game's details before playing?

### Owner answers (2026-12-08)

"approve the milestone 6 as proposed", with:
1. Library: keep an empty Library page (UI 2), because the real Library is built later. So 6a's first system screen
   is `library` (an empty state with B Back), shown by the Home host; `library.open` keeps its entry points.
2. Game detail: removed for now; a detail view comes later, in a different view not tied to Home's carousel. A game
   that cannot start stays on Home and shows a toast with the reason (as launch failures already do).

## Milestone 6 results (2.0.0-pre.25, 2026-12-08)

- Library: `mp_ui_markup_open(markup, ui, screen)` and `mp_ui_markup_back(markup, ui)` (feature
  `MP_UI_FEATURE_MARKUP_SCREENS`) let the host open a screen and go back through the markup's history with focus
  restored. The OS ships one system screen, `library` (an empty state with a B Back legend), merged into every theme
  that does not supply its own. M+B and the rail's Library item open it; B returns to the card or rail item it came
  from. Checked on the device (build RC4l6POhv3).
- Game detail: removed from the OS. A game that cannot start stays on Home with a toast giving the reason.
- Speed test on the device: Home 674.5 ms, game 2137 ms (baseline 666.5 ms / 2372 ms). Owner check: "Looks good".

## Phase 6 close (2026-12-08)

All six milestones are done (2.0.0-pre.15 to pre.25). UI 2 draws Home from boot (software until the GPU host is up,
then GPU) and owns the Library screen; UI 1 remains only where proposal 0007 (phase 7) retires it.
