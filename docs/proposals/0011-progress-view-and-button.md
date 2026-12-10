# 0011: a progress view and a button (2.5.0)

The MinPocket recovery restores the system on a screen of its own. The owner asked for it to be "a different window
with a progress bar and a percentage and labels", "centered on the screen instead of just text on the top". Today the
recovery builds that screen from loose text, `mp_ui_progress()` and a setting row ("Restart now" with `>` at its end):
it is a one-off layout, and a row is the wrong control for a single action that stands on its own. Both belong in UI 2,
where any app with a long task can use them: an OS update, a firmware flash, the first-boot setup, a large copy.

## Goal and exit

- A progress view: one call that draws the whole middle of a long-task screen, with a running, a done and a failed
  state.
- A button: one focusable action of its own width, not a list entry.
- Exit: release 2.5.0 with `MP_UI_FEATURE_BUTTON` (37) and `MP_UI_FEATURE_PROGRESS_VIEW` (38) and the symbol node
  `MINPOCKET_UI_2.5` (ABI check passes), docs in `docs/COMPONENTS.md`, an example, a headless test and goldens. The
  recovery then switches to the components in its own session.

## Design

### Button

```c
/* A button (2.5.0, MP_UI_FEATURE_BUTTON): its label in a box of its own width, for an action that is not a list
 * entry. Focusable; returns true once when Accept was pressed. props: size and disabled only; NULL is enabled. */
MP_UI_API bool mp_ui_button(mp_ui *ui, const char *key, const char *label, const mp_ui_row_props *props);
```

The box is a setting row high, its label at type `sm` with `sp_8` either side. Focused, it takes a row's focus colours
(filled); otherwise it is the surface colour with a 1-pixel border. Disabled, its label is muted and Accept is ignored.
Accept's legend is the label. The recovery session's draft is the starting point; the build checks the one test that
failed with it.

### Progress view

```c
typedef enum mp_ui_progress_state {
  MP_UI_PROGRESS_RUNNING = 0, /* the bar, the percentage and the hint */
  MP_UI_PROGRESS_DONE,        /* the message and the button */
  MP_UI_PROGRESS_FAILED,      /* the message in the danger colour and the button */
} mp_ui_progress_state;

typedef struct mp_ui_progress_view_props {
  uint32_t size;            /* sizeof(mp_ui_progress_view_props); 0 is accepted for literals */
  uint8_t state;            /* mp_ui_progress_state */
  const mp_ui_image *image; /* above the title, at its own size times the UI scale; NULL = none */
  const char *title;        /* the step ("Writing system"), or the result ("Restored") */
  const char *subtitle;     /* muted, under the title ("Version 0.1.0"); NULL = none */
  int percent;              /* 0-100, or < 0 for a busy bar; RUNNING only */
  const char *hint;         /* muted, under the percentage ("Keep the device on."); NULL = none */
  const char *message;      /* DONE and FAILED: what happened, what to do now; wraps */
  const char *action;       /* DONE and FAILED: the button's label; NULL = no button */
} mp_ui_progress_view_props;

/* Fills the space it is given and centres everything in it. Returns true once when the button was pressed. While
 * running it holds focus and takes no buttons (a task that cannot be stopped); when it ends focus moves to the button. */
MP_UI_API bool mp_ui_progress_view(mp_ui *ui, const char *key, const mp_ui_progress_view_props *props);
```

Layout, top to bottom, `sp_4` apart: the image; the title at `lg`; the subtitle at `sm`, muted; then a 560-pixel
column with either the bar (the existing `mp_ui_progress()`), the percentage at `2xl` and the hint, or the message and
the button. The screen keeps its own tray, legend bar and Back ("Done"): the view is only the middle.

### Restore confirmation

No new component: `mp_ui_action_dialog()` already has a message that wraps. The recovery puts the version there
("Version 0.1.0 (current). Replaces boot and system. Apps and data stay.") and keeps the title short ("Restore
version"), which is a change in the recovery only (mockup 4).

## Mockups (2026-12-10)

Drawn with UI 2's public API, tokens and fonts; the two new parts are drawn by hand in a scratch program, and the brand
mark is cut from the recovery's own render. The tray is left out.

1. Running: brand mark, "Writing system", "Version 0.1.0", the bar, "62%" at `2xl`, "Keep the device on."
2. Done: "Restored", "Restart to use it.", the focused button "Restart now"; legends A Restart, B Done.
3. Failed: "Not restored", the message in the danger colour, the button "Back to recovery".
4. The restore dialog with the version in its message (existing component).
5. The button focused, not focused and disabled, above today's setting row.

### Owner decision on the mockups (2026-12-10)

The owner approved the running, done and failed mockups (1-3) and asked to build 2.5.0 and make it available on the
system for other apps. So: one release with both components; a failed restore keeps the picture, with the message in
red; today's thin bar; the button as drawn.

### As built (2026-12-10)

- `src/components/progress-view.c`, `mp_ui_button()` in `src/components/rows.c`, API in `components.h`, features 37
  and 38, node `MINPOCKET_UI_2.5`.
- Focus moves only when the state changes (kept in the state store), so a dialog over the view keeps its focus.
- A host changes the state outside a declaration and must call `mp_ui_invalidate()`, as for every component.

## Tests

- `tests/test-button.c`: Accept presses the focused button once, a disabled one never answers, its width is its own.
- `tests/test-progress-view.c`: running ignores Accept and Back and keeps focus; done and failed move focus to the
  button and return true once on Accept; no button when `action` is NULL; a busy bar when `percent < 0`.
- Goldens: the three states at 960x720 (or smaller, under the 1 MiB cap).
- The ABI check with the new node.

## Order of work

1. Owner approves the mockups and answers below.
2. Library: components, API, docs, example, tests, goldens; local commits; renders for the owner.
3. Release 2.5.0: a local commit; tag and push on the owner's yes. The recovery session then uses the components.

## Questions for the owner

1. One release, 2.5.0, with both components (proposed)?
2. Failed state: the same brand mark with the message in red (mockup 3), or a warning picture in place of the mark?
3. The bar: today's thin bar (mockups), or a thicker one for this view only?
4. The button: filled when focused, outlined otherwise (mockup 5)?
