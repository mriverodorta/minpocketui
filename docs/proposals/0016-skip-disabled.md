# 0016: focus skips disabled items (2.10.0)

Status: accepted by the owner (2026-12-17) for release 2.10.0, request R23 of the MinPocket first-run wizard.

Until 2.9.0 a disabled row (switch, slider, select, nav, text field, date/time field, button) was documented as
"shown, focusable, but does not change". Up/Down stopped on it and the focus block made its muted label hard to read
(the wizard's Date and time page, where Date and Time are disabled while the time is set automatically). A List never
knew a row was disabled: only its ListItem did, for the rows in view. Markup collections already skipped disabled
items, so the SDK disagreed with itself. The owner: disabled items "should be skipped to the next available item; that
is a UI 2 SDK behaviour".

## Goal and exit

- A disabled item is shown dimmed and is never focused, by every component and by the engine.
- Exit: release 2.10.0 with `MP_UI_FEATURE_SKIP_DISABLED` (43), docs, the unit test `skip-disabled`, the steps example
  (a disabled network and disabled rows) and the golden `step-page-rows`.

## Design

- Rows and the button drop `MP_UI_FOCUSABLE` while `disabled`. The engine's spatial move already considers only
  focusable elements, so Up/Down land on the next enabled one; a focus request on a disabled row resolves to nothing
  and is ignored.
- Engine: when the focused element is still declared but no longer focusable, focus goes to the nearest focusable
  element of its layer, inside its innermost focus group when that group holds one: elements after it (below, or to
  the right on its line) first, nearest first, then those before it. Before, it went to the first element of the layer.
- `mp_ui_list_props.enabled` and `mp_ui_grid_props.enabled` (`mp_ui_enabled_fn`, with the row or cell callback's
  `user`, called for any index): moves, wrap and pages pass the refused rows or tiles, `*focused` is moved off one
  (next enabled, else the one before), Accept is never taken there, and with none enabled the element is not
  focusable. NULL keeps the old behaviour.
- Choice cards (proposal 0017) follow the rule from the start.

## Compatibility

SONAME `.so.2`, no new symbol, one appended field on each of `mp_ui_row_props`, `mp_ui_list_props` and
`mp_ui_grid_props` (zero = the old behaviour for the list and grid). The documented meaning of a row's `disabled`
changes from "focusable" to "skipped", which the compatibility rule otherwise forbids: the owner accepted this change
explicitly (2026-12-17). Apps tell with `mp_ui_has(MP_UI_FEATURE_SKIP_DISABLED)`. What is lost: a disabled row's Info
(Y) cannot be opened; screens say why a row is disabled on the screen instead.

## Also in 2.10.0: the accept legend of a row

`mp_ui_row_props.accept` (`MP_UI_FEATURE_ROW_ACCEPT`, 46) sets Accept's legend of a switch, slider, select or nav row;
NULL keeps its own word (Toggle, Change, Open). The wizard's last row "Next" is a nav row whose legend read "Open". An
action row kind was considered and not taken: a new symbol and look for what one appended field covers.
