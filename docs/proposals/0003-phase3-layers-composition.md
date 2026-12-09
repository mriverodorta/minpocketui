# Proposal 0003: phase 3, layers and composition

Status: **done 2026-12-05** (approved: "yes i approve it"; milestones 1-7 and the follow-up, results and notes below). Scope: roadmap phase 3 in `docs/DESIGN.md` §12 (layer cache, 2D-blitter
blit/rotate path, overlay plane for system HUD and toasts), with the design in §6.3-6.7. Like 0001 and 0002, the API
shape and the order of work are reviewed before anything is built.

## Why this phase starts with the present path

Phase 2's device run (proposal 0002, "Device results") showed where a frame's cost goes on the MP1: the app renders
its damage in well under a millisecond, but each present costs the system about 20 ms of CPU. The MP1 panel is mounted
portrait (720x960 scanout) while apps draw landscape (960x720), and a present of a non-emulator app rotates the
whole frame into the scanout buffer one pixel at a time, whatever changed. Emulators already take a faster path (a
NEON transpose into a staging buffer, then row copies). Every animation frame pays the full price, which is why the
settings example used 28 % less app CPU than v1 but about 16 % more system CPU while navigating.

So phase 3 measures the ways a frame can reach the panel first, picks the cheapest per case from measurement, and only
then builds the layer cache on top of it. A layer cache that saves rasterising but still pays 20 ms to present would
not change the result.

## Goal and exit

Frames reach the panel at a cost that grows with what changed, not with the screen size; cached layers move, fade and
scroll as blits; system surfaces can sit on their own display plane.

Exit, measured on the MP1:
- the settings example's navigation power A/B against v1 (the phase 2 test, same script): system CPU at least as good
  as v1, app CPU no worse than in phase 2;
- an animating frame on the cached-layer path within the §6.7 budget (≤ 8 ms CPU at 30 fps), and idle unchanged;
- pixel identity with the headless renders, as in phase 2;
- layer memory within budget (≤ 16 MB) and reported by the perf HUD.

## Order of work

Each milestone ends with tests and goldens, and the ones marked *device* with an MP1 measurement.

1. **Present-path cost table (device).** One small benchmark on the MP1 for a full 960x720 frame and for typical
   damage (a focus move, a value change, a dialog fade), timing each candidate way of getting landscape pixels into the
   portrait scanout:
   - today's per-pixel rotate (the baseline);
   - the NEON transpose the emulator path uses, full frame and damage only;
   - rendering directly in portrait (the renderer writes rotated pixels, so the system only copies rows);
   - the RGA rotating a dmabuf through its V4L2 mem2mem interface, with job setup measured separately, and with and
     without the extra copy that the current RGA import path needs;
   - a hardware plane that scans out the app buffer with rotation, if the display controller offers it for the plane
     types available (to be checked, not assumed).
   The result is a table of fixed cost and cost per pixel for each path, which sets the thresholds the engine uses.
2. **Oriented render targets.** `mp_ui_target` gains an orientation (0/90/180/270). The renderer draws into a rotated
   buffer directly, and `mp_ui_render()` reports damage in both logical and target coordinates. Goldens for each
   orientation; the headless output in logical orientation stays byte-identical.
3. **Damage-aware presents (OS, separate change).** The app client sends its damage rectangles with each present, and
   the system composes only those (plus what it draws itself, such as the status bar) into the scanout buffer, using
   the path milestone 1 picked. This is a change in the MinPocket OS and its SDK, not in this library: it follows the
   OS's own SDK release rules (a new symbol-version node, the old present keeps working), and the OS speed test runs
   before it ships.
4. **Layer cache in the engine.** A style flag marks a repaint boundary: the subtree renders into a cached offscreen
   buffer and is re-rasterised only when it is damaged. Offset, opacity and clip on a cached layer are compositor
   properties, so moving, fading or scrolling it is a blit. A layer is cached only after it has been stable for a few
   frames; memory is capped with LRU eviction; the perf HUD shows layer count, memory and hit rate. The first users
   are the ones phase 2 animates: the rail's width change, dialog presence and the scrim.
5. **Composition backends.** The CPU compositor comes first and is always available. The RGA backend does fills,
   copies of cached layers, blends and rotation in batched jobs (one per layer or rectangle, never per glyph), and is
   chosen per operation from the cost table; small operations below its setup cost stay on the CPU. The desktop SDL
   and headless backends are unchanged and remain the reference for goldens.
6. **Overlay plane (device).** A system surface (a toast or the HUD) on its own display plane over an app or a game,
   so the frame below is never touched. The volume indicator already does this over games; this milestone makes it
   a general path the system session can use, and phase 4 builds Toast and Hud on it.
7. **Device run.** The settings example again, now with cached layers and damage-aware presents: navigation and idle
   power A/B against v1, an animating-frame budget check, the pixel comparison, and the layer memory figure.

## API sketch

Names are not final; the headers are the reference once approved. C, size-first structs, no backend types in the
public headers.

```c
/* render.h: the target's pixels are stored rotated relative to the UI's logical size. */
typedef enum mp_ui_orientation { MP_UI_ORIENT_0 = 0, MP_UI_ORIENT_90, MP_UI_ORIENT_180, MP_UI_ORIENT_270 }
    mp_ui_orientation;
typedef struct mp_ui_target {
  uint32_t size;
  uint32_t *pixels;
  int width, height, stride; /* of the buffer as stored */
  unsigned age;
  uint8_t orientation;       /* new in this phase; 0 keeps today's behaviour */
} mp_ui_target;

/* style.h: a repaint boundary. */
.cache = MP_UI_CACHE_AUTO,   /* cached once stable; offset/opacity/clip animate as blits */

/* run.h: layer figures added to the statistics the perf HUD shows. */
typedef struct mp_ui_stats { /* ... */ uint32_t layers, layer_bytes, layer_hits, layer_misses; } mp_ui_stats;
```

The backend that does the blits is not chosen by screens or apps. The host passes the device's capabilities once
(for example an RGA handle), and the engine picks per operation.

## What stays out

- Replacing the OS's own Settings or Home with UI 2 (a later decision).
- Toast, Hud and other overlay components (phase 4); this phase only provides the plane path they use.
- GPU composition: used only if milestone 1 shows the blitter cannot do a job or is slower, as §6.5 says.

## Questions for review

1. Measure the present paths first (milestone 1), before building the layer cache?
2. Damage-aware presents need a change in the OS launcher and its SDK (milestone 3). Do it within this phase, or keep
   phase 3 inside this library and present through the existing path?
3. A small change outside this proposal would help all existing v1 apps now: give non-emulator apps the NEON
   transpose that emulators already use. Should that go ahead as a separate OS task?

## Milestone 1 results (MP1, 2026-12-05)

Destination: a 720x960 DRM dumb buffer of the scanout's pitch, never shown; 40 repeats, medians; every result checked
against the reference rotation.

| Path | full 960x720 | row 704x56 | value 160x40 | dialog 560x300 |
|---|---|---|---|---|
| Per-pixel rotate (today's app present) | 9.93 ms | 0.49 ms | 0.073 ms | 2.54 ms |
| NEON transpose via cached staging (today's emulator path) | 13.30 | 0.52 | 0.041 | 2.94 |
| NEON transpose straight into the buffer | 12.07 | 0.21 | 0.034 | 2.29 |
| Row copies of a portrait frame | 1.98 | 0.12 | 0.005 | 0.73 |
| RGA rotate, wall time | 1.75 | 0.41 | 0.29 | 0.72 |
| RGA rotate, CPU time of the caller | 0.24 | 0.27 | 0.26 | 0.18 |

- Writing into scanout memory dominates: a NEON transpose is slower than the scalar loop for a full frame there.
- A frame drawn in portrait needs only row copies, about 5x cheaper than any CPU rotation.
- The RGA (V4L2 mem2mem, the scanout buffer imported as dmabuf, crop and compose for damage) rotates a full frame for
  0.24 ms of CPU. Each job has about 0.26 ms of fixed CPU cost, so damage below about 40,000 pixels is cheaper on the
  CPU.
- One overlay plane advertises 90/270 rotation (the primary plane and the other overlay do not). Whether it accepts
  a linear buffer rotated has to be tested by the display owner with an atomic test commit.

Consequences for the next milestones: oriented targets (milestone 2) are worth doing, since they turn rotation into
copies; damage-aware presents (milestone 3) use the CPU below the threshold and the RGA above it; the rotating plane
is tried before the RGA for full-screen app frames.

## Milestone 2 notes (2.0.0-pre.4)

`mp_ui_target` gained `orientation` as sketched, appended after `age`. The engine paints the damaged area into an
internal upright buffer (allocated on the first oriented render, one output-sized buffer) and copies those rectangles
rotated into the target, so every drawing primitive stays row-based. `mp_ui_render()` keeps reporting damage in the
UI's coordinates; `mp_ui_target_rect()` maps a rectangle to the buffer's, rather than a second output array. Tests
check each orientation against the upright render, full and incremental with double buffering, that only pixels
inside the mapped damage change, and that an older struct means upright. On a desktop the rotated copy adds about
0.5 ms to a full 960x720 repaint and little to small damage; the MP1 figure comes with milestone 3, when the OS
presents a portrait buffer.

## Milestone 3 results (MP1, 2026-12-05)

The OS side shipped in MinPocket SDK 1.14.0: `mp_client_present_damage()` sends up to eight changed rectangles and a
portrait flag with a present (the old present keeps working), and the system copies only the changed area when
nothing else on screen changed. The settings example on the device renders with `MP_UI_ORIENT_270` and presents its
damage. On battery, 120 s windows, against the v1 example and against the phase 2 path (the same app presenting
whole landscape frames):

| | v1 | UI 2, portrait + damage | UI 2, phase 2 path |
|---|---|---|---|
| Navigation power | 2297-2309 mW | 2158-2175 mW | 2376 mW |
| Idle power | 1947-1953 mW | 1945-1961 mW | 1970 mW |
| System CPU busy while navigating | 8.6-9.1 % | 6.9-7.3 % | 9.2-10.4 % |
| App CPU, 20 s of navigation | 1020-1110 ms | 1760-1830 ms | 550-640 ms |
| System (launcher) CPU, 20 s of navigation | 4940-5170 ms | 2430-2500 ms | 5310-6080 ms |

- Navigation now costs about 6 % less power than v1 and 9 % less than in phase 2; idle is unchanged. The OS speed test
  is unchanged, and the device output stays pixel-identical to the headless renders, including after rapid input.
- System CPU is better than v1, so that exit condition is met. App CPU is not: the rotation moved from the system
  into the app (about 4 ms per present for this screen's damage), although the system saves more than the app
  spends. Milestone 4 should paint oriented damage without the upright pass or rotate it in blocks, and measure again.

### Follow-up: the app's CPU (2026-12-05)

The app's extra CPU had three causes. The engine painted oriented damage twice: upright first, then a rotated copy.
The device host then copied the canvas into its surface buffer, which in portrait means many short rows. The damage
history also counted steps that changed nothing, so a buffer rendered directly after a few idle wakeups was
repainted whole. Fixed in 2.0.0-pre.4: oriented targets are painted in place (every fill and image pixel lands at its
turned position), and the history keeps the last 8 steps that changed something. The host now renders straight into
its two surface buffers, each with its own age.

Measured on the MP1 with the same binary switching between both paths:

| | v1 | UI 2, portrait in place | UI 2, phase 2 path |
|---|---|---|---|
| Navigation power | 2280 mW | 2121-2124 mW | 2330 mW |
| App CPU, 20 s of navigation, 1.8 GHz fixed | | 360-370 ms | 410 ms |
| System CPU, same | | 1290-1310 ms | 3915 ms |
| App CPU, 20 s of navigation, default governor | 1040 ms | 880-900 ms | 600-640 ms |

At a fixed clock the app now uses less CPU than on the phase 2 path. Under the default governor it still shows more
CPU time, because the cores run at a lower clock once the system is no longer busy. Power, which is what counts, is
7 % below v1 and 9 % below phase 2 while navigating. Idle power is unchanged.

Rotation hardware is used only where it measures better. The RGA stays a candidate for apps that present whole
landscape frames. UI 2 apps do not rotate at all.

## Milestone 4 results (MP1, 2026-12-05)

The layer cache is implemented as specified: `style.cache`, buffers turned like the target, damage inside each layer,
group opacity for fades, moves as copies, 16 layers and 16 MiB with least-recently-composed eviction, and the figures
in `mp_ui_stats` and the perf HUD. Whenever nothing fades, the pixels equal painting directly (test `layers`, upright,
90 and 270, incremental renders against full ones, and the budget).

Each animation of the settings example was timed per frame on the device (static profiler, the device host's portrait
double buffers, 10 rounds, default governor). Mean and worst frame, step plus render:

| Animation | before (pre.4 milestone 3) | exact NEON blending | blending + cached dialog | blending + cached page and rail | blending + cached root and dialog |
|---|---|---|---|---|---|
| Rail collapses | 3.05 / 13.99 ms | 3.09 / 14.54 | 3.10 / 13.33 | 3.41 / 7.34 | 3.23 / 16.99 |
| Focus down | 0.87 / 1.04 | 0.91 / 1.06 | 0.89 / 1.11 | 1.05 / 3.91 | 0.93 / 1.14 |
| Dialog fades in | 9.90 / 12.78 | 6.13 / 7.98 | 7.55 / 8.86 | 8.70 / 9.89 | 8.13 / 12.22 |
| Dialog fades out | 8.89 / 11.42 | 5.73 / 7.55 | 5.60 / 8.85 | 6.35 / 10.50 | 5.82 / 9.03 |
| Focus up (scrolls) | 1.14 / 3.18 | 1.19 / 3.20 | 1.18 / 3.13 | 2.60 / 3.89 | 2.60 / 3.45 |

(The worst rail frame is the first one, while the governor raises the clock.)

- The fade was dominated by blending: a full-screen translucent fill cost 6.0 ms. Exact two-channel arithmetic and a
  NEON path make it 2.1 ms (an opaque fill is 0.86 ms, a full-screen copy 0.92 ms), which brings the dialog fade
  within the 8 ms budget without any cache.
- Composing a cached layer costs more than painting this SDK's screens directly: they are flat fills and a little
  1-bit text, which repaint at close to copy speed, while a layer adds its copy (1.9 ms for a full-screen opaque layer,
  4.3 ms at partial opacity) on top. Every caching variant measured slower than direct painting.
- So the cache stays available for content that is expensive to paint (images, dense text, scaled artwork), where a
  copy replaces real work, and no SDK component or example turns it on. A component can opt in once a measurement
  shows a gain.

## Milestone 5 results: composition backends

The CPU compositor is the backend; it now blends with NEON where the CPU has it, and every path gives identical
pixels. The RGA backend is not built, for three measured or checked reasons:

- The RGA driver of the device's kernel (mainline V4L2 mem2mem, checked in the Linux 7.3.1 sources) only copies,
  rotates, scales and converts: alpha blending is switched off in the driver and it has no fill mode. Fills and
  blends, which are all of this UI's composition work, cannot run there.
- Copies and rotation are not needed by UI 2 apps: they render portrait in place (milestone 2), and milestone 4 found
  cached layers slower than painting for the SDK's screens.
- An app's surface is shared memory, not a dmabuf the RGA can import; each job also costs about 0.26 ms of CPU
  (milestone 1), more than a CPU copy below about 40,000 pixels.

Cost table the engine works from (MP1, full 960x720 portrait frame): opaque fill 0.86 ms, translucent fill 2.1 ms,
copy 0.92 ms, layer composition 1.9 ms opaque and 4.3 ms translucent; RGA rotate 0.24 ms CPU plus about 0.26 ms
fixed per job. The RGA remains the candidate for rotating whole landscape frames of v1 apps in the OS, as decided for
milestone 3.

## Milestone 6 results: overlay plane (MP1, 2026-12-05)

The OS launcher now has a general overlay path: `mp1_display_overlay_show()`, `_hide()` and `_visible()` put a system
surface (opaque XRGB or premultiplied ARGB, any size up to the screen, cropped at every edge) on a DRM overlay plane
of the CRTC. The plane and its buffers belong to whichever DRM file is master: the launcher's own over Home and apps,
the game's while a game owns the display, and surfaces are hidden on every focus change. Moving a surface does not
repaint it. The volume indicator over Home and apps uses it, so the frame below it is no longer redrawn; over games
RetroArch's own volume panel is unchanged.

What the device showed:
- The MP1's display controller offers two overlay planes, but only one (Esmart, id 41) takes linear buffers; the other
  is a Cluster window that accepts AFBC only and rejects linear buffers with EINVAL. The path therefore requires the
  format with the linear modifier in the plane's `IN_FORMATS`, and a hidden surface gives its plane up to a visible one.
  Two system surfaces cannot be on planes at the same time: while one holds the plane, the volume indicator is drawn
  into the frame and moves back to the plane when it next appears.
- Over a game, nonblocking atomic updates fail with EBUSY because RetroArch always has a flip pending; after 8 tries
  the path uses the legacy plane update, which works.
- Checks over Home, the UI 2 example and a running GBA game: a translucent test surface shown, moved and hidden; the volume
  indicator raised and lowered (volume unchanged); scanout captures of the primary plane show the frame untouched
  under both surfaces (0 pixels differ in the indicator area); the in-frame fallback works while the test surface is
  up. OS speed test unchanged (Home median 676 ms against 671 ms for the previous build; boot to game 2160 ms).

For phase 4, Toast and Hud can build on this, with one rule from the hardware: one overlay surface at a time, and the
system decides which one owns the plane.

## Milestone 7: device run (MP1, 2026-12-05)

Settings example at 2.0.0-pre.4 (portrait in place, damage-aware presents, layer cache off by default) against the v1
workspace example, on battery, backlight 18, 120 s windows, rounds UI 2 / v1 / UI 2 / v1:

| | v1 | UI 2 |
|---|---|---|
| Navigation power | 1914 / 1917 mW | 1751 / 1762 mW |
| Idle power | 1557 / 1544 mW | 1566 / 1547 mW |
| System CPU busy while navigating | 8.9 / 9.2 % | 6.1 / 6.4 % |
| System (launcher) CPU, 20 s of navigation | 5090 / 5170 ms | 2450 / 2480 ms |
| App CPU, 20 s of navigation, default governor | 1020 / 1020 ms | 890 / 910 ms |

(Absolute power is lower than in milestone 3 because the backlight runs on the new 35-step scale; compare within
the table.)

- Navigation costs 8.3 % less power than v1; idle is the same within noise.
- Pixels: the rail, content, choice dialog and info screens, and the content screen after 20 rapid navigation pairs,
  are identical to the headless renders (0 pixels differ below the status bar).
- Layer memory: 0 bytes, since no component turns the cache on (milestone 4); the counters are in `mp_ui_stats` and the
  host's stats line.

Exit check:
- System CPU better than v1: met (6.1-6.4 % against 8.9-9.2 %).
- App CPU no worse than in phase 2: met at a fixed clock (milestone 3 follow-up: 360-370 ms against 410 ms). Under the
  default governor it reads higher than on the phase 2 path, because the cores clock lower when the system is less busy;
  power is what that trade buys.
- Animating frame within 8 ms at 30 fps: met for the mean of every animation (worst mean 6.1 ms, the dialog fade).
  The first frame of the rail collapse took up to 14.5 ms; the follow-up below found the cause outside the renderer
  and fixed it in the MinPocket SDK.
- Pixel identity: met.
- Layer memory within 16 MB and reported: met (0 bytes in use; counters reported).

Phase 3 is complete.

### Follow-up: the first rail frame (2026-12-05)

Timed frame by frame on the MP1, the rail collapse costs 3.1-3.3 ms in every round except the first, whose first
frame took 7.8 ms (6.5 ms at a fixed top clock). The extra time is not the rail: an app draws into two 2.7 MB
buffers in turn, and the first write to each fresh buffer page-faults it in, about 3.5 ms per buffer, once per
process. The very first frame pays it for one buffer and the first animation frame for the other; the rest is the
governor raising the clock. With both buffers touched beforehand, that frame renders in 3.3-3.5 ms like the others.

The MinPocket SDK now handles it for every app (SDK 1.14.0-r2): after an app's first present, while the system
shows that frame, the client faults the other buffer in. On the device, an app's surface has both buffers resident
right after start (5400 kB, against 2700 kB before), and the OS speed test is unchanged. Every animation of the
settings example now meets the 8 ms budget from its first frame.
