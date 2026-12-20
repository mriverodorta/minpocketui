# Motion

UI 2's motion engine (proposal 0018). Motion is declared: a screen asks for a value at the current time and the
engine schedules the frames. Screens never run their own timers or paint frames themselves.

## Two kinds of motion

| Kind | What | Calls | Animations Off | Reduced motion |
|---|---|---|---|---|
| Functional | moves once, because something changed: colours, fades, sizes, positions, scrolling, an item arriving | `style.transition`, `style.presence`, `mp_ui_animate()` (spring), `mp_ui_tween()` (curve, delay) | runs | instant |
| Ambient | keeps moving while nothing changes: a selector's glow, palette cycling, a gentle loop | `mp_ui_loop()` | stands still on its still frame (phase 0) | stands still |

The Animations setting (`mp_ui_set_animations()`, Settings > Appearance, On by default) switches only ambient motion.
The OS also turns it Off while the battery is low. Reduced motion (`mp_ui_set_reduced_motion()`) makes everything
instant and is a separate setting.

## Time and frames

- Every value is a function of the time passed to `mp_ui_step()`. A late frame never slows motion down, and a test
  can render any instant exactly. `mp_ui_time_ms()` is the engine's clock: milliseconds since its first step.
- While functional motion moves, `mp_ui_step()` asks for 30 fps (33 ms).
- While an ambient loop is declared, it asks for the ambient rate: 30 fps, and 10 fps once no input came for the
  ambient idle time (`mp_ui_set_ambient_idle()`, 1 minute by default; 0 never drops). The next pressed input brings
  30 fps back.
- Once everything has settled and no loop is declared, `mp_ui_step()` returns `MP_UI_IDLE`. A screen with no
  motion costs no frames.

## Curves

`mp_ui_curve_at(curve, t)` gives the value at progress `t` (0 at the start, 1 at the end):

| Curve | Shape | Use |
|---|---|---|
| `MP_UI_CURVE_LINEAR` | constant speed | progress, loops |
| `MP_UI_CURVE_EASE_OUT` | fast start, gentle stop (cubic) | things arriving; the default |
| `MP_UI_CURVE_EASE_IN` | gentle start, fast end (cubic) | things leaving |
| `MP_UI_CURVE_EASE_IN_OUT` | gentle at both ends (cubic) | moving from one place to another |
| `MP_UI_CURVE_EMPHASIZED` | strong ease-out, long settle (quintic) | a selected item growing into its page |

Durations: 150-250 ms for small changes, 300-500 ms for things that cross the screen. Springs (`mp_ui_animate()`)
take their duration and bounce from the theme's motion tokens.

## Sequence and stagger

`mp_ui_tween(ui, key, index, target, delay_ms, duration_ms, curve)` starts `delay_ms` after its target changes.
Items that arrive one after another use `delay_ms = i * step`:

```c
for (unsigned i = 0; i < count; ++i) {
  float in = mp_ui_tween(ui, "row-in", i, shown ? 1.0f : 0.0f, 40u * i, 220, MP_UI_CURVE_EASE_OUT);
  /* use `in` for the row's offset or opacity */
}
```

A sequence is the same thing with the delays of the steps before. Changing the target while a value moves starts
from where it is.

## Ambient loops

```c
float phase = mp_ui_loop(ui, "glow", 0, 6000); /* 0 <= phase < 1, a 6 s loop */
```

The loop counts from the step it was first declared and wraps at its period. It costs frames only while it is
declared and Animations are On. Design its phase-0 frame as the still frame: that is what Animations Off shows.

## The selected item's highlight (2.21.0)

```c
mp_ui_set_selection_motion(ui, MP_UI_SELECTION_COMETS); /* MP_UI_FEATURE_SELECTION_MOTION */
```

With COMETS the highlight of the selected item moves (proposal 0018 M4): its colour breathes between a deeper and a
lighter tint every 2 s, a soft light drifts across it, and two comets run along its own edge, a lap every 4 s, their
tails fading into the highlight. Light highlights get deep blue comets, frames and dark ones white comets. It applies
to every element filled with `MP_UI_C_FOCUS_BG` (rows, list items, cards, keys, buttons) and to frames theme markup
shows on focus (`"border_when": "focused"`), with no change to screens. It is the highlight's own drawing, so the
item's text and icons stay on top, the insides of letters included. Each instant has fixed pixels (`mp_ui_time_ms()`
modulo 4 s), so goldens render any time. While one is on screen the engine asks for ambient frames: 30 fps, 10 fps
after the idle time; only the highlight's box is repainted. Animations Off and reduced motion show the plain fill.
PLAIN (the default) keeps the flat fill.

## What comes next (proposal 0018)

M1 (2.20.0) is the engine core above. Ambient loops still declare the screen again on each ambient frame. Motion
pictures (palette cycling and effects, M2; the engine draws them on the CPU or the GPU by the rule in proposal 0018, "Where motion is drawn") change only GPU parameters per frame and need no
declaration.
