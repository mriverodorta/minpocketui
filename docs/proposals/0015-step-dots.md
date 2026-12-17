# 0015: step dots (2.9.0)

Status: built 2026-12-17 for the MinPocket first-run wizard (request R22); released in 2.9.0 once the owner says yes.

The first-run wizard of MinPocket OS (a loading page, then Welcome, Wi-Fi, Date and time, Updates, Where to run, All
set) needs to show where the user is in the sequence, and its loading page needs to say "working" without a progress
value. The owner chose the look from mockups: a row of small squares bottom left, on the line of the legend bar, the
current one a wider bar in the accent colour; on the loading page three such squares under the title with the lit one
moving. Nothing in UI 2 draws this today (the Progress bar's busy mode is a full-width sweep, the Spinner a 3x3 ring),
and a wizard must not build it from loose boxes, so it becomes a component any app with a short sequence can use.

## Goal and exit

- One component, two modes: steps (where am I) and busy (working).
- Exit: release 2.9.0 with `MP_UI_FEATURE_STEP_DOTS` (42) and the symbol node `MINPOCKET_UI_2.9` (ABI check passes),
  docs in `docs/COMPONENTS.md`, the example `examples/steps`, a unit test and the golden `step-dots`.

## Design

```c
typedef enum mp_ui_step_dots_mode {
  MP_UI_STEP_DOTS_STEPS = 0, /* count dots, current lit; a change of current slides the bar */
  MP_UI_STEP_DOTS_BUSY,      /* three dots, the lit one moving 1-2-3 every 400 ms; still with reduced motion */
} mp_ui_step_dots_mode;

typedef struct mp_ui_step_dots_props {
  uint32_t size;   /* sizeof(mp_ui_step_dots_props); 0 is accepted for literals */
  uint8_t mode;    /* mp_ui_step_dots_mode */
  uint8_t count;   /* STEPS: how many dots; 0 draws nothing */
  uint8_t current; /* STEPS: the lit dot, 0-based (clamped to count - 1) */
} mp_ui_step_dots_props;

MP_UI_API void mp_ui_step_dots(mp_ui *ui, const char *key, const mp_ui_step_dots_props *props);
```

- Look: squares of `sp_3` (12) with `sp_4` (16) between them; the lit one is `sp_3 + sp_1.5` (18) wide. Plain dots
  take the track colour, the lit bar the accent colour (Storm: `#414868` and cyan `#7dcfff`), as in the mockups.
- Steps: when `current` changes, the lit slot widens and the one it leaves narrows while the accent bar slides between
  them over the theme's base duration (167 ms), eased out (cubic). With reduced motion it jumps.
- Busy: three dots; the lit one is `(time / 400 ms) mod 3`, so it moves 1-2-3-1 at a steady pace that says nothing
  about progress. The engine wakes once per step. With reduced motion the middle dot stays lit and nothing wakes.
- Never focusable, no input, no labels, no legend.
- Placement is the host's, as for every other component: the wizard puts the dots in its footer row, left of the
  legend bar, so they share its line; the loading page puts the busy dots in the centred column under its title. The
  request's sketch had an anchor field for the corner; a footer row does the same without a second way to place
  things, and keeps the dots on the legend bar's line whatever its padding.

## Not in this

- Labels, tapping or focusing a dot, more than one lit dot, a progress value. A timezone picker (the wizard uses a
  plain select list).
