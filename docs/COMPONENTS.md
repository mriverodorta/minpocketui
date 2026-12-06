# Components

Reference for the components in `<minpocket/ui/components.h>` (2.0.0-pre.3, `MP_UI_FEATURE_SETTINGS_COMPONENTS`).
The headers are authoritative; `examples/settings/screen.c` uses every component, and `tests/test-components.c`
drives them with actions.

All components are called inside the declare callback of `mp_ui_step()`. They are controlled: the screen owns the
value, passes a pointer, and the component changes it in response to input and returns `true` when it did. Each
component declares its own focus, actions and legends; dialogs live inside the component that opens them, so their
state follows it. Optional `*_props` structures start with `size` (0 is accepted for literals) and may be `NULL`.

## Input in one paragraph

The host feeds logical actions with `mp_ui_input()` (or maps evdev codes with `mp_ui_action_from_evdev()`). An action
goes to the focused element and bubbles to its ancestors until one that declared it with `mp_ui_handles()` takes it
(`mp_ui_took()`); bubbling stops at a modal layer. Directions nobody takes move focus by position. The legend bar
shows the nearest legend for each action along the focused path. Hold-to-repeat and the A/B swap belong to the
engine and the controls policy, never to a screen.

## Page

```c
MP_UI_PAGE(ui, "page", back_to, .title = "Display", .icon = MP_UI_ICON_MONITOR) {
  /* rows */
}
```

A column with a header (icon and title) and a vertically scrolling body. The page is a focus group: entering it
returns to the row focused last. When `back_to` is not 0, Back on the page focuses `back_to` (usually the rail).
`mp_ui_page_begin()` / `mp_ui_page_end()` are the same without the macro.

## Rail

```c
mp_ui_id page = mp_ui_id_child(mp_ui_id_of(ui, "content", 0), "page", 0);
mp_ui_rail(ui, "rail", &category, items, count, page);
```

A column of categories with icons. It is expanded, with labels, while one of its items has focus, and collapses to
icons when focus leaves; the width animates with the snappy spring. Selection follows focus. Accept focuses `content`;
Info opens the item's description when `info` is set. On the first declaration the selected item takes focus.
`mp_ui_id_child()` names an element that is declared later in the same callback.

## Rows

Every row is a focusable line with the setting's label on the left and its control on the right, highlighted while it
or its dialog has focus. `mp_ui_row_props`:

| Field | Meaning |
|---|---|
| `info` | Description shown by Info (Y) in an info dialog; without it the row has no Info legend |
| `value_text` | Text shown instead of the computed value (slider) |
| `disabled` | Shown muted; takes no actions |

| Call | Control | Actions |
|---|---|---|
| `mp_ui_slider_row(ui, key, label, &value, min, max, step, props)` | track, knob and percentage | Left/Right step; Accept "Change" edits in a dialog (Left/Right adjust, the second button applies) |
| `mp_ui_select_row(ui, key, label, &value, choices, count, props)` | label of the current choice | Left/Right cycle; Accept "Change" opens a choice dialog on the current value |
| `mp_ui_switch_row(ui, key, label, &on, props)` | switch | Accept "Toggle"; Left off, Right on |
| `mp_ui_nav_row(ui, key, label, value, props)` | optional value and `>` | Accept "Open"; returns `true` once when opened |
| `mp_ui_value_row(ui, key, label, value, props)` | read-only value | Info only |

## Dialogs

Dialogs are modal layers: a scrim dims everything below, the dialog fades in and out, focus stays inside until it
closes and then returns to the element that opened it. Each takes a `bool *open` that it clears when it closes.

| Call | Content | Closes on |
|---|---|---|
| `mp_ui_info_dialog(ui, key, &open, title, text)` | title, text and a Close legend; the width follows the text | Back, Accept or Info |
| `mp_ui_confirm_dialog(ui, key, &open, title, text, accept)` | title, text, Cancel and `accept` buttons; returns `true` when accepted | a button, or Back (cancel) |
| `mp_ui_choice_dialog(ui, key, &open, title, &value, choices, count)` | the choices, focus on the current one; returns `true` when the value changed | Accept on a choice, or Back |

## Toasts

```c
mp_ui_toast_post(ui, "toasts", &(mp_ui_toast){.type = MP_UI_TOAST_INFO, .message = "Screenshot saved."});
/* in the declare callback, last, at the root: */
mp_ui_toast_stack(ui, "toasts", NULL);
```

Short messages in the upper right corner, in a layer above the page and its dialogs (`MP_UI_LAYER_TOAST`). They never
take focus, so the page or the open dialog keeps its focus and actions. `mp_ui_toast_post()` can be called at any
time, also outside a declaration, for example from a host's event; the stack shows the toast on its next step.

- Types: `NEUTRAL`, `INFO`, `ALERT`, `WARNING`, `ERROR`. The type colours the accent bar and the glyph (`i`, `!`, `!`,
  `X`; none for neutral). A 32x32 alpha mask in `icon` replaces the glyph and is drawn in the accent colour.
- Text: up to 384 bytes, wrapped to at most six lines; a toast is as wide as its text, at most 3/5 of the screen.
- Queue: three shown, eight held. A toast equal to one already held (type, text and icon) is dropped, and a full
  queue refuses new ones (`mp_ui_toast_post()` returns `false`).
- Time: each stays 2 s for up to 16 characters, 25 ms more per character, at most 5 s (or `duration_ms`), counted
  from when it is first shown. It then fades out and the next one moves up. Between those moments the engine is idle:
  `mp_ui_step()` returns the time to the next change.
- `props.top` keeps space free above the stack, for example below a status bar; `mp_ui_toast_count()` and
  `mp_ui_toast_clear()` let a host know when the layer is empty or empty it at once.

## Hud

```c
mp_ui_hud(ui, "volume", &volume_shown, &(mp_ui_hud_props){.kind = MP_UI_HUD_VOLUME, .value = volume, .maximum = 100});
```

A level indicator for volume or brightness: the label, a track filled to the value, and the percentage, in a 380x54
panel 96 pixels from the left that slides down from the top edge. It is in the toast layer, so it never takes focus.
The host sets `*visible` when the level changes; the Hud clears it after `hide_after_ms` (2 s) without a change and
slides away. A new value restarts that time and moves the fill without sliding again. While it is simply shown the
engine is idle until it is due to hide.

## Legend bar

```c
mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
```

Shows, right-aligned and in the order Info, Secondary, Menu, Accept, Back, the legends of the actions the focused
element and its ancestors handle, each with the button glyph of the current controls policy. Declared outside a
dialog, it keeps showing the legends of the element that opened the dialog. `MP_UI_LEGEND_COMPACT` (the default)
sizes items to their text; `MP_UI_LEGEND_SLOTS` divides the `legend-slots` width equally, as settings pages do.

## Icons and glyphs

`mp_ui_icon(ui, key, icon, style)` draws one of the `mp_ui_icon_id` values in the inherited `fg` colour: Pixelarticons
(24 px) for categories and titles, and the original button glyphs (28 px) for legends. `mp_ui_action_glyph()` gives
the glyph for an action under the current policy.
