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

Hold gestures belong to components too: `mp_ui_action_down(ui, action, &since_us)` tells whether a button is held
and since when, and a component that asks is declared again when the button is released, so long presses, holds that
repeat and chords need no timers in the host. Hosts feed every button they have, including Select, L2 and R2
(`MP_UI_ACT_SELECT`, `MP_UI_ACT_L2`, `MP_UI_ACT_R2`; mapped by `mp_ui_action_from_evdev()`).

## Page

```c
MP_UI_PAGE(ui, "page", back_to, .title = "Display", .icon = MP_UI_ICON_MONITOR) {
  /* rows */
}
```

A column with a header (icon and title) and a vertically scrolling body. The page is a focus group: entering it
returns to the row focused last. When `back_to` is not 0, Back on the page focuses `back_to` (usually the rail).
`mp_ui_page_begin()` / `mp_ui_page_end()` are the same without the macro.

Up/Down stay inside the page and wrap: Down on the last row goes to the top row, Up on the top row to the last one;
they never leave the page for the rail (2.6.0, `MP_UI_FEATURE_FOCUS_WRAP`). A row that handles Up/Down itself, such as
a list, keeps them. Any container can do the same with `.focus = MP_UI_FOCUS_WRAP`.

## Rail

```c
mp_ui_id page = mp_ui_id_child(mp_ui_id_of(ui, "content", 0), "page", 0);
mp_ui_rail(ui, "rail", &category, items, count, page);
```

A column of categories with icons. It is expanded, with labels, while one of its items has focus, and collapses to
icons when focus leaves; the width animates with the snappy spring. Selection follows focus. Accept focuses `content`;
Info opens the item's description when `info` is set. On the first declaration the selected item takes focus.
Up/Down wrap: Down on the last item goes to the first, Up on the first to the last (2.6.0).
`mp_ui_id_child()` names an element that is declared later in the same callback.

With few categories, `mp_ui_rail_with(ui, "rail", &category, items, count, page, &(mp_ui_rail_props){.list = true})`
keeps each item one row high, listed from the top (2.3.0, `MP_UI_FEATURE_RAIL_LIST`).

## Rows

Every row is a focusable line with the setting's label on the left and its control on the right, highlighted while it
or its dialog has focus. `mp_ui_row_props`:

| Field | Meaning |
|---|---|
| `info` | Description shown by Info (Y) in an info dialog; without it the row has no Info legend |
| `value_text` | Text shown instead of the computed value (slider) |
| `disabled` | Shown muted; takes no actions. 2.10.0: never focused (see below) |
| `accept` | 2.10.0: Accept's legend in place of the row's own word (`"Next"` on a nav row that moves on); NULL = the word in the table below |

| Call | Control | Actions |
|---|---|---|
| `mp_ui_slider_row(ui, key, label, &value, min, max, step, props)` | track, knob and percentage | Left/Right step; Accept "Change" edits in a dialog (Left/Right adjust, the second button applies) |
| `mp_ui_select_row(ui, key, label, &value, choices, count, props)` | label of the current choice | Left/Right cycle; Accept "Change" opens a choice dialog on the current value |
| `mp_ui_switch_row(ui, key, label, &on, props)` | switch | Accept "Toggle"; Left off, Right on |
| `mp_ui_nav_row(ui, key, label, value, props)` | optional value and `>` | Accept "Open"; returns `true` once when opened |
| `mp_ui_value_row(ui, key, label, value, props)` | read-only value | Info only |
| `mp_ui_usage_row(ui, key, label, value, percent, props)` | read-only value, a full-width bar under it | Info only |

**Disabled items are skipped (2.10.0, `MP_UI_FEATURE_SKIP_DISABLED`, proposal 0016).** A disabled row, field or button
is not focusable: Up/Down go past it to the next enabled element, a focus request on it is refused, and when the
focused one becomes disabled focus moves to the nearest enabled element in its focus group (after it first, then
before it) instead of the first element of the screen. A disabled row's Info can no longer be opened, so say on the
screen why it is disabled. Before 2.10.0 a disabled row was focusable. Lists and grids learn which rows or tiles are
disabled from `props.enabled` (below); `mp_ui_list_item_props.disabled` only dims.

## Usage row (2.19.0)

```c
mp_ui_usage_row(ui, "games", "Games card", "82.1 of 119 GB", 69, NULL);
mp_ui_usage_row(ui, "system", "System", "1.9 of 2.0 GB", 95, NULL);
```

Space used on a card, a partition or a quota (`MP_UI_FEATURE_USAGE_ROW`; owner's sketch A, T167): a value row with the
amount on the right, and under it a bar as wide as the row, filled to `percent` (clamped to 0-100). The row is a
value row under the same key, so it is focused, given Info and disabled the same way; the bar is the box `(key, 1)`
right after it in the same parent and takes no focus. Put the numbers in `value` ("82.1 of 119 GB"); the bar only
shows the share.

## Button (2.5.0)

```c
if (mp_ui_button(ui, "restart", "Restart now", NULL))
  restart();
```

One action that stands on its own, not an entry of a list (use `mp_ui_nav_row()` there). The box is a setting row high
and as wide as its label; focused it takes a row's focus colours, otherwise the surface colour with a 1-pixel border.
Accept's legend is the label. `props.disabled` mutes it and ignores Accept; the other row props are not used.

## Progress view (2.5.0)

```c
bool done = job.finished, failed = job.error != NULL;
if (mp_ui_progress_view(ui, "restore", &(mp_ui_progress_view_props){
        .state = !done ? MP_UI_PROGRESS_RUNNING : failed ? MP_UI_PROGRESS_FAILED : MP_UI_PROGRESS_DONE,
        .image = &brand, .title = done ? (failed ? "Not restored" : "Restored") : job.step,
        .subtitle = "Version 0.1.0", .percent = job.percent, .hint = "Keep the device on.",
        .message = failed ? job.error : "Restart to use it.", .action = "Restart now"}))
  restart();
```

The middle of a screen for a long task, centred in the space it is given (proposal 0011): the picture at its own
size, the title at type `lg`, the subtitle muted; then, while running, the Progress bar in a 560-pixel column, the
percentage at `2xl` (none for a busy bar, `percent < 0`) and the hint; when done or failed, the message (in the danger
colour when failed; a word wider than the column, such as a path, breaks between letters since 2.21.1) and a Button. While running the view holds focus and takes no buttons, so Back and the rest go to
the screen (a task that cannot be stopped declares nothing for them). When the state changes, focus moves once: to the
button when there is one, otherwise to the view, so a dialog opened over it keeps its focus. The screen keeps its
tray, its legend bar and its own Back ("Done"). The host changes `state` and `percent` outside a declaration, so it
calls `mp_ui_invalidate()` after each change. The settings example's System page has a pretend update.

## Step dots (2.9.0)

```c
/* A page of a five-step sequence: the dots left of the legend bar, on one line. */
MP_UI_ROW(ui, "footer", .w = MP_UI_GROW(1), .align = MP_UI_ALIGN_CENTER) {
  mp_ui_step_dots(ui, "steps", &(mp_ui_step_dots_props){.count = 5, .current = page});
  MP_UI_BOX(ui, "space", .w = MP_UI_GROW(1)) {}
  mp_ui_legend_bar(ui, "legend", NULL);
}
/* A loading page: "working", not progress, under its title. */
mp_ui_step_dots(ui, "busy", &(mp_ui_step_dots_props){.mode = MP_UI_STEP_DOTS_BUSY});
```

A row of small squares (proposal 0015). In steps mode there are `count` dots and the one at `current` is a wider bar
in the accent colour, the others the track colour; when the host changes `current` (and calls `mp_ui_invalidate()`)
the bar slides to the new dot over the base duration, eased out, or jumps with reduced motion. In busy mode there are
three dots and the lit one moves 1-2-3 every 400 ms; it says only that something is working, and with reduced motion
the middle dot stays lit. Sizes come from the space scale (dot `sp_3`, gap `sp_4`, bar `sp_3 + sp_1.5`). The dots are
never focusable and take no buttons; the engine wakes only while the bar slides or for the next busy step. The host
places them: in the footer row left of the legend bar, or centred under a title. The step page (2.10.0) places both
for a wizard.

## Choice cards (2.10.0)

```c
static const mp_ui_choice_card where[] = {
    {.icon = MP_UI_ICON_SD_CARD, .title = "Run from card", .lines = {"Stay on the SD card", "Device unchanged"},
     .tag = "Recommended"},
    {.icon = MP_UI_ICON_HANDHELD, .title = "Install", .lines = {"Copy to the device", "Backup first"},
     .tag = "Coming soon", .disabled = true}};
if (mp_ui_choice_cards(ui, "where", where, 2, &model->where, NULL))
  choose(model, model->where);
```

A centred row of 2 to 4 cards for a choice a screen asks once (proposal 0017). A card has a picture
(`image`, with `image_focused` drawn instead on the focused card) or an `icon` (48 pixels), a title at `md`, up to two
lines at `sm` in the info colour and a tag at `sm` (each one line with an ellipsis). The focused card is the light block
(focus colours, all its text in the focus foreground); the others are the surface colour; a disabled card has its
text in the subtle colour and is never focused. The row is one focusable element that keeps `*focused`, as the List:
Left/Right move between the enabled cards and stop at the ends, Up/Down are the engine's spatial move, Accept
(legend `props.accept`, default "Choose") returns `true`. Since 2.11.0 the cards are flexible: they share the row's
width equally (a gap between) and are as tall as their content, all as tall as the tallest since 2.21.1 (their
content starts at the top, so pictures and titles line up); `props.edge` > 0 still gives squares of that side.
(2.10.0 measured a square side from the last layout, which in a scrolling body kept the frame before's size.) More
than four choices belong in a list.

Short texts only (owner, 2.17.0). Every text is one line that ends in dots when it is longer, and with four cards
the dots come early ("Run...", "Ins..."), which reads badly. Write texts that fit the number of cards; a choice that
needs more words belongs in a list. Measured in a step page's body at 960x720 (Monogram is monospaced: 24 px a
character at `md`, 18 at `sm`):

| Cards | Title (`md`) | Line or tag (`sm`) |
|---|---|---|
| 2 | 15 characters | 21 characters |
| 3 | 9 characters | 12 characters |
| 4 | 6 characters | 8 characters |

## Step page (2.10.0)

```c
mp_ui_step_event ev;
MP_UI_STEP_PAGE(ui, "where", ev, .title = "Where to run", .icon = MP_UI_ICON_GAMEPAD, .body = true, .steps = 4,
                .step = 3, .back = "Back") {
  if (mp_ui_choice_cards(ui, "cards", where, 2, &model->where, NULL))
    next(model);
}
if (ev == MP_UI_STEP_BACK)
  previous(model);
```

A full-screen page of a short sequence (a first-run wizard, an installer; proposal 0017), the same layout for every
page:

- a header when `icon` or `icon_image` is set: the icon (info colour, as tall as the title's capitals and centred on
  them since 2.13.0; or the picture at its size) and the
  title at `lg` in the info colour;
- a centred column: `logo` (not with a body), the title when there is no header, busy step dots (`busy`), `picture` (or, since 2.13.0,
  `picture_icon`: a UI 2 icon drawn 192 pixels square in the colour role `picture_tone`, as a done check),
  `lines` (each with a `type` of `sm`, `md`, `lg`, `xl` or `2xl` and a colour role `tone`; the first `lines_beside`
  of them side by side in one row, as a clock and its date, since 2.11.0), and `status` (small, subtle);
- with `body`, whatever the screen declares between begin and end (a List, settings rows, choice cards) under the
  column; without it the column is centred on the page;
- a footer with step dots (`steps`, `step`) on the left and the legend bar on the right.

Since 2.11.0 the page is a fixed frame: the header stays at the top and the footer at the bottom, and the column and
the body share the space between them, which clips, so nothing can push the footer or leave the screen. The body is
one scrolling region (`MP_UI_SCROLL_Y`, with its scrollbar) that takes all the height left under the column and keeps
the focused element in view: any number of rows fit. Keep the column short when there is a body (a picture and two
lines at most); a column taller than the space is cut, never pushed. (2.10.0 let a long body grow the page past the
screen and took the footer with it.)

`mp_ui_step_page_begin()` returns the action the page took: Accept, Back and Info are taken on the page when their
legend is set, so a body element that takes an action itself (a list row with its own Accept, a card) wins and the rest
reach the page. The page is a focus group that wraps Up/Down (`MP_UI_FOCUS_WRAP`). It holds focus itself while its
body has nothing focusable; when something appears there (a network list after a scan) focus moves into it, and when
it goes focus comes back to the page. Give each page its own key, so a new page starts on its own first item.
`mp_ui_page` stays the Settings page (header and scrolling rows); a long task's `mp_ui_progress_view` can be a step
page's body. The steps example (`examples/steps`) is the first-run sequence built with it.

## Layout check (2.11.0)

```c
mp_ui_layout_issue issues[8];
int n = mp_ui_layout_issues(ui, issues, 8); /* after a step: 0 = everything fits */
```

`mp_ui_layout_issues()` reads the last layout and returns how many elements do not fit (writing the first `max`):

- `MP_UI_LAYOUT_OUTSIDE_SCREEN`: what an element shows (inside every clipping or scrolling ancestor) leaves the
  output, such as a footer pushed off the screen; only the outermost such element is reported;
- `MP_UI_LAYOUT_OUTSIDE_PARENT`: it sticks out of a parent that draws a box (fill, border, picture) and neither clips
  nor scrolls;
- `MP_UI_LAYOUT_OVERLAP`: it covers an earlier sibling in the flow (content run into a footer);
- `MP_UI_LAYOUT_ICON_TEXT` (2.13.0): an icon (`MP_UI_ICON_*`) beside one line of text in a row is not as tall as the
  text's capitals or not centred on them, within a pixel (see Icon beside text);
- `MP_UI_LAYOUT_TEXT_CUT` (2.15.0, `MP_UI_FEATURE_TEXT_CUT`): one line of text without an ellipsis that the layout made
  narrower than its letters, cut mid-letter by a clipping or scrolling ancestor. Give it `MP_UI_OVERFLOW_ELLIPSIS` or
  more room (`.shrink` when it is meant to be clipped, as the search input's query). Since 2.15.0 such letters count
  at their whole width for the other kinds too, so a line run into its neighbour is an overlap.

"What it shows" is its box when it draws one, the letters of a text (not the line spacing above and below them), or
else what its children show; empty boxes and spacers never count, nor does content scrolled or clipped out of sight,
nor elements placed by position, in a stack or in a layer over another. Each issue has the element's path of keys
from the root (`page/middle/body/r5`, an index after `#`). With the environment variable `MP_UI_LAYOUT_CHECK=1` every
step that lays out logs the issues to stderr when they change (`mp-ui layout: ...`, or `mp-ui layout: ok`);
`MP_UI_LAYOUT_CHECK=abort` aborts after logging, for tests and for checking every state of an OS screen on the
device; `MP_UI_LAYOUT_CHECK=dump` also logs every element with its box. The golden scenes and the example runs of the
test suite fail on any issue.

## Dialogs

Dialogs are modal layers: a scrim dims everything below, the dialog fades in and out, focus stays inside until it
closes and then returns to the element that opened it. Each takes a `bool *open` that it clears when it closes.

| Call | Content | Closes on |
|---|---|---|
| `mp_ui_info_dialog(ui, key, &open, title, text)` | title, text and a Close legend; the width follows the text | Back, Accept or Info |
| `mp_ui_confirm_dialog(ui, key, &open, title, text, accept)` | title, text, Cancel and `accept` buttons; returns `true` when accepted | a button, or Back (cancel) |
| `mp_ui_choice_dialog(ui, key, &open, title, &value, choices, count)` | the choices, focus on the current one; returns `true` when the value changed | Accept on a choice, or Back |

### Action dialog

```c
int c = mp_ui_action_dialog(ui, "power", &power_open, &(mp_ui_action_dialog_props){
    .title = "Power", .message = "Choose a power action.", .accept = "Power off", .alternate = "Restart",
    .back = "Cancel", .pending = busy, .backdrop = &(mp_ui_backdrop_props){.source = &last_frame}});
```

A dialog with up to three actions, as the MinPocket power dialog: a title, a message of up to eight lines and the
legends of its actions in a 600 px panel (narrower screens leave 24 px each side). Accept (A) and Secondary (X)
return `MP_UI_DIALOG_ACCEPT` or `MP_UI_DIALOG_ALTERNATE` and leave it open, so the caller can set `pending` and change
the message while the action runs; Back (B) closes it and returns `MP_UI_DIALOG_BACK`. A NULL label hides its legend
and ignores its button. While `pending` is set the legends are hidden and every button is held but ignored, so
nothing reaches the page below. With `backdrop` the dialog sits over a Backdrop instead of a scrim.

## Task switcher

```c
int a = mp_ui_task_switcher(ui, "tasks", &open, &selected, tasks, count, &(mp_ui_task_switcher_props){
    .accept = "Switch", .close = "Close", .stop = "Stop job", .force = "Force close", .back = "Back",
    .select_held = select_down, .backdrop = &backdrop});
```

The open applications as a row of 80 px cells, as the MinPocket task manager: the selected task's name (with its
`status` in parentheses) above, a 56 px icon per cell (its visible part scaled by whole multiples when it fits,
otherwise the title's initial), and a frame on the selected cell. The panel is 600 px wide, 760 px when `stop` or
`force` is set; when there are more tasks than fit, it shows the page holding the selection, with a bar on each side
that has more. Left/Up and Right/Down move with wraparound. The results are `MP_UI_TASK_SWITCH` (A), `CLOSE` (X),
`STOP` (Y), `FORCE` (X while the host reports SELECT held in `select_held`) and `BACK` (B, which also closes it); the
others leave it open. Each task enables Close, Stop and Force with `MP_UI_TASK_CLOSABLE`, `STOPPABLE` and
`FORCEABLE`, and can rename or hide (`""`) its Accept label; the legends follow the selected task.

## Backdrop

```c
mp_ui_backdrop(ui, "backdrop", &(mp_ui_backdrop_props){.source = &screen_below, .blur = 6});
```

The screen below a modal, as one opaque image: the source's copy at once, then from the next step a crossfade to a
blurred copy (a two-pass box blur of radius `blur`, 6 by default) over 500 ms, or straight to it with reduced motion.
The crossfade is composed from the cached copies, so a renderer that writes into uncached scanout memory never reads
it back; with a backdrop the dialog fades, not the whole layer. It fills its parent. The copies are made once, when
the source's pixels, size or `generation` change, so the caller can reuse or free its buffer afterwards; they are
freed a second after the backdrop is last declared. The action dialog and the task switcher take one in
`props.backdrop`, which replaces the scrim and the dim. On the MP1 the blur of 960x720 takes about 15 ms and each
crossfade step a few milliseconds.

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

## StatusBar (2.0.0-pre.26)

```c
const mp_ui_status_item items[] = {
    {.key = "battery", .text = "87%", .reserve = "100%", .icon = &battery_icon, .reserved = 1, .visible = 1},
    {.key = "wifi", .icon = &wifi_icon, .reserved = 1, .visible = wifi_on},
    {.key = "clock", .text = "12:34", .reserved = 1, .visible = 1},
    {.key = "copy", .text = "Copying 3/9", .visible = copying},
};
mp_ui_status_bar(ui, "tray", items, 4, NULL);
```

The system tray: a row at the top right, 10 pixels from the top and right edges, with no background. Reserved items
(battery, Wi-Fi, clock) stay at the right in the caller's order and keep the width of their widest text (`reserve`), so a
changing value never moves a neighbour. Extra items (background tasks, app items, readouts) go to their left, the newest
leftmost; the newest get space first, and the row keeps within `max_width` (640): an older item that no longer fits waits
hidden until space frees. An item that appears or goes slides in or out by its own width over `transition_ms` (800 ms,
out-cubic), clipped; `reduced_motion` makes it appear at once. While nothing moves the engine is idle.

Text is MD in `fg`; `MP_UI_STATUS_TONE_ALERT` draws it in `danger` and `_SELECTED` in `accent`. Its cap height is
centred on the icon row, and each slot keeps the font's descender rows below that row. The host draws the icons (an
image each, at its own size, right of the text) and decides glyphs and blinking: the component only lays them out. The
MinPocket launcher declares it on its own display plane and redraws it only when an item changes.

Glyph items (2.0.0-pre.27, `MP_UI_FEATURE_STATUS_GLYPHS`): an item without an image sets `glyph` to an icon id, which is
drawn in the item's tone colour in a `glyph_size` square (30 by default), centred on the row. The tray icons are
`MP_UI_ICON_TASK`, `_DOWNLOAD`, `_WARNING`, `_HEADPHONE` and `_VOLUME_X`:

```c
{.key = "copy", .text = "42%", .glyph = MP_UI_ICON_TASK, .visible = 1},
{.key = "audio", .glyph = MP_UI_ICON_VOLUME_X, .tone = MP_UI_STATUS_TONE_SELECTED, .visible = muted},
```

Meters (2.0.0-pre.30, `MP_UI_FEATURE_STATUS_METERS`): an item without an image sets `meter` to
`MP_UI_STATUS_METER_BATTERY` or `_WIFI` and UI 2 draws that Pixelarticons art at `glyph_size` (a battery glyph + 8
wide, Wi-Fi glyph + 2) from `meter_level` (0-3 bars or arcs), `meter_state` (`NORMAL`; `ALERT` and `BLANK` for the
battery; `JOINING` with `meter_stage` 0-4 and `OFFLINE` for Wi-Fi) in `meter_palette`, the theme's 13 icon colours
(NULL = Storm). The host decides each moment's level, blink and fade step. The meter is painted at render from the
item and its palette, so keep both valid until the next declaration (a static or host-owned array).

```c
static mp_ui_status_item tray[2];
tray[0] = (mp_ui_status_item){.key = "battery", .text = "80%", .reserve = "100%", .reserved = 1, .visible = 1,
                              .meter = MP_UI_STATUS_METER_BATTERY, .meter_level = 3, .meter_palette = palette};
tray[1] = (mp_ui_status_item){.key = "wifi", .reserved = 1, .visible = 1, .meter = MP_UI_STATUS_METER_WIFI,
                              .meter_level = 2, .meter_palette = palette};
mp_ui_status_bar(ui, "tray", tray, 2, &(mp_ui_status_bar_props){.glyph_size = 42});
```

## BatteryMeter (2.14.0)

The tray's battery on its own, for a screen about the battery such as the charging screen
(`MP_UI_FEATURE_BATTERY_METER`). It draws the same Pixelarticons art as the status bar's battery meter, at 48 logical
pixels times `scale` (0 = 1), nearest-neighbour, so it stays the tray's pixel art at any whole size. `level` is the
filled bars (0-3), `state` is `MP_UI_STATUS_METER_NORMAL`, `_ALERT` (all of it in the danger colour) or `_BLANK`
(nothing drawn; the meter keeps its place, the off half of a blink), and `palette` the theme's 13 icon colours as the
tray gets them (NULL = Storm). The host decides each moment's level and blink, as it does for the tray. The art is
painted at render from props, so keep props and palette valid until the next declaration.

```c
static mp_ui_battery_meter_props meter;
meter = (mp_ui_battery_meter_props){.size = sizeof meter, .level = bars, .scale = 4, .palette = icon_palette};
mp_ui_battery_meter(ui, "battery", &meter);
```

`examples/charging` is a charging screen built from it (bars stepping up while charging, the danger blink when the
battery is too low).

## Setting row (2.0.0-pre.28)

```c
mp_ui_setting_row(ui, "row", "Brightness",
                  &(mp_ui_setting_row_props){.kind = MP_UI_SETTING_ROW_SLIDER, .value = 50, .maximum = 100,
                                             .focused = selected});
```

A settings row drawn from a state the host gives: value, nav (value and chevron), switch, slider or select. It is not
focusable and reads no input; it fills its box. Use it where something else holds focus and handles the keys, such as a
markup `setting` node inside a row collection (the host's `component` callback passes the item's focused state). An
optional `note` (with its own colour) sits before the value. Screens with their own focus use the slider, select,
switch, nav and value rows instead.

Since 2.0.0-pre.29 (`MP_UI_FEATURE_SETTING_GLYPHS`) a value or select row can show an icon id as its value
(`.value_glyph = MP_UI_GLYPH_L2`), for button assignments, and `mp_ui_choice_dialog_glyphs()` puts an icon id before
each choice:

```c
static const uint16_t glyphs[] = {MP_UI_GLYPH_X, MP_UI_GLYPH_Y, MP_UI_GLYPH_L2};
if (mp_ui_choice_dialog_glyphs(ui, "button", &open, "Delete", &value, buttons, glyphs, 3))
  apply(value);
```

## Legend bar

```c
mp_ui_legend_bar(ui, "legend", &(mp_ui_legend_props){.layout = MP_UI_LEGEND_SLOTS});
```

Shows, right-aligned and in the order Left/Right (one "Browse" item with both glyphs, 2.0.0-pre.7), Select, Info,
Secondary, Menu, Accept, Back, L1, R1, L2, R2, the legends of the actions the focused
element and its ancestors handle, each with the button glyph of the current controls policy. Declared outside a
dialog, it keeps showing the legends of the element that opened the dialog. `MP_UI_LEGEND_COMPACT` (the default)
sizes items to their text; `MP_UI_LEGEND_SLOTS` divides the `legend-slots` width equally, as settings pages do. `MP_UI_LEGEND_INLINE`
(2.0.0-pre.8) sizes the bar to its content and centres glyphs and labels on one line, for strips that set their own
padding (the image viewer, drawers).

## TextField and Keyboard

```c
static char name[64] = "Pocket";
if (mp_ui_text_field(ui, "name", "Name", name, sizeof(name),
                     &(mp_ui_text_field_props){.title = "Rename folder", .confirm = "Save"}))
  rename_folder(name); /* committed */
```

A settings row whose value is the text (`'*'` per character for `MP_UI_TEXT_PASSWORD` and `MP_UI_TEXT_PIN`, the
`placeholder` while it is empty), at most the `field` size token wide (400 px since 2.0.0-pre.13; longer values end
in "..."). Accept opens the Keyboard, MinPocket's PocketKeys, as a modal layer: the text in a
panel near the top with its title and label, and a 716 px dock of keys at the bottom over a light dim of the page. The
legends name Start by `confirm` ("Done") and, since 2.7.0, B by `cancel` ("Cancel").
Start commits (after `validate`, whose message keeps the keyboard open and is shown under the text), B cancels, and
focus returns to the row. The text buffer is written only on commit; at most 255 bytes of UTF-8.

The keyboard behaves as PocketKeys does today:

- Keys: the D-pad moves between keys (rows wrap; Up and Down keep the nearest column), A types, L and R cycle lower
  case, upper case, numbers and symbols, R2 types a space, X deletes and repeats while held (after 375 ms, every
  65 ms). A PIN field shows the number pad only.
- Accents: holding A for 400 ms on a letter opens its accents (or punctuation on the period key) above the key;
  Left/Right pick and A types one, B closes the picker. A tap types the letter when A is released.
- Suggestions: after a letter, four likely next letters appear around the focused key; a direction highlights one and
  A types it; the same direction twice within 280 ms moves between keys instead. None in passwords.
- Text: a tap of L2 moves focus between the keys and the text, where Left/Right move the cursor (twice quickly: a
  word) and X deletes a word. Holding L2 for 300 ms selects with Left/Right; A copies, Y cuts, B pastes and X
  deletes the selection. The clipboard is the engine's and lasts until it is destroyed; copy and cut are off in
  passwords and PINs. "Copied", "Cut" and "Pasted" show under the text for 1.5 s.
- Select: a tap opens five pages of help (Left/Right turn them, B closes); in a password, holding it 300 ms shows the
  text until it is released.

One keyboard is open at a time. Its text is erased from memory when it closes and when the engine is destroyed.

## Date and time picker (2.4.0)

```c
static mp_ui_datetime now = {2026, 12, 10, 14, 5}; /* the app's value; UI 2 never reads a clock */
mp_ui_datetime_props when = {.size = sizeof(when), .min = {2026, 12, 1}, .max = {2099, 12, 31, 23, 59}};
when.mode = MP_UI_DATETIME_DATE;
if (mp_ui_datetime_field(ui, "date", "Date", &now, &when))
  set_clock(&now); /* committed */
when.mode = MP_UI_DATETIME_TIME;
when.hour12 = !clock_24h;
if (mp_ui_datetime_field(ui, "time", "Time", &now, &when))
  set_clock(&now);
```

`MP_UI_FEATURE_DATETIME`. A date or a time entered field by field, in two separate pickers: a date picker (year,
month, day) and a time picker (hour and minute, plus AM/PM with `hour12`). Each edits only its part of the
`mp_ui_datetime` and keeps the rest; there is no combined picker. The value is a plain struct (proleptic Gregorian,
24-hour, no seconds and no time zone): the app converts it and sets its clock.

- `mp_ui_datetime_field`: a settings row whose value is `mp_ui_datetime_format`'s text ("2026-12-10", "14:05" or
  "2:05 PM"). Accept opens the picker; it returns true once, when committed. `disabled` shows the row without opening.
- `mp_ui_datetime_dialog`: the picker without a row, while `*open`; commit and cancel clear `*open`. A host that sets
  `*open` itself calls `mp_ui_invalidate()` so the next frame shows it.
- The picker is a modal panel (700 px) with the title, the fields, a message line and the legends. Each field shows
  its value in a box at type `lg`, the selected one in the accent colours, with the values one step up and down at
  type `sm` above and below it. Boxes size to the text face.
- Left/Right move between fields and stop at the ends. Up selects the value shown above (one less), Down the one
  below (one more), repeating while held; values wrap inside their field without carrying (59 minutes -> 00; December
  -> January of the same year). The day follows the month's length, leap years included.
- `min`/`max` (all zero = 1970-01-01 00:00 .. 9999-12-31 23:59): the year wraps between them and the value is clamped
  into them on open and on every step, so the picker never shows a value it would refuse. A time is bounded only on
  the range's first and last day. At the range's edge a field that cannot move shows no neighbour.
- A or Start commits after `validate`, whose message (one line, 39 bytes) keeps the picker open; a step clears it.
  B cancels and leaves the value untouched. Focus returns to the row.

## Collections (2.0.0-pre.6)

`MP_UI_FEATURE_COLLECTIONS`: List, ListItem, EmptyState, Progress and Spinner, for long collections and work in
progress (proposal 0005, milestone 2). `tests/test-collections.c` drives them; the `collections` golden shows them.

### List and ListItem

```c
static void row(mp_ui *ui, unsigned index, void *user) {
  const folder *f = user;
  mp_ui_list_item(ui, &(mp_ui_list_item_props){.icon = f->entries[index].icon,
                                                .title = f->entries[index].name, .detail = f->entries[index].size,
                                                .selected = f->entries[index].marked});
}

static void actions(mp_ui *ui, unsigned focused, void *user) {
  mp_ui_handles(ui, MP_UI_ACT_SECONDARY, "Mark");
  if (mp_ui_took(ui, MP_UI_ACT_SECONDARY))
    toggle_mark(user, focused);
}

/* in the declare callback */
if (mp_ui_list(ui, "files", f->count, &f->focused, row, f,
               &(mp_ui_list_props){.accept = "Open", .actions = actions, .actions_user = f,
                                   .empty = &(mp_ui_empty_state_props){.title = "Empty folder"}}))
  open_entry(f, f->focused);
```

The list is one focusable element; the screen owns the focused row's index. Only the rows that fit are declared:
`row()` is called for the visible indices, inside a row box the list has opened and lit, so 5,000 entries cost the
same as 50 (the test measures a step with both). The list scrolls by whole rows to keep the focused one in view, and
draws a 2-pixel scrollbar when not every row fits.

- Up and Down move, repeating while held. On the first and last row they are left to the screen, so focus can move
  to whatever is above or below; `wrap` makes them go round instead. `pages` makes L1/R1 (`MP_UI_LIST_PAGES_SHOULDERS`, or `true`) or L2/R2
  (`MP_UI_LIST_PAGES_TRIGGERS`, for a two-pane screen whose shoulders pick the pane) move by the rows that fit.
- `scroll_titles` makes Left/Right scroll the focused row's ListItem title two characters at a time, stopping once
  its end is in view (Left then comes back at once); the scroll starts over on another row or when focus leaves the
  list. Left/Right then stay with the list instead of moving focus to a neighbour.
- `accept` sets Accept's legend and makes `mp_ui_list()` return `true` when it is pressed on a row. Other actions on
  the focused row (mark, an actions menu) are declared by `actions`, which runs while the list element is open.
- Rows are `row_height` tall (`MP_UI_SZ_ROW_LIST`, 39 pixels, the v1 file manager's rows) with `gap` between them.
  The focused row shows the focus colours and a 2-pixel accent mark on its left while the list has focus, and a
  quieter surface colour when focus is elsewhere (the other pane of a two-pane screen).
- The list lays itself out once before it declares rows: on its very first frame it is empty for one step and asks
  to be declared again at once.
- With `count` 0 the list shows `empty`, an EmptyState, in its place.
- 2.10.0: `enabled(index, user)` (with the row callback's `user`) says which rows can be focused. Up/Down and pages
  go past the others, `*focused` is moved off one (to the next enabled row, else the one before), and Accept is never
  taken there; with no enabled row the list is not focusable. Without it every row can be focused.

`mp_ui_menu_dialog()` shows a list of commands (Places, Actions) in the choice dialog's look. It opens on the choice
whose value is `*value` (the first one when none matches) and returns `true` for every pick, also of the choice it
opened on, with the picked value in `*value`; B closes it without a pick. `mp_ui_choice_dialog()` is the same list
for a setting and returns `true` only when the pick changed `*value`.

`mp_ui_list_item()` is the usual row content: an icon (or a small image fitted into the icon cell), the title on one
line with an ellipsis, and a detail on the right. `selected` marks the row for multi-select (a check and the accent
colour); the selection itself belongs to the screen. A row callback may declare anything else instead.

### EmptyState

```c
mp_ui_empty_state(ui, "none", &(mp_ui_empty_state_props){.icon = MP_UI_ICON_ALBUM, .title = "No screenshots yet",
                                                          .hint = "Press M + R1 to save the screen."});
```

An icon, a title and a hint that wraps, centred in the space it is given.

### Progress and Spinner

```c
mp_ui_progress(ui, "copy", percent, NULL);  /* 0-100 */
mp_ui_progress(ui, "scan", -1, NULL);       /* busy */
mp_ui_spinner(ui, "wait", NULL);
```

Progress is a bar with the slider track's height: filled to `percent`, or, with a negative percent, a quarter-width
segment that sweeps from one end to the other and back every 1.2 s. The style may set its width. The Spinner is eight
6-pixel cells around a square with one lit cell going round, ten steps a second (`style.fg` colours the lit cell).
Both ask the engine for their next frame themselves (about 30 a second while busy, ten for the spinner) and need
nothing from the host; a determinate bar is idle until its value changes. With reduced motion the busy segment stays
in the middle; the spinner keeps stepping, since it is the only sign that work goes on.

### Screen and Pane

```c
mp_ui_screen_begin(ui, "screen", &(mp_ui_screen_props){.title = "File Manager"});
mp_ui_pane_begin(ui, "left", &(mp_ui_pane_props){.title = "Primary storage", .glyph = MP_UI_GLYPH_L,
                                                 .active = active == 0});
mp_ui_list(ui, "list", count, &focused, row, model, &(mp_ui_list_props){.accept = "Open", .stripes = true});
mp_ui_pane_end(ui, "12 items   2 GiB free");
/* the right pane likewise */
mp_ui_screen_end(ui, path_or_notice);
```

The Screen is an app screen: the title at the top left (the system status bar stays on the right), a content row,
a status line and the legend bar. A Pane is one side of a two-pane screen: a header with the shoulder glyph that
selects it and its title (in the focus colours while active), a body the caller fills, and a summary line. The
`two-pane` golden shows both with striped lists. Since 2.0.0-pre.13 `mp_ui_screen_end_tone(ui, status, tone)` shows
the status line in a tone for notices (`MP_UI_TONE_INFO`, `_SUCCESS`, `_WARNING`, `_DANGER`; `_NEUTRAL` is the muted
line of `mp_ui_screen_end()`); the `screen-tone` golden shows an error in the danger tone. List rows can line titles up with `detail_width` (a fixed,
right-aligned detail column) and scroll a long name with `title_skip` (characters left out at the start).

### Text dialog

```c
if (mp_ui_text_dialog(ui, "rename", &renaming, "Current name: notes.txt", name, sizeof(name),
                      &(mp_ui_text_field_props){.title = "Rename file", .confirm = "Save", .select_all = true,
                                                .validate = check_name, .user = model}))
  apply_rename(model, name);
```

The TextField's keyboard on its own, for an action that edits text without a settings row. While `*open` it is a
modal layer; Start commits after `validate` (a message keeps it open and shows it), B cancels, and both clear `*open`
and give focus back to where it was.

### Grid and GridTile (2.0.0-pre.7)

```c
static void tile(mp_ui *ui, unsigned index, void *user) {
  const struct shot *s = shot_at(user, index);
  mp_ui_grid_tile(ui, &(mp_ui_grid_tile_props){.image = s->thumbnail_ready ? &s->thumbnail : NULL,
                                                .caption = s->time, .failed = s->failed});
}

mp_ui_grid_view view;
if (mp_ui_grid(ui, "grid", count, &focused, tile, model,
               &(mp_ui_grid_props){.accept = "View", .actions = delete_action, .view = &view,
                                   .empty = &(mp_ui_empty_state_props){.title = "No screenshots yet"}}))
  open_viewer(model, focused);
/* then decode view.first .. view.first + view.shown - 1 at view.image_width x view.image_height */
```

A page of tiles (4 x 3 by default) for a collection of pictures. Like the List it is one focusable element that
keeps `focused` and declares only the tiles on the page, so 1,000 screenshots cost the same per step as 40. The D-pad
moves through the order (Left/Right also cross rows) and by rows (Down into a short last row lands on the last tile);
at the ends the direction is left to the screen. The page scrolls by whole rows with a scrollbar. `view` reports the
page and the picture box in output pixels, the size to decode thumbnails at. A GridTile is a picture over its
caption in a recessed box with a pixel shadow; the focused tile grows by a few pixels and is framed in the focus
colour. While `image` is NULL the box stays empty; `failed` shows "Cannot open". The `gallery` golden shows it.
2.10.0: `props.enabled` works as the List's; moves go past tiles it refuses (Left/Right that find none are left to
the screen).

Pictures decoded from JPEG files are XRGB (alpha byte 0): set `mp_ui_image.opaque` (2.0.0-pre.7) and the renderer
draws every pixel opaque.

### ImageViewer (2.0.0-pre.7)

```c
static void shown(mp_ui *ui, unsigned index, mp_ui_viewer_image *out, void *user) {
  out->image = full_image_or_null(user, index);
  out->preview = thumbnail_or_null(user, index); /* drawn while the full picture loads */
  out->caption = label(user, index);
  out->detail = date(user, index);
}

mp_ui_image_viewer(ui, "viewer", &viewing, count, &index, shown, model,
                   &(mp_ui_image_viewer_props){.hidden = &strips_hidden, .actions = delete_action});
```

One picture over the whole output as a modal layer, with a caption strip on top and the position ("2 / 15") and the
legends at the bottom. Left/Right step and stop at the ends, Info (Y) hides or shows the strips, Back closes it and
focus returns to where it was. The screen's own actions for the shown picture come from `actions`. Declare it inside
the screen, as the dialogs; a dialog declared after it (the delete question) opens over it. The `viewer` golden shows
it over the grid.

### Flow grid, compact Screen, Drawer and info rows (2.0.0-pre.8)

```c
static void info(mp_ui *ui, unsigned index, void *user) {
  if (game_present(user, index)) { /* the drawer's own actions come first */
    mp_ui_handles(ui, MP_UI_ACT_ACCEPT, "Play");
    if (mp_ui_took(ui, MP_UI_ACT_ACCEPT))
      ask_to_play(user, index);
  }
  mp_ui_info_section(ui, "section", 0, "GAME");
  mp_ui_info_field(ui, "field", 0, "Title", title(user, index));
  mp_ui_info_section(ui, "section", 1, "PICTURE");
  mp_ui_info_field(ui, "field", 1, "Taken", taken(user, index));
}

mp_ui_screen_begin(ui, "screen", &(mp_ui_screen_props){.title = "Gallery", .compact = true});
if (mp_ui_grid(ui, "grid", count, &focused, tile, model,
               &(mp_ui_grid_props){.columns = 3, .layout = MP_UI_GRID_FLOW, .accept = "View", .view = &view})) {
  viewing = true;
  hidden = true; /* the picture alone first; A shows the strips */
}
if (viewing)
  mp_ui_image_viewer(ui, "viewer", &viewing, count, &index, shown, model,
                     &(mp_ui_image_viewer_props){.hidden = &hidden, .info = info, .info_user = model});
mp_ui_screen_end(ui, NULL);
```

A compact Screen puts its title in the system tray bar's row, in the tray's text size, and has no status line. The
flow grid fills the width with pictures at their shape (10 px gaps by default) and scrolls by pixels so the focused
row is whole and the next one shows in part; `view` reports every tile at least partly in view. Since 2.0.0-pre.12
the scroll eases to the new row with the snappy spring (200 ms) instead of jumping, so a held direction scrolls at
the display's frame rate; `view` follows the drawn position, and reduced motion jumps as before. With `info`, the
viewer's Info (Y) opens a Drawer for the shown picture, A hides and shows the strips, and the bottom strip leaves
its legends to the drawer while it is open. A Drawer can also be used on its own:

```c
if (mp_ui_drawer_begin(ui, "details", &details_open, &(mp_ui_drawer_props){.toggle = MP_UI_ACT_INFO})) {
  mp_ui_info_field(ui, "field", 0, "Size", "148 KB");
  mp_ui_drawer_end(ui);
}
```

It slides in from the right over the `drawer` duration (500 ms since 2.0.0-pre.9, ease-out; none with reduced
motion) as a modal layer on the opaque `surface` colour (2.17.0; it was the translucent `glass`, through which the
page's text showed), keeps the tray bar's row free at its top, closes with Back or `toggle`, and gives focus back at
once while it slides out. Content taller than the room scrolls with Up and Down above the legend, which stays at the
bottom (2.17.0; it was clipped), when nothing in it takes focus. The `gallery-flow` and `drawer` goldens show them.

### Compact info rows (2.0.0-pre.9)

So a drawer fits without scrolling, the compact rows put each fact on one line:

```c
mp_ui_info_section(ui, "section", 0, "GAME");
mp_ui_info_title(ui, "title", 0, title);          /* small type, at most two lines, then "..." */
mp_ui_info_fact(ui, "fact", 0, "System:", "GBA"); /* extra-small: muted label, then the value, one line */
mp_ui_info_fact(ui, "fact", 1, "Core:", "mGBA");
mp_ui_info_section(ui, "section", 1, "PICTURE");
mp_ui_info_fact(ui, "fact", 2, "Size:", "148 KB");
```

Give the label its punctuation. Any text with `lines > 1` and `MP_UI_OVERFLOW_ELLIPSIS` now stops at that many
lines and ends the last one with "..." when more follows. The `drawer-compact` golden shows the Screenshots drawer.

## Canvas (2.0.0-pre.10)

Canvas is the one sanctioned slot for drawing that is not layout, such as a controller diagram or a stick plot
(`MP_UI_FEATURE_CANVAS`). The element is sized by its style like a box: give it a size or `GROW` (FIT is 0). The engine
calls the paint function whenever it repaints any part of the box, clipped to the box and to what changed. That can be
more than once per change (each buffer, each repainted rectangle) and later than the declaration, so paint only from
data that stays as declared until the next declaration, and change `revision` whenever the drawing would change. An
unchanged revision and box repaint nothing.

```c
static void plot(mp_ui_painter *p, int width, int height, void *user) {
  const struct stick *s = user;                    /* a copy taken when the screen was declared */
  uint32_t line = mp_ui_paint_color(p, MP_UI_C_BORDER_STRONG);
  int r = (width < height ? width : height) / 2 - 8, cx = width / 2, cy = height / 2;
  mp_ui_paint_circle(p, cx, cy, r, line);          /* one-pixel outline */
  mp_ui_paint_fill(p, cx - r, cy, 2 * r + 1, 1, line);
  mp_ui_paint_disc(p, cx + s->x * r / 100, cy + s->y * r / 100, 3, mp_ui_paint_color(p, MP_UI_C_ACCENT));
  mp_ui_paint_text(p, 0, 0, "Stick", 1, mp_ui_paint_color(p, MP_UI_C_FG)); /* Monogram, 12 px cell per scale */
}

mp_ui_canvas(ui, "plot", &(mp_ui_canvas_props){.paint = plot, .user = &shown, .revision = revision},
             &(mp_ui_style){.w = MP_UI_GROW(1), .h = MP_UI_GROW(1)});
```

Painter coordinates are logical pixels from the box's top left; the engine multiplies them by the UI scale and turns
them for oriented targets. Colours are `0xAARRGGBB` (alpha below 255 blends); `mp_ui_paint_color()` gives the theme's
role colours, so a canvas follows the theme like any component. A canvas inside a fading element fades with it.
Painting helpers: `mp_ui_paint_fill`, `mp_ui_paint_frame` (outline of a given width, inside the rectangle),
`mp_ui_paint_circle`, `mp_ui_paint_disc`, `mp_ui_paint_text` and `mp_ui_paint_text_width` (usable outside paint). The
`canvas` golden shows a plot in a panel; MinPocket's Input+ draws its controller diagram this way.

## Picker (2.0.0-pre.11)

`mp_ui_file_picker()` is a file or folder picker over the whole output, as a modal layer: a Screen with the title, a
List of one folder's entries (folder and file icons, a detail such as the size, long names scroll on Left/Right) and
the location in the status line (`MP_UI_FEATURE_PICKER`). UI 2 does not read the file system. The app keeps the
directory model (the OS SDK's `mp_directory_*`, or its own) and describes the shown folder through
`mp_ui_picker_props`; the picker returns what the user asked for and the app changes the folder:

```c
mp_ui_picker_props props = {.mode = MP_UI_PICKER_FILES, .location = path, .count = model.count, .entry = describe,
                            .user = &model, .can_go_up = model.depth > 0, .places = places, .place_count = 2,
                            .place = &model.place};
switch (mp_ui_file_picker(ui, "picker", &picking, &model.focused, &props)) {
case MP_UI_PICKER_ENTER: model_enter(&model, model.focused); model.focused = 0; break; /* a folder */
case MP_UI_PICKER_UP: model_up(&model); break;
case MP_UI_PICKER_PLACE: model_open_place(&model, model.place); break;               /* picked in Places */
case MP_UI_PICKER_CHOSEN: use_file(&model, model.focused); break;                    /* picking is now false */
case MP_UI_PICKER_CHOSEN_FOLDER: use_folder(&model); break;                          /* MP_UI_PICKER_FOLDERS */
case MP_UI_PICKER_CANCELLED: break;
default: break;
}
```

`describe(index, out, user)` fills a `mp_ui_picker_entry` (name, detail, kind, disabled) and is called only for the
rows that fit, so a folder of thousands of entries costs the same as a page of them. Buttons: Accept opens a folder or
chooses a file (its legend says which; a disabled entry has none); Back goes up while `can_go_up`, otherwise it
cancels; Start chooses the shown folder in `MP_UI_PICKER_FOLDERS` mode (where files are dimmed) and cancels in file
mode below the top; Select opens Places (a menu dialog) when `places` is set; L1/R1 page. Choosing or cancelling
clears `*open` and focus returns to where it was. An empty folder shows `props->empty` or "This folder is empty".

The v1 picker (`minpocket-picker.h`, `mp_ui_picker_open()`...) stays for v1 apps; the UI 2 names do not clash with
it. `examples/picker` browses a real folder with opendir/readdir as the model (`mp-ui-picker ROOT --headless OUT.ppm
[--folders] [--actions ...]`); the `picker` golden shows a folder with a dimmed entry; `tests/test-picker.c` covers
entering, leaving, an empty folder, choosing, cancelling, folder mode and Places.

## Home (2.0.0-pre.15)

The pieces of a launcher home screen (`MP_UI_FEATURE_HOME`): the Shelf of cards, the NavRail with its drawer and
shortcut legend, and the BackdropArt behind them. They are built on two engine additions, `style.opacity` and the
Picture, and can leave every picture to the host's compositor.

**`style.opacity`** (appended to `mp_ui_style`): 0 is unset (opaque), 1-255 draws the element and its children at
that opacity, like a presence fade that holds still. Use it for a fade that follows a value, such as a caption that
fades as its card grows: a presence fade-out keeps its last place, an opacity moves with its element.

**Picture** (`mp_ui_picture()`): an image element with a host handle, edge fades (`fade[4]`: left, right, top,
bottom, in percent of the box) and an optional curved mask (`MP_UI_MASK_CURVE`: v1 Home's background, an ellipse
feathered toward the left; `mask_left` percent of the width stays clear, `mask_inset` percent of the height at the top
and bottom; the formula is in `engine.h`). In software the factors are computed per pixel and ordered-dithered.

**External pictures**: after `mp_ui_set_external_pictures(ui, true)` pictures are not drawn. Each one clears its
part of the UI's output to transparent, and `mp_ui_pictures()` lists them bottom first with handle, element id, box,
clip, final opacity (presences, `style.opacity` and layer fades of its ancestors), fit, fades and mask. The host
draws them, then the UI's output over them (render it into a `MP_UI_TARGET_TRANSPARENT` target and leave the root
without a background where pictures show). This is draw path 3 of proposal 0006: the UI's layer holds text, fills
and icons only and changes only when they do; a picture changing or moving costs the compositor, not the UI.

```c
mp_ui_set_external_pictures(ui, true);
/* each frame: */
mp_ui_step(ui, declare, model, now);
mp_ui_render(ui, &layer_target, damage, MP_UI_MAX_DAMAGE_RECTS);
int n = mp_ui_pictures(ui, placed, MAX_PICTURES);
for (int i = 0; i < n && i < MAX_PICTURES; ++i)
  gpu_draw(texture_of(placed[i].handle), placed[i].box, placed[i].clip, placed[i].alpha, placed[i].mask, ...);
gpu_draw_layer(&layer_target); /* the UI over the pictures */
```

### Shelf

`mp_ui_shelf()` is a horizontal row of fixed-size cards (224 x 160 by default), virtualised like List: only the cards
in view are declared, through a card callback that gets an `mp_ui_shelf_card` (index, focused, lit, `grow` 0..1 and
the card's size at that growth). Left and Right move the focus and stop at the ends, where the direction is left to
the screen (Left on the first card reaches a rail); Accept is taken with `props->accept`. The row scrolls by pixels
with a spring (snappy by default). `scroll` picks where the focused card rests: `MP_UI_SHELF_END` (v1: the last
whole card in view, so the row moves on every step past it), `MP_UI_SHELF_START` or `MP_UI_SHELF_NEAREST`. While
the shelf holds focus the focused card grows to `focus_percent` (108) around its centre; cards cut by the edges are
clipped. The view reports the cards in view and the **preload window** (`preload` cards past each side, 2 by
default): decode those next.

2.0.0-pre.18 (`MP_UI_FEATURE_MARKUP_OPTIONS`) adds the carousel: `MP_UI_SHELF_CENTER` keeps the focused card in the
middle of the row (the row is not held at its ends), and `wrap` lets Left on the first card reach the last and Right on
the last reach the first; with both, the row loops and a step past the end takes the short way. A wrapping shelf keeps
Left and Right, so a rail is reached by another direction.

```c
mp_ui_shelf(ui, "heroes", count, &focused, hero_card, &lib,
            &(mp_ui_shelf_props){.size = sizeof(mp_ui_shelf_props), .card_width = 300, .card_height = 400,
                                 .focus_percent = 100, .scroll = MP_UI_SHELF_CENTER, .wrap = true});
```

`mp_ui_shelf_card_view()` is the default card: the picture stretched over the card, a 3 px focus frame while lit, and
a caption band at the bottom whose opacity is `1 - grow`. The card is a repaint boundary (`style.cache`).

```c
static void game_card(mp_ui *ui, const mp_ui_shelf_card *card, void *user) {
  const struct library *lib = user;
  mp_ui_shelf_card_view(ui, card, &(mp_ui_shelf_card_props){.image = cover(lib, card->index),
                                                            .handle = card->index + 1,
                                                            .caption = lib->titles[card->index]});
}
mp_ui_shelf(ui, "games", lib.count, &lib.focused, game_card, &lib,
            &(mp_ui_shelf_props){.accept = "Play", .view = &view});
```

Since 2.17.0 (`MP_UI_FEATURE_SHELF_ICON`) a card with no picture can show a UI 2 icon instead: `icon` is drawn at 96
logical pixels (4 times the icon grid) in the colour role `icon_tone` (0 = info), centred on the surface colour, with
an optional `label` under it at `sm`, one line ending in dots, which stays while the card grows. The empty Home uses
it for its one card that says where games go (owner choice, sketch 4):

```c
mp_ui_shelf_card_view(ui, card, &(mp_ui_shelf_card_props){.icon = MP_UI_ICON_SD_CARD, .label = "Roms folder",
                                                          .caption = "How to add games"});
```

A label fits 11 characters on a default 224 x 160 card (12 while it is grown).

### NavRail

`mp_ui_nav_rail()` is a column of icons at the screen's left with a logo at the top. Declare it as the last child of
a stack over the content and leave its width (60) free at the content's left. When focus enters it, it opens into a
drawer (288) with labels over the content; Up and Down move the selection and stay in the drawer at the ends, Accept
returns the item, Right and Back close it and focus `content`. `show_shortcuts` (for example while a menu button is
held) widens the closed rail by a band and fades in each item's button glyph beside its icon: the shortcut legend. It
does not take focus.

### BackdropArt

`mp_ui_backdrop_art()` fills its parent with a picture, usually a stack's first child under the screen, with the
Picture's fades and mask. When the picture changes (another handle or other pixels) it cross-fades with `spring`: the
new picture fades in over the old one, whose pixels the caller keeps alive meanwhile. `spring` 0 switches at once,
as v1 Home does.

The `home`, `home-drawer` and `home-shortcuts` goldens show the three states; `tests/test-home.c` covers opacity,
fades, the mask, external pictures (also inside a faded layer), the shelf's scrolling, growth, preload window and
edges, the rail, and the cross-fade. `examples/home-proto` is the default Home built from these components, with a
held-direction scroll benchmark (`--path 1` draws every picture in software, `--path 3` leaves them to the host).

## Markup (2.0.0-pre.16)

Theme screens written in the MinPocket theme scene format and declared through this API: see `docs/MARKUP.md`.
`mp_ui_markup_load()`, `mp_ui_markup_declare()` and the bindings in `<minpocket/ui/markup.h>`; the compiler is
`tools/mp-ui-markup.py` (`mp-ui-markup`); `examples/markup` previews a compiled theme.

Markup needs exact pixels and literal colours, so `mp_ui_style` gained fields for them (appended; C code should keep
using tokens):

| Field | Meaning |
|---|---|
| `exact` | `MP_UI_PX_GAP`, `_PAD`, `_RADIUS`, `_BORDER`: which of `gap_px`, `pad_px[4]` (left, right, top, bottom), `radius_px`, `border_px` replace the token values |
| `position`, `x`, `y` | `MP_UI_POS_FLOW` (default), `MP_UI_POS_PARENT` (out of flow at `x`, `y` from the parent), `MP_UI_POS_SCREEN` (from the screen) |
| `anchor` | `MP_UI_ANCHOR_BOTTOM_LEFT`: `y` places the element's bottom above its parent's bottom |
| `bg_argb`, `fg_argb`, `border_argb` | literal colours used instead of the tokens when their alpha byte is non-zero; `fg_argb` is inherited by text |
| `shrink` | the box takes the size `w` and `h` give even when its children need more; they overflow it, unclipped |

2.0.0-pre.17 (`MP_UI_FEATURE_LINE_HEIGHT`) adds `line_rows`: the line height of text in font rows, 1-12, inherited
like `type`. 0 keeps the whole 12-row Monogram cell (the default); markup uses 10, the v1 Home spacing. Lines are
`line_rows` x type scale pixels apart, a text box is that tall per line, and glyphs are drawn from the line top.

```c
MP_UI_COL(ui, "about", .line_rows = 10) { /* every text inside spaces its lines 10 rows apart */
  mp_ui_text(ui, "body", description, &(mp_ui_style){.type = MP_UI_T_SM, .lines = 3});
}
```

2.0.0-pre.18 (`MP_UI_FEATURE_MARKUP_OPTIONS`), for theme markup's options:

| Field | Meaning |
|---|---|
| `overflow = MP_UI_OVERFLOW_SENTENCE` | text cut at `lines` ends its last line at the last sentence end in it (. ! ? and closing quotes or brackets; not after "Dr.", "etc." or a single capital), without "..."; with none it ellipsizes |
| `scroll = MP_UI_SCROLL_Y_START` | a scroll column that brings the child holding focus to its top, past the content's end if need be, easing over the base duration; no scrollbar |
| `z` | drawing order 0-99 of a floating element (positioned, or a stack's child; a stack's first child with `z` floats too): higher draws over lower and over the page; floating descendants take it. Modal and toast layers stay above |
| `hidden` | laid out, not drawn, with its children |
| `exact` `MP_UI_PX_MIN_H`, `min_h_px` | at least this many logical pixels tall |

```c
mp_ui_text(ui, "blurb", description,
           &(mp_ui_style){.size = sizeof(mp_ui_style), .type = MP_UI_T_SM, .lines = 4,
                          .overflow = MP_UI_OVERFLOW_SENTENCE, .exact = MP_UI_PX_MIN_H, .min_h_px = 96});
```

`clip` now only clips drawing: a clipped box's children still shrink to fit it (they used to keep their content size,
as in a scroll area). Scroll areas are unchanged.

## Search (2.7.0)

Three pieces for a live search screen (`MP_UI_FEATURE_SEARCH`, proposal 0013). `examples/search` puts them together.

```c
MP_UI_COL(ui, "root", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .bg = MP_UI_C_BG) {
  /* header */
  MP_UI_COL(ui, "input-box", .w = MP_UI_GROW(1), .px = MP_UI_SP_6) {
    mp_ui_search_input(ui, "input", query, &(mp_ui_search_input_props){
        .size = sizeof(mp_ui_search_input_props), .active = typing, .count = (int)count});
  }
  mp_ui_id list = mp_ui_id_of(ui, "results", 0);
  mp_ui_media_list(ui, "results", count, &focused, row, model, &(mp_ui_media_list_props){
      .size = sizeof(mp_ui_media_list_props), .accept = "Play", .actions = actions, .empty = &empty});
  if (!typing)
    mp_ui_legend_bar(ui, "legend", NULL);
  int event = mp_ui_keyboard(ui, "keyboard", &typing, query, sizeof query,
                             &(mp_ui_keyboard_props){.size = sizeof(mp_ui_keyboard_props), .confirm = "Results"});
  if (event == MP_UI_KEYBOARD_CHANGED)
    search(model);              /* the screen's own matcher */
  if (event == MP_UI_KEYBOARD_CONFIRMED)
    mp_ui_focus(ui, list);
}
```

**Floating keyboard.** `mp_ui_keyboard()` shows the PocketKeys keys alone (716 px wide at 960x720), floating at the
bottom centre over the screen, without the text panel or a scrim, while `*shown` is true; it slides up and down as
`*shown` changes. It edits the screen's buffer on every key, always at the end of the text, and returns
`MP_UI_KEYBOARD_CHANGED`, `_CONFIRMED` (Start) or `_CANCELLED` (B), their legends set by `confirm` and `cancel`; the last two clear `*shown` and give focus back
to the element that had it, unless the screen focuses another one in the same declaration. Letters, accents on a
held A, suggestions, L/R layouts, R2 space, X delete and Select help are those of `mp_ui_text_field()`; there is no
cursor, selection or clipboard (L2 does nothing). When the screen changes the buffer itself, the keyboard takes the
new text. Declare it inside the screen's root, after the content.

**Search input.** `mp_ui_search_input()` is a full-width box, 64 px high, with a magnifier, the text (its end kept in
view) and the result count right-aligned in room for `count_digits` digits (4 by default). `active` draws the accent
frame and a caret; `placeholder` shows while the text is empty and it is not active. It takes no focus or buttons.

**Media list.** `mp_ui_media_list()` shows a collection with art as banner rows: 100 px high with an 84 px thumbnail,
the title on one line (cut with "...") and under it the brief line (`brief`, as "GBA / 2002") with the tags (the
location: on device, SD card) at its right end. The focused row grows to 192 px with a 176 px thumbnail, the heading
on two lines (`heading`, "\n" between them, each cut with "..."; NULL wraps the title) and the detail line, with the
tags still in the bottom right corner, framed in the accent colour while the list has focus. Titles are drawn in the foreground colour, brief and
detail in FG_SUBTLE (the blue of Home's metadata). A backdrop covers the right two thirds, faded toward the left and
stronger on the focused row. Rows are inset 24 px from the list's sides, so give it the screen's full width (the
search input with `.px = MP_UI_SP_6` lines up with the rows). The row callback fills a `mp_ui_media_row` (title,
brief, heading, detail, `mp_ui_media_tag` tags, thumb, backdrop, matches); a NULL thumb shows the placeholder
(`MP_UI_ICON_CARTRIDGE` by default). As `mp_ui_list()`, it is one focusable element that keeps `*focused`, asks only
for the rows in view, wraps Up/Down, pages with `pages` and takes Accept with `accept`. Growing and scrolling ease
over 200 ms; the focused row is kept second from the top, with the row above it in view. `matches` are byte ranges of
the title for a fuzzy search, drawn in the accent colour only with `show_matches` (not in a heading).
`mp-ui-bench` reports the frame time of this move ("media move").

## Icon beside text (2.13.0)

```c
mp_ui_icon_text(ui, "title", MP_UI_ICON_CLOCK, "Date & time",
                &(mp_ui_icon_text_props){.size = sizeof(mp_ui_icon_text_props), .type = MP_UI_T_LG,
                                         .fg = MP_UI_C_INFO});
```

The rule for every icon next to a line of text: the icon is as tall as the text's capitals and sits on their middle,
in every face and at every type size. Its box is 6/5 of the capitals, because the icons draw in the middle 20 pixels of
their 24 pixel grid, and it is placed in a box as tall as the text's line, so a row that centres its children keeps
both on one middle (a plain centred row would centre the icon on the line, a few pixels above the capitals). The step
page and Settings page headers, the rail, list rows, Home's navigation and search tags follow it; a screen that puts
an icon beside text uses `mp_ui_icon_text()`, and the layout check reports any pair that does not
(`MP_UI_LAYOUT_ICON_TEXT`). Button glyphs in legends are not icons and keep their own size.

## Icons and glyphs

`mp_ui_icon(ui, key, icon, style)` draws one of the `mp_ui_icon_id` values in the inherited `fg` colour: Pixelarticons
(24 px) for categories and titles, and the original button glyphs (28 px) for legends: A, B, X, Y, L, R, Start, Select,
L2, R2, (2.0.0-pre.7) Left and Right, and (2.4.0) Up and Down. 2.7.0 adds MinPocket's own cartridge, SD card and
handheld icons, 2.13.0 a clock (`MP_UI_ICON_CLOCK`, date and time). `mp_ui_action_glyph()` gives
the glyph for an action under the current policy.

## Text faces and icon sources (2.1.0)

Built-in Monogram and Pixelarticons are the defaults. A host can hand the engine its own glyphs (`glyphs.h`,
`MP_UI_FEATURE_TEXT_FACE`, `MP_UI_FEATURE_ICON_SOURCE`); the library never reads font files or rasterizes outlines:

- `mp_ui_set_text_face(ui, &face)`: `metrics(cap_px)` gives the face's line box and baseline, `glyph(codepoint,
  cap_px)` 8-bit coverage, bearing and advance, optional `kern()`. A type token of pixel scale `s` asks for a capital
  height of `7 * s`, Monogram's at that scale. Text height and line spacing come from the face's line box;
  `style.line_rows` is twelfths of it. Measuring, wrapping, the ellipsis and the markup's line math all use the face;
  kerning applies inside words only. A code point the face lacks draws in Monogram on the same baseline.
- `mp_ui_set_icon_source(ui, &source)`: `icon(id, edge_px)` gives coverage for an icon fitted in its box, centred;
  answering 0 keeps the built-in icon.
- Each call counts as a new face or source: everything is laid out and redrawn once. NULL restores the built-in ones,
  pixel for pixel. Structures are copied; coverage is borrowed until the next call to the same source.
- StatusBar (the tray) always keeps built-in Monogram and icons, whatever the engine's face and source.
