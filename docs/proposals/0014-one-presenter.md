# Proposal 0014: one presenter, GPU pictures and CPU UI by default (2.8.0)

Status: accepted by the owner 2026-12-15 ("start M1"); released in 2.8.0 (2026-12-16): milestones 1 to 5 done on the MP1, milestone 6 not pursued (notes at the end). Owner decisions so far: GPU composition is the default for every screen
and app, not a per-screen solution; separate layers rather than holes punched through one layer; GPU by default, with
the CPU as an opt-in for small images; a CPU fallback where there is no GPU (recovery, early boot); launcher screens
first, apps later through the UI 2 app host.

## Why

Two drawing paths exist on the MP1 today, and only one of them holds 30 fps:

| Path | Used by | Per frame | Measured on the MP1 (render, median / p90) |
|---|---|---|---|
| A: UI layer + GPU pictures | Home only | CPU repaints only the damaged part of a 960x720 UI layer (text, fills, icons); the GPU draws every picture as a quad and turns the frame to portrait | 13.9 / 22.9 ms, no 50 ms frames |
| B: full CPU canvas | Settings, Apps, Search, Starting, apps | CPU paints the whole 960x720 canvas including every image (art scaled and blended per pixel), then copies it turned into the 720x960 scanout (about 6 ms alone) | Search 30.6 / 34.6 ms, 30 of 157 frames at 50 ms while scrolling |

Home is fast because of how it is presented, not because of anything special in its components. Search used the same
kind of components and lost half its frames, and the first fix tried was to copy Home's host code into Search: a
second one-off. This proposal makes path A the only path, owned by the SDK and the OS presenter, so a screen or app
gets it by using UI 2 and never by writing presentation code.

The hardware allows it with room to spare (MP1 measurements): the Mali-G52 composes a Home-like frame in 4.8 ms
median; the display controller has three usable planes; Mali can write a compressed (AFBC, ABGR8888) frame that the
display turns to portrait itself (Cluster0, rotate-270), which costs 0.7 ms less GPU time. The bottleneck is the CPU
painting pixels the GPU should paint.

## The standard

1. **Every surface is levels of (pictures, UI layer).** A level holds the pictures of that level, drawn by the GPU,
   and one UI layer above them: text, fills, borders and icons, drawn by the CPU into an upright 960x720 ARGB8888
   buffer with straight alpha. A screen is level 0; a modal, dialog, keyboard or toast that floats over it is a
   higher level. Levels compose in order, so a picture inside a dialog shows over the screen's text, and a
   translucent picture keeps whatever is under it. No holes are punched.
2. **Images are GPU pictures by default.** Every image element (`mp_ui_image_element`) and picture (`mp_ui_picture`)
   is listed for the presenter when the host presents on the GPU. A component may mark an image CPU (`placement =
   MP_UI_PLACE_CPU`) when it is small (icons, badges: up to 64x64 is the guide) and changes rarely; it then paints into
   the UI layer as today.
3. **The UI layer repaints damage only.** The engine already tracks damage per buffer age; the presenter keeps the
   layer buffers so this works everywhere, not only on Home. Nothing re-declares or re-renders the whole tree every
   frame (`mp_ui_invalidate()` per frame is a bug); motion comes from the engine's animations.
4. **One presenter turns and paces.** The OS presenter (launcher side) composes the levels with the GPU worker, turns
   the frame to portrait in the shader and flips at 30 fps. Screens, overlays and apps never copy, rotate or flip
   pixels themselves.
5. **The same picture with or without a GPU.** Where there is no GPU (recovery, the first seconds of boot before the
   GPU worker runs, or after the worker fails) the presenter asks the engine to paint pictures on the CPU and does the
   turned copy. The output is the same image; it is only slower. Hosts do not branch on this.
6. **A frame budget, checked.** 33.3 ms a frame at 30 fps. Target while scrolling or animating: CPU work for the
   frame (step, declare, layout, UI layer paint) under 10 ms p90; GPU composition under 8 ms; no frame at 50 ms in the
   scroll test of any screen. Every screen and app that ships has a device frame-time run (the launcher's render
   profile) before release, and the host bench in minpocketui keeps per-component CPU cost visible.

## Changes

### UI 2 engine (minpocketui 2.8.0, additive, ABI rules apply)

- `mp_ui_set_external()` with `MP_UI_EXTERNAL_PICTURES`, `MP_UI_EXTERNAL_IMAGES` and `MP_UI_EXTERNAL_LEVELS`: every
  image (not only `mp_ui_picture`) is listed for the host, unless the element declared it `MP_UI_PLACE_CPU` with
  `mp_ui_set_placement()` (always in the UI layer). No struct grows (`mp_ui_image` is embedded in
  `mp_ui_placed_picture`); a level's pictures come from `mp_ui_level_pictures()`. An image without a host handle is
  identified by its pixels and generation, which the presenter uses as its upload key.
- Levels: `mp_ui_levels()` reports how many levels the last layout has; `mp_ui_render_level()` paints one level's UI
  layer (damage only, as `mp_ui_render()`). A level starts only where a picture would cover UI drawn before it in the
  current level, so any screen, dialog or overlay composes exactly; a screen without UI under its pictures is one
  level and behaves as today.
- New feature flag `MP_UI_FEATURE_LEVELS`; `mp_ui_has()` tells hosts which engine they have.
- Tests: headless goldens proving that GPU-listed output composed by a reference compositor equals the CPU-painted
  output for every component (the fallback promise), damage tests per level, bench entries for list scrolling.

### OS presenter (minpocket native/)

- `present.c`: Home's present path made general. It owns the UI-layer buffers (dma-heap, one per level, two only when
  a level must be written while the GPU reads it), sends pictures to the GPU worker (`gpu-compose.c`, upload once by
  identity, LRU), composes FILL + per level (pictures, layer) into the back buffer, and flips with the existing pacing.
  The CPU fallback (engine paints pictures + turned copy) lives here, once.
- The GPU worker gains: several ARGB layers per frame (one per level, already supported as kind 7 imports),
  straight-alpha blending per level and a larger command limit if needed. Same protocol, new version number.
- Launcher screens move to it in this order: Home (no visible change, proves parity), Search, Settings and Apps,
  Starting, then the system overlay (power dialog, task switcher). Each move is measured on the MP1.
- The tray, toasts and the volume HUD stay on the overlay plane (Esmart0), drawn by the CPU: small, rarely changing,
  and they must show over games.

### Apps (after the launcher screens; the UI 2 app host)

- The app's UI layers become shared dma-buf buffers instead of a memfd copied by the launcher, and the app sends its
  picture list with each frame. Images are registered once through the session (memfd or dma-buf, size checked) and
  referenced by handle; the session forwards them to the GPU worker, which stays a single client (the launcher).
- Apps that do not use the UI 2 host (games, SDL apps) are unchanged.

### Later, only if measurements ask for it: display planes

Composing into a compressed buffer on Cluster0 (ABGR8888 AFBC, rotate-270) instead of the linear primary saves about
0.7 ms GPU time a frame and memory bandwidth. It is not needed for 30 fps, and it changes plane use (primary,
Cluster0, Esmart0 for the tray), so it is a separate step with its own measurements.

## Milestones

| M | What | Exit check |
|---|---|---|
| 1 | Engine: placement, all images external, levels, goldens CPU = composed | Checks pass (glibc, static, musl, ABI, audit); bench shows no CPU regression |
| 2 | OS presenter; Home moved onto it | Home renders the same; render median within 1 ms of 13.9 ms; boot timing unchanged |
| 3 | Search, Settings, Apps, Starting on it; Search stops invalidating every frame | Search scroll: no 50 ms frames, median under 20 ms |
| 4 | System overlay (power dialog, task switcher) as a level | First frame and cross-fade no slower than today |
| 5 | App host: shared layers + picture handles; one first-party app moved | App scroll test holds 30 fps |
| 6 | Optional: Cluster0 AFBC output | Only on a measured gain and owner yes |

Milestones 1 to 4 are UI 2 2.8.0 with the OS build that carries it; milestone 5 is the next minor release. Each
milestone ends with a device measurement and the owner's review on the MP1.

## What stays out

- No new widgets or looks: components keep their appearance; only where their pixels are drawn changes.
- No GPU text rendering: text stays on the CPU (bitmap and coverage fonts), as the owner decided.
- Games and the direct-present path are untouched.

## Milestone 1 results (2026-12-15)

Engine changes as above, with two refinements found while building them:

- **Placement is a call, not a field.** `mp_ui_image` is embedded in `mp_ui_placed_picture`, which hosts receive in
  arrays, so growing it would break 2.7 hosts. `mp_ui_set_placement()` applies to the element declared last.
- **Fills under pictures go to the host.** A row or panel background under its art would otherwise start a level per
  row (the media list reached the 4-level limit). A plain fill with nothing of its level's UI under it is listed before
  the picture as a 1x1 image of its colour; the media list is now one level. Past `MP_UI_MAX_LEVELS` (4), an opaque
  picture that fills its box clears a hole (exact) and any other picture is painted by the CPU (exact, slower).

Checks: glibc 93/93, musl 93/93, static 95/95 (ABI, audit and every golden). New test `levels` composes a moving
script (selection, scroll, fades, a modal with art, art over text past the level limit) with one damage-only buffer per
level and compares each frame with the software render; mutating the engine (no level split) or the compositor (upper
levels dropped) makes it fail. Every one of the 43 golden scenes is now also composed with levels and matches its
software render within 3 per channel.

`mp-ui-bench --orientation 270` (arm64 container on the Mac, step + render per frame of the media list moving):

| Path | Median | p95 |
|---|---|---|
| Software, art painted by the CPU | 1.33 ms | 1.45 ms |
| Art composed by the host, 1 level | 0.06 ms | 0.08 ms |

The CPU cost of a moving list with art drops about 20 times; the device numbers come with milestone 2, when the OS
presenter uses this path.


## Milestone 6: not pursued (owner, 2026-12-16)

Cluster0 AFBC output was skipped. The plane study measured about 0.3 ms less GPU time per frame (3.61 vs 3.93 ms,
960x720 AFBC turned by Cluster0 against linear), and every screen and the app host already hold 30 fps after
milestone 5. The cost did not match: the CPU cannot write AFBC, so CPU and fallback frames would keep the primary
plane and the display would switch planes; screen capture reads the primary plane only; and the larger saving
(the UI layer on Esmart0, about 0.8 ms) collides with the tray, toasts, volume Hud and dialog fade already on that
plane. Revisit only if a measurement shows the GPU or memory bandwidth limiting a screen.
