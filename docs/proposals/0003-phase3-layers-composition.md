# Proposal 0003: phase 3, layers and composition

Status: **approved 2026-12-05** (owner: "yes i approve it"); milestones 1-3 done (results and notes below). Scope: roadmap phase 3 in `docs/DESIGN.md` §12 (layer cache, 2D-blitter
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
