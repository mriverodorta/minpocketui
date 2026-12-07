# Proposal 0006: phase 6, Home

Status: **approved 2026-12-07** (owner: "Approved proposal 0006"; answers below, as proposed). Nothing is built yet. Scope: roadmap phase 6 in `docs/DESIGN.md` §12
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
