# Theme markup (2.0.0-pre.16)

`MP_UI_FEATURE_MARKUP`. A theme describes its screens in JSON; `tools/mp-ui-markup.py` (installed as `mp-ui-markup`)
compiles them to the compact `MPSCENE1` form, and `mp_ui_markup_declare()` declares the current screen with the same
calls C code uses. Markup and C share one layout, paint, focus and motion path.

The format is the MinPocket theme scene format that themes already ship: every existing theme and user theme keeps
working, and the compiled file is byte-identical to the one the OS compiler wrote.

## Using it

```sh
mp-ui-markup theme.json layout.mpl      # compile
mp-ui-markup --check theme.json         # validate only; exit 2 and a message on error
```

```c
int error;
mp_ui_markup *markup = mp_ui_markup_load(bytes, size, &error); /* copies; NULL + EINVAL/EBADMSG/EFBIG/ENOMEM */

static void declare(mp_ui *ui, void *user) {
  mp_ui_markup_bindings b = {.size = sizeof b, .user = user, .value = value, .count = count,
                             .selection = selection, .select = select, .action = action, .roles = theme_roles};
  mp_ui_markup_declare(ui, markup, &b);   /* every declaration; fills the open element or the root */
}
```

`mp_ui_markup_show(markup, "name")` switches screens (focus goes to the screen's initial node, history is cleared);
`mp_ui_markup_focus(markup, "id")` focuses a node; `mp_ui_markup_element(markup, "id")` gives the element a node
became, for `mp_ui_element_box()` and the focus calls; `mp_ui_markup_focused_source(markup, ui)` gives the binding
of the collection holding focus (2.0.0-pre.19), or NULL, and `mp_ui_markup_focus_source(markup, "binding")` focuses
that collection. `examples/markup` (`mp-ui-markup-preview`) previews any
compiled theme with placeholder content.

## Document

```json
{"format": 1, "id": 4, "name": "My theme", "assets": {"logo": "logo.png"},
 "screens": {"home": {"focus": "games", "background": "background", "root": {"type": "column", "id": "root", ...}}}}
```

The compiler reads `format` (1), `id` (0-15), `screens` (1-32, by name) and the names in `assets`; `name`, `colors`,
`metrics`, `recommended` and `resources` belong to the OS theme profile and are allowed. A screen has `root`,
`focus` (the initial focus; it must be focusable) and an optional `background` colour.

## Node types

| Type | Declared as |
|---|---|
| `column`, `row`, `panel` | `mp_ui_open()`, children top to bottom (`column`, `panel`) or left to right (`row`) |
| `overlay` | a stack: the first child in flow, the others placed at their `x`/`y` from its top left (`anchor_y: bottom`: their bottom `y` above its bottom) |
| `text` | `mp_ui_text()` in a box of the node's size |
| `button` | a focusable box holding its text |
| `image` | `mp_ui_picture()` with the host's picture handle, `fit`, edge fades and the `curved` mask |
| `icon` | `mp_ui_icon()` when the binding gives an icon id, else the image as a picture; `icon_fit: true` (2.0.0-pre.20, `style.icon_fit`) scales the icon id to fill the node's box, as v1 draws its 32-pixel icon font |
| `spacer` | an empty box |
| `collection` | a grid of `columns` x `rows` copies of its item template, paged, or scrolled to follow the selection (`scroll: follow`); `fit_rows` shows as many fixed-height rows as fit; `empty` text when there are no items |
| `shelf`, `carousel` | `mp_ui_shelf()` with the item template as the card (`item_width`, `item_height`, `item_spacing`, `focus_percent`, `transition_ms`); a carousel is `MP_UI_SHELF_CENTER`, with `wrap` looping |
| `component`, `setting`, `slider`, `switch`, `field`, `progress` | a box of the node's size in which the host declares a UI 2 component (`component` callback) |
| `preload` | not declared: a lookahead hint for the host |

## Props

Sizes and offsets are pixels of the 960x720 design (logical pixels of the engine).

| Prop | Values | Becomes |
|---|---|---|
| `width`, `height` | pixels, `"grow"`, `"fit"`, `"N%"` | `w`, `h`: `MP_UI_PX`, `MP_UI_GROW(1)`, `MP_UI_FIT`, `MP_UI_PCT`; a grow or percent box sets `shrink` (its children may overflow it) |
| `padding` | pixels, or `[left, right, top, bottom]` | `pad_px` with `MP_UI_PX_PAD` |
| `gap` | pixels | `gap_px` with `MP_UI_PX_GAP` |
| `radius` | pixels | `radius_px` with `MP_UI_PX_RADIUS` |
| `align_x`, `align_y` | `start`, `center`, `end` | `align` and `justify` (by direction) |
| `background`, `color`, `border`, `focus_background`, `focus_color` | a colour role or `#rrggbb` | `bg`/`fg`/`border_color`, or `bg_argb`/`fg_argb`/`border_argb` for literals and roles from the host's table |
| `background_opacity` | 0-255 | the background's alpha |
| `border_width`, `border_when` (`always`, `focused`), `border_position` (`inside`, `outside`) | | `border_px`; an outside border is drawn around the node |
| `font` | 8-112 (v1 cap height in pixels) | `type`: the nearest Monogram scale, `(font + 3) / 7` (2 = XS, 3 = SM, 4 = MD, 5 = LG, 6-7 = XL, 8+ = 2XL) |
| `lines` | 1-12 | `lines` (capped to what a fixed height holds) |
| `overflow` | `ellipsis`, `sentence`, `clip` | `overflow` (`sentence`: `MP_UI_OVERFLOW_SENTENCE`) |
| `text_align` | `start`, `center`, `end` | `text_align`, and the text's place in its box |
| `position: absolute`, `x`, `y` | | `position = MP_UI_POS_SCREEN` at `x`, `y` |
| `clip` | boolean, default true | `clip` (drawing only) |
| `opacity`, `opacity_from` | 0-255, a binding | `opacity` (their product; 0 sets `hidden`) |
| `visible`, `unless` | a binding, or `focus:<id>` | the node is declared only when true (false) |
| `focus` | boolean | focusable (default for collections, shelves, carousels, buttons and controls) |
| `focus_width`, `focus_height`, `transition_ms` | pixels, ms | the fixed size eases to this size while the node holds focus |
| `fit`, `mask`, `fade_left/right/top/bottom` | `cover`, `contain`, `stretch`, `cover-pixels`; `edges`, `curved`; 0-100 % | picture fit, mask and fades |
| `motion` (2.20.0) | `none`, `loop` (images only) | `loop`: a motion picture (`mp_ui_picture_props.motion`, [MOTION.md](MOTION.md)); the host gives its colour cycling, Animations Off shows its still frame |
| `scroll` | `page`, `follow`, `focus-start` | collection paging; `focus-start`: `MP_UI_SCROLL_Y_START`, the focused child at the column's top |
| `wrap`, `edit` | boolean | moves wrap around; Left/Right send `$edit.left`/`$edit.right` |
| `navigation` | `{"up": "id" \| "auto" \| "none" \| {"target": "id", "when": "always", "return": true}}` | explicit moves; `auto` is the engine's spatial move (since 2.0.0-pre.21 a collection, shelf or carousel never leaves by it on Up/Down: a collection wraps, a shelf stays; declare a target to leave); `return` (2.0.0-pre.20) goes back to the node focus came from when it is still there, else to `target` |
| `on` | `{"accept": action, "back": action}` | see Actions |
| `layer` | `0-30000` | floating descendants draw over the page (`style.z`, at most 99; 2.0.0-pre.18) |
| `anchor` (`last-line`) | | text one line tall at its last line; the lines above reach up out of it (2.0.0-pre.18) |
| `anchor_y` | `bottom` | `y` from the parent's bottom |
| `reserve_lines` | `true` | fit-height text keeps the height of `lines` lines whatever its text (2.0.0-pre.18) |

## Bindings

`bind` names a value the host gives through `mp_ui_markup_bindings.value(binding, source, index)`: text, an
action, a number (visibility, opacity), flags (`MP_UI_MARKUP_DISABLED`, `_CHECKED`), a picture (`image` and the
`picture` handle) or an icon. Inside an item template `source` is the collection's binding and `index` the item.
Prefixes the interpreter resolves itself: `asset:<name>` (the host's `asset` callback), `asset-of:<binding>` (the
text of a binding names an asset), `focus:<id>` (true while that node holds focus), and in items `item.selected`,
`item.focused`, `item.has_image` and `item.unselected` (the opacity a shelf card's caption fades to as it grows).

`count(source)` and `selection(source)` give the items; `select(source, index)` reports a moved selection. Colour
roles come from `roles` (0xRRGGBB, 24 entries in this order: background, panel, text, muted, accent, focus_bg,
focus_text, selected, border, track, recess, disabled, success, warning, danger, title, scrim, stripe, surface,
light, shadow, graph_line, graph_trace, input_bg); without it roles map to the engine theme's tokens.

## Actions

`focus:<id>` moves focus; `screen:<name>` shows a screen (kept in a 16-deep history); `back` returns. An empty
accept action on a collection, or `item.action`, runs the action the item's `item` value gives. Back with no action
and a history returns. Everything else goes to the host's `action(action, source, index)`.
The host runs the same two itself with `mp_ui_markup_open(markup, ui, screen)` and `mp_ui_markup_back(markup, ui)`
(2.0.0-pre.25), for a screen opened from outside the markup (a system shortcut) that Back should leave the same way.

## Rejections

The compiler stops at the first error with a message naming it:

- the document: unknown top-level fields, `format` not 1, `id` outside 0-15, 0 or more than 32 screens;
- nodes: unknown props (named), unknown types, invalid or duplicate ids, values out of range, children on leaves,
  item templates that set `focus`, nested collections, more than 256 nodes, depth 24, 64 grid items, 16 carousel
  items or 2048 expanded elements;
- missing tokens: an `asset:` name not in `assets`, a `screen:` or `focus:` target or navigation id that does not
  exist or is not focusable, a screen without a focusable initial focus;
- unreachable focus: a focusable node no path from the screen's initial focus reaches. Paths follow explicit
  targets and `focus:` actions; a direction left `auto` and a host action count as reaching every focusable node of
  the screen (neither can be decided offline);
- the compiled size: more than 16 KiB of strings or 128 KiB in all.

`mp_ui_markup_load()` checks the compiled file again (CRC, bounds, tree, targets) and keeps nothing on failure.

## Compiled form

`MPSCENE1`: a 32-byte header (`<8s6I`: magic, version 1, theme id, screens, nodes, string pool bytes, CRC-32 of
the body), 24-byte screen records (name, root, focus, background), 48-word node records in the order of `P` in
`tools/mp-ui-markup.py`, then the string pool. Little-endian. `0xffffffff` is "none/auto".

## Known differences from the v1 interpreter

Measured on the four native themes against the v1 interpreter with one synthetic model (2.1-9.1 % of pixels differ,
mostly text):

- Text is Monogram at whole scales: glyphs are up to 10 % wider (and lines up to 10 % taller) than v1's smooth sizes,
  so some labels ellipsize a few characters earlier and a small fixed-height text may show one line fewer. Lines are
  10 font rows apart as in v1 (each screen sets `line_rows` 10, 2.0.0-pre.17).
- 2.0.0-pre.18 implements the options that were accepted and ignored: `overflow: sentence`
  (`MP_UI_OVERFLOW_SENTENCE`, v1's rule), `anchor: last-line`, `reserve_lines`, `layer` (`style.z`), `carousel` (a
  centred shelf, looping with `wrap`), `focus-start` columns (`MP_UI_SCROLL_Y_START`) and `opacity: 0` (laid out, not
  drawn). What remains different: a carousel and a focus-start column ease with the engine's spring or base duration,
  not `transition_ms`; `layer` values above 99 all draw at 99, below modal and toast layers.
