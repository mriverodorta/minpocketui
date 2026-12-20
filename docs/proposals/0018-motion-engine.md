# Proposal 0018: one motion engine for the whole system (2.20.0 and later)

Status: accepted by the owner 2026-12-19 ("Accept, start M1"), with the decisions under "Owner decisions". M1 (engine core) in 2.20.0; M2 (motion pictures) in progress. The renderer rule (CPU or GPU per frame) was added by the owner on 2026-12-19 after the device measurements below.

Owner brief (2026-12-19): an animation engine in the SDK for every subtle animation in the system, not only the Home
selector. It must cover:
- the colour cycling the Home menu tried;
- a different animation for each sidebar menu;
- animated selectors for any selected item instead of a flat fill;
- transitions from one place to another;
- whatever is designed later.

A switch in Settings turns animations on and off. The engine follows the best practices and standards for the best
result on MinPocket.

## Why

UI 2 already moves things, through `motion.h` (2.0.0-pre.3):
- colour transitions;
- fade in and out (presence);
- springs for layout numbers (`mp_ui_animate`);
- a reduced-motion switch.

All of that is painted by the CPU into the UI level, and proposal 0014 put pictures on the GPU and text and shapes on
the CPU. Nothing yet animates a picture, moves a whole level, or runs a loop while the user does nothing.

The color-cycling study (T167) shows what goes wrong without an engine. A stand-in drew 24 scenes into the display
buffer on the CPU at 30 fps:
- First version: about 20 ms per frame, so it ran at 20 fps.
- Tuned version: about 2.9 ms per frame, for one small selector only, and outside the presenter.

Every screen that wants motion would repeat that work and that mistake. The engine makes motion a declared property
that the presenter runs. Screens never paint frames themselves, and the engine, not the screen, decides whether the
CPU or the GPU draws a frame's motion (see "Where motion is drawn").

## Principles (the standards this follows)

1. **Animate what the compositor can do.** Opacity, position, scale and clip of a level or a picture are applied by
   the GPU at compose time. They never repaint a pixel on the CPU.
   - This is the same rule as the web's "animate transform and opacity only" and Android's and Core Animation's
     render-thread properties.
   - A CPU repaint of the UI level per frame is a bug (0014 already says so for `mp_ui_invalidate`).
   - Motion pictures (palette cycling and the effects) are the one exception with a choice: the engine draws them on
     the CPU or the GPU per frame by the rule in "Where motion is drawn". Either path draws only the motion
     pictures' own pixels; the UI level is not repainted.
2. **Time, not frames.** Every animation is a function of a monotonic time given to `mp_ui_step()`:
   - a dropped frame never slows the motion down;
   - a clock change never breaks it (owner rule: monotonic waits);
   - goldens can render any instant exactly.
3. **No frames when nothing moves.**
   - `mp_ui_step()` keeps returning `MP_UI_IDLE` when everything has settled.
   - Loops ask for frames only at the rate they need: 30 fps with smooth palette blends while the user is active,
     10 fps after a minute without input.
   - The GPU keeps its 1 s auto-off whenever nothing runs.
4. **One frame clock, vsync paced, 30 fps at most** on the MP1, as the presenter flips today. Every animation in a
   frame shares the same time.
5. **One switch, honoured everywhere.** Settings → Appearance → Animations, On or Off (owner):
   - **On:** ambient motion (palette cycling, selector animations, loops) plus all transitions.
   - **Off:** only the functional motion stays: scrolling through items (Home games, search results, lists), focus
     moves and page transitions. Ambient loops stand still on a designed still frame, so a still screen looks
     designed, not broken.

   Low battery forces Off until the battery is no longer low (owner).
6. **Ambient loops are polite.**
   - A loop runs only while its element is visible, focused where that applies, and the screen is on.
   - It pauses under a dialog and during a game.
   - After 1 minute without input it drops to 10 fps; the next input brings it back to 30 fps (owner).
7. **Declarative and themeable.**
   - Screens and themes name animations; they never write frame code.
   - An animation is data: a motion asset plus parameters. So each sidebar menu, theme or app can bring its own
     animation without new C.
8. **Budgeted and measured.**
   - Each animation kind has a CPU and GPU budget checked by the host bench and on the device.
   - Power is measured against the CPU baseline of T167. The proposal is judged by the watts, not by the looks alone.
9. **The cheaper renderer draws.** A small amount of motion costs less on the CPU, a large amount less on the GPU
   (measured, "Where motion is drawn"). The engine picks per frame; both paths give the same picture. Where there is
   no GPU (recovery, early boot), motion within the CPU budget still runs on the CPU and the rest shows its still
   frame.

## What the engine provides

### 1. Transitions: values that move once

These already exist and are kept: `style.transition`, `style.presence` and `mp_ui_animate()`.

Added:
- **Level and element transforms:** opacity, translate, scale and clip, animated by spring or by curve (duration plus
  standard easing: linear, ease-out, ease-in-out, emphasised). They are applied by the presenter's GPU compose, so
  moving a whole page costs no CPU paint.
- **Place-to-place transitions:**
  - push or slide between screens;
  - cross-fade;
  - shared element (a selected item grows into the page it opens: the Home game card into its details, for
    example).

  The presenter already keeps each level in its own buffer and can snapshot the frame (graphics 1.5.0). A transition
  composes the old and the new level with animated transforms. Neither level repaints while it moves.
- **Choreography:** sequence, parallel and stagger, so a list's rows can arrive one after another with one call.

### 2. Ambient loops: pictures that keep moving

These are "motion pictures": a picture element whose content changes over time on the GPU. The kinds are:

| Kind | How it works on the GPU | CPU per frame | Fits |
|---|---|---|---|
| Palette cycling (Ferrari style) | 8-bit index texture uploaded once; palette ranges rotate per step (a 256-colour strip, about 1 KB, re-uploaded per step); blend between steps in the shader for smooth 30 fps (owner) | rotate ranges, about 1 KB upload | selectors, sky, water, fire, glows |
| Flipbook | Frames of a sprite sheet in one texture; the frame index is a uniform | none | pixel-art icons, loaders, small characters |
| Parametric effects | A fixed, reviewed set of shader effects with parameters (shimmer sweep, breathing edge, scanline glow, gradient drift) | none | selector edges, highlights, focus |
| Layer transform loop | A transition that loops (bob, pulse, drift) | none | subtle icon motion |

Notes:
- The compositor already draws indexed pictures with a palette texture (mode 5 in the graphics worker), so palette
  cycling only adds palette ranges, a step clock and the step blend.
- Effects come from the engine's own reviewed list, with no app shaders. Each effect is a small branch of the existing
  picture shader, with the same precision and the same rotate-270 portrait mapping.
- The breathing, melting edge of the T167 designs becomes a mask effect: a fixed mask texture plus a threshold that
  moves with time. The 24 designs then run with zero CPU pixel work.

### 3. Motion assets

A motion asset is a file the engine loads like a picture:
- an index image, ranges and rate for palette cycling;
- or a sheet and timing for a flipbook;
- or an effect name and parameters;
- plus an optional mask and the still frame to use when animations are Off.

It is made by a host compiler in C (owner rule: SDK tools are C), from PNG frames or from an indexed PNG and a
small JSON range file. The T167 generators become the first users. The format is versioned, and checked on load like
`.mpa`.

### 4. Components and markup

- `mp_ui_motion_picture()` (or a `motion` prop on `mp_ui_picture`): places a motion asset in a box. It follows the
  layout like any picture.
- Selection art: lists, rails, cards and the Home sidebar get an optional `selection_motion` (a motion asset or an
  effect) drawn behind the focused item in place of the flat focus fill. It is set per item, so each sidebar menu can
  have its own.
- Markup (`layout.mpl`) gains the same fields, so a theme declares animations per screen and per item.
- Storybook stories play animations on a timeline. Goldens render fixed instants (t = 0, a middle step, the
  Off still).

### 5. Host and OS side

- The presenter (OS `present.c`, the app host) gets the motion list per frame from the engine:
  - picture handle;
  - kind;
  - time;
  - palette or frame;
  - transform.

  The GPU worker applies it. The CPU UI level is not repainted for motion.
- The OS keeps the Animations setting and passes it to every engine and app through the existing reduced-motion call
  (extended to three levels).
- Hardware overlay plane (option, measured first): a small looping picture could be drawn by the GPU into a small
  buffer on an overlay plane, so the display controller composes it and the full 960x720 compose stops. The overlay
  plane carries the tray and HUD today. This is only an experiment, kept if it saves measurable power.

## Where motion is drawn (owner, 2026-12-19)

**Rule.** For each frame the engine adds up the pixels of every motion picture that is moving (its on-screen box):
- **Up to 90,000 px** (about two 300x150 selectors, or four Home sidebar items of 288x68): the **CPU** draws them,
  only the pixels that change, straight into the frame. The GPU does no motion work, so it can sleep.
- **Above 90,000 px**, or when the CPU motion work of the last second averaged over **8 ms per frame**: the **GPU**
  draws them, all in the frame's one GPU job, through the presenter's partial frames.
- **Hysteresis:** the engine switches only when the area crosses the line by 20 % (CPU to GPU above 90,000 px, back
  to the CPU below 72,000 px), and at most once a second, so a list scrolling past the line does not flip back and
  forth.
- **GPU clock while motion runs: 400 MHz at most.** The OS caps the Mali at its 400 MHz operating point while
  ambient motion is on the GPU and restores the normal 800 MHz ceiling when it stops (games, RetroArch, video and
  screen transitions lift the cap while they run). The 400 MHz floor the launcher already sets stays.
- Screens and themes never choose; the rule lives in the engine and the presenter. Both paths render the same
  picture (the device check compares them pixel by pixel), so a switch is invisible.

**Why: measured on the MP1** (Mali-G52 at 400 MHz floor, battery only, brightness 11, 30 fps vsync, every run
1,800 frames on time; power is above the still screen of the same run):

| Scene | Animated px | CPU | GPU |
|---|---|---|---|
| One selector (geode, grove, marquee) | 45,000 | +27 to +36 mW | +52 to +90 mW |
| 8 sidebar items at once | 156,672 | +127 mW, 48 % of one core (15.5 ms per frame) | +181 mW uncapped (GPU ramped to ~613 MHz); **+150 mW capped at 400 MHz** (13.6 ms per frame, CPU idle) |

- A GPU job costs about 2 ms however little it draws (profiled: a plain fill alone 2.1 ms, the colour
  cycling 2.6-3.1 ms, an empty flush 0.01 ms). One draw per job instead of four, a one-pass shader and an overlay
  plane did not lower it. So a small picture is cheaper on the CPU.
- CPU work grows with the animated area: at 8 sidebar items it already takes half of one core (15.5 of every 33 ms)
  and would miss 30 fps at about twice that. The GPU's cost hardly grows with more motion and leaves the CPU free
  for Home, input, audio and game launches.
- The line sits between the two measured points: well below the 8-item load where the CPU is near its frame budget,
  and above one selector where the CPU is clearly cheaper. It is re-measured when the motion kinds or the renderer
  change.

## Measuring it

The T167 CPU stand-in run is the baseline:
- Home idle as it is now;
- the still selector;
- 24 scenes for 60 s each, with fps, CPU and battery power.

The same 24 scenes then run as motion pictures through the presenter on the GPU, with the same protocol: battery
only, Wi-Fi power save on, brightness 11. A kind is accepted when it holds 30 fps (or its own lower rate) and its
power is at or below the CPU baseline. The report gives both numbers per scene.

## Milestones

| M | What | Exit check |
|---|---|---|
| 1 | Engine core (library): one clock, curves and springs, sequence and stagger, the On/Off Animations setting, 30 → 10 fps after 1 min idle, idle when settled | Checks pass (glibc, static, musl, ABI, audit); goldens at fixed instants; no CPU regression in the bench |
| 2 | Motion pictures: palette cycling with smooth blends and the mask effect; motion asset format and C compiler; presenter and GPU worker side | The 24 T167 scenes on the GPU: 30 fps, power vs the CPU baseline per scene |
| 3 | Home sidebar first (owner): selection art on the rail, one animation per sidebar menu; Settings switch in the OS; low battery forces Off | Owner look on the MP1; Off shows the designed still frames; layout check 0 issues |
| 4 | Selection art on lists, rails and cards everywhere (2.21.0: `mp_ui_set_selection_motion()`, the comets highlight the owner picked: breathing fill + edge comets) | Layout check 0 issues; budgets in the bench |
| 5 | GPU transforms of levels and pictures; push, cross-fade and shared-element transitions | Screen change at 30 fps with no CPU repaint frames; first frame no slower than today |
| 6 | Flipbook, parametric effects, layer transform loops; Storybook timeline | Stories play; budgets in the bench |
| 7 | Optional: overlay-plane experiment | Done 2026-12-19: no power gain, not kept |

Each milestone ends with a device measurement and the owner's review. New public API goes into new map nodes, and
features are announced with `mp_ui_has()`.

## Owner decisions (2026-12-19)

1. Animations setting: On/Off. On = ambient animations (palette cycling, selector animations) plus transitions; Off =
   only the functional motion (scrolling through games, search results and lists, focus moves, page transitions).
2. Low battery forces Animations Off.
3. Ambient loops drop to 10 fps after 1 minute without input.
4. Palette cycling blends between steps for smooth 30 fps.
5. The Home sidebar comes first after the engine core.
6. Motion is drawn by the cheaper renderer: the CPU up to 90,000 animated px, the GPU above, with the GPU capped at
   400 MHz while ambient motion runs ("Where motion is drawn").

Still open: the default on a new device (On proposed).

## What stays out

- No app-supplied shaders and no scripting: effects come from the engine's reviewed list.
- No GPU text: text stays on the CPU, as decided in 0014.
- No video-style animations (decoded clips) in UI pictures. A clip is a media item for the media path, not motion.
- No CPU repaint of the UI level for motion: only motion pictures' own pixels are drawn, by the rule above.
