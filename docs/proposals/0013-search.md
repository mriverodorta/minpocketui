# 0013: search components (2.7.0)

Status: design E2 approved by the owner on 2026-12-15 (MinPocket T068, request R13): "a floating bottom keyboard
without its dialog card, a search input with a result count, and an expanding media-row list that stays at 30 fps or
better on the device". Released in 2.7.0 (2026-12-15).

## Need

MinPocket's game search shows results while the player types. The text field's keyboard is a modal dialog with its
own text panel and scrim, and `mp_ui_list()` rows are one line high without art. The search screen needs:

1. the keyboard alone, floating at the bottom, editing a buffer the screen shows in its own input;
2. a search input with a result count;
3. a list of banner rows with box art and a backdrop, whose focused row grows to show more.

Proposal 0012 (a `content` callback inside the text field's keyboard) was written for the first list design and is
replaced by this one; it was never released.

## Design

`include/minpocket/ui/components.h`, section "Search". Feature `MP_UI_FEATURE_SEARCH` (40), symbol node
`MINPOCKET_UI_2.7`.

- `int mp_ui_keyboard(ui, key, bool *shown, char *text, size_t capacity, const mp_ui_keyboard_props *)`: the
  PocketKeys keys only (no text panel, no scrim), bottom centre. Live: the buffer changes on every key. Returns
  `MP_UI_KEYBOARD_IDLE`, `_CHANGED`, `_CONFIRMED` (Start) or `_CANCELLED` (B); the last two clear `*shown` and give
  focus back to the element that had it, unless the screen focuses another in the same declaration. It slides with
  `*shown`. Editing is at the end of the text only: no cursor, selection or clipboard (L2 does nothing), since the
  screen draws the text and a caret after it.
- `void mp_ui_search_input(ui, key, text, const mp_ui_search_input_props *)`: display only (no focus): magnifier,
  text, caret and accent frame while `active`, a right-aligned count with room for `count_digits` (4).
- `bool mp_ui_media_list(ui, key, count, unsigned *focused, mp_ui_media_row_fn, user, const
  mp_ui_media_list_props *)`: virtualised like `mp_ui_list()`, with the same focus memory (`*focused`), wrap,
  pages, accept, actions and empty state. Rows come from a callback that fills `mp_ui_media_row` (title, detail,
  tags, thumb, backdrop, matches). Fuzzy-match ranges are drawn in the accent colour only with `show_matches`, off by
  default until the owner approves the look.
- Icons: `MP_UI_ICON_CARTRIDGE` (missing art), `MP_UI_ICON_SD_CARD`, `MP_UI_ICON_HANDHELD` ("On device").

Geometry at 960x720 follows the approved mockups: rows 100 px (focused 192), thumbnails 84 (176) with an 8 px inset, the title 16 px after the thumbnail and as wide as it is beside the
large thumbnail (no reflow while growing), rows 12 px apart and inset 24 px, a 4 px frame 2 px outside the focused
row, the backdrop over the right two thirds faded over 50 % of the row's width, at 42 % opacity at rest and 65 %
focused (darkened after the owner saw it on the MP1: 38 %, 45 % and 85 % before). Grow and scroll ease out over 200 ms; the focused row is kept second from the top.

Owner change after seeing the rows on the MP1 (2026-12-15, through T068): a collapsed row has two lines, the title on
one line and the brief ("Console / Year") with the location at its right end; the focused row shows the heading in
two lines split by Home's rule (the screen passes it, so the rule stays in one place) and the detail; the location
stays in the bottom right corner in both states.
Titles in the foreground colour, brief and detail in Home's metadata blue (FG_SUBTLE). Fields `brief` and `heading`
were appended to `mp_ui_media_row`; the title no longer keeps one wrap at both sizes.

## As built

- `src/components/keyboard.c`: the floating mode shares the text field's keys, legends, popups and help; while it
  slides down it is a toast layer (drawn, no focus). The screen's buffer is the source of truth: a change the screen
  makes is taken by the keyboard.
- `src/components/search.c`: each visible row is one clipped box covering the part of its slot in view, with the
  background, backdrop, content and frame floating inside it. The engine clips a floating element only to its
  direct parent, so a stack of clips (list, then row) would not cut a row at the list's edges.
- Rows are drawn whole every frame while moving (the whole list is damaged). `mp-ui-bench` "media move" measures it:
  on the build machine (x86-64, 960x720 turned 270 degrees) about 1.6 ms per frame; the device figure goes into the release
  notes once measured.
- Not in this release: a larger placeholder drawing (the cartridge icon is 24 px, centred in the thumbnail's box).
