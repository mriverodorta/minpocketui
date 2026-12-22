# Changelog

All notable changes are listed here. The project follows [Semantic Versioning](https://semver.org). Breaking changes
were allowed during `2.0.0-pre.N`; from 2.0.0 the 2.x releases only add.

## 2.21.1 (2026-12-21)

- Choice cards: flexible cards all take the tallest card's height, whatever lines and tag each has; the content starts
  at the top, so pictures and titles stay on one line across the row. Squares (`props.edge`) are unchanged. Story
  `mp_ui_choice_cards/uneven_lines`.
- Wrapped text, centred or end-aligned, with a word wider than its box lost the word's first letters, and the layout
  check did not see it. Such a line now starts at the box and ends in "..."; with `overflow` clip the check reports it.
- Progress view: a message word wider than the column (a path, a code) breaks between letters, as in the info field.
- No API or ABI change; the symbols are identical to 2.21.0.

## 2.21.0 (2026-12-20)

- Selection motion (proposal 0018 milestone 4, `MP_UI_FEATURE_SELECTION_MOTION` = 57, symbol node `MINPOCKET_UI_2.21`):
  `mp_ui_set_selection_motion()` / `mp_ui_get_selection_motion()`. `MP_UI_SELECTION_COMETS` makes the selected item's
  highlight breathe between two tints of its colour with a drifting light while two comets run along its edge, under
  the item's text; every `MP_UI_C_FOCUS_BG` fill and every markup focus frame takes it with no screen change. Ambient
  frames while it shows; Animations Off and reduced motion keep the plain fill (`MP_UI_SELECTION_PLAIN`, the
  default). Markup elements with `focus_background` take it while active, and with host levels a moving highlight
  under a picture is drawn by UI 2, never lifted as a flat host fill. Tests motion-engine (pixels at fixed instants,
  letter insides, damage repaint equals a full paint, no lifted highlight under a picture), story
  `mp_ui_setting_row/comets`, docs/MOTION.md.

## 2.20.0 (2026-12-19)

- Motion engine core (proposal 0018 milestone 1, `MP_UI_FEATURE_MOTION_ENGINE` = 55, symbol node
  `MINPOCKET_UI_2.20`). Standard curves (`mp_ui_curve`, `mp_ui_curve_at()`). `mp_ui_tween()`: a value that moves to
  its target along a curve after a delay, for sequences and staggered arrivals. `mp_ui_loop()`: ambient loops at
  30 fps, dropping to 10 fps after the ambient idle time without input (`mp_ui_set_ambient_idle()`, 1 minute by
  default). The Animations setting (`mp_ui_set_animations()`, `mp_ui_get_animations()`): Off stands ambient loops
  still on their phase-0 frame while functional motion keeps running. `mp_ui_time_ms()`. Nothing asks for frames once
  motion has settled. Test motion-engine (values at fixed instants), docs/MOTION.md.
- Motion pictures (milestone 2, `MP_UI_FEATURE_MOTION_PICTURES` = 56): `mp_ui_picture_props.motion`
  (`MP_UI_MOTION_LOOP`), `mp_ui_picture_motion()` and `mp_ui_motion_pictures()`: a picture the host keeps moving
  (colour cycling on its GPU or CPU) with no declaration per frame; Animations Off and reduced motion show its still
  frame. Markup images take `"motion": "loop"` (tools/mp-ui-markup.py, docs/MARKUP.md).

## 2.19.0 (2026-12-19)

- Usage row (`mp_ui_usage_row()`, `MP_UI_FEATURE_USAGE_ROW` = 54, symbol node `MINPOCKET_UI_2.19`; owner's sketch A,
  T167): a value row with the amount ("82.1 of 119 GB") and a full-width bar under it filled to a percentage, for
  space used on a card, a partition or a quota. Focus, Info and disabled as a value row, under the same key; the bar
  is the box (key, 1). Test usage-row, stories default and edges, docs/COMPONENTS.md.

## 2.18.1 (2026-12-18)

- Wrapped text with a word wider than its box no longer widens the box past its parent. Clay kept the longest word
  as the text's minimum width, so a two-line shelf caption in a clipped card was laid out 270 px wide in 208 px, wrapped
  at 270 and cut by the card without dots or a layout-check issue. Wrapped text now clips horizontally like one-line
  text (Clay patch 0004: inside a scissor clip a wrapped text may shrink below its longest word), wraps at its box,
  and a line still wider than the box ends in "..." (with `overflow` clip it stays cut and the layout check reports it).
- Info field: a long word is broken where the layout's whole-advance width fits, not the shorter ink width; a piece
  one pixel per scale too wide wrapped again and left a blank line (template list-with-details, its Path).
- Story `mp_ui_shelf_card_view/long_word` keeps it: captions with a word wider than the card.
- No API or ABI change; the symbols are identical to 2.18.0.

## 2.18.0 (2026-12-18)

- Loading stub (`libminpocket-ui-stub.a`, `<minpocket/ui/stub.h>`, pkg-config `minpocket-ui-stub`, docs/STUB.md;
  T165 phase 5): generated from the symbol map by `tools/mpui-stub.py`, it lets a program call `mp_ui_*` directly
  while `libminpocket-ui.so.2` is opened only on first use (`mp_ui_stub_load()`), replacing hand-written `dlsym`
  tables. A function called too early or missing from an older library aborts naming itself; the archive carries a
  `.note.dlopen` note naming the library. Linux on x86_64 and aarch64. The shared library and its ABI are unchanged.
- Page templates (`templates/`, T165 phase 3): twelve documented starting files built only from UI 2 components
  (settings page, list screen, list with details, picture grid, search, wizard step, task progress, message page,
  choice page, two panes, about page, Home). Each has a model, one view function and stories of its usual state and
  worst case, which run in the stories check, the lint and the Storybook. No library change.

## 2.17.0 (2026-12-18)

- Text with a line limit no longer loses its last words silently: the shelf card caption, the keyboard's error, the
  progress view's texts, the toast message and the info and action dialogs' texts now end in "..." at their limit.
  The progress view's message wraps to 6 lines (was 3). Each has a worst-case story that fails on the old code.
- The layout check reports a text limited to `style.lines` lines that is cut without an ellipsis as
  `MP_UI_LAYOUT_TEXT_CUT` (it only caught one-line text). A text that asks to be clipped (`.clip` or `.shrink`) is
  left alone.
- A drawer whose facts are taller than it scrolls them with Up and Down, two list rows a press, when nothing in it
  takes focus; they were cut at the bottom with no way to read them. The scrollbar shows where you are.
- The drawer is opaque: it sits on the `surface` colour instead of the 80% `glass`, through which the page's text
  showed behind its facts (owner choice). The `drawer` and `drawer-compact` goldens changed accordingly.
- Shelf cards can show a UI 2 icon and a short label in place of the picture (`icon`, `icon_tone`, `label`, appended
  to `mp_ui_shelf_card_props`; `MP_UI_FEATURE_SHELF_ICON`), for the empty Home's one card that says where games go
  (owner choice). Test `shelf-icon` and stories `mp_ui_shelf_card_view/icon` and `icon_longest`.
- Choice cards: the docs give the text lengths that fit 2, 3 and 4 cards (short texts only, owner); no code change.

## 2.16.0 (2026-12-18)

- WebAssembly build (live Storybook, milestone 1): `cross/wasm32-emscripten.ini` builds the library as a static
  archive with Emscripten, and `tools/wasm/build.sh` runs that build in a pinned Docker image (Emscripten 7.0.5).
  Every test passes under Node there, the goldens included. The ABI test is skipped on WebAssembly, which has no
  shared library. `_POSIX_C_SOURCE` is now set for Emscripten as for Linux.
- `stories/wasm-host.c` builds the stories as a browser module (`mp-ui-stories-web.js` and `.wasm`): it opens a story,
  steps it with the page's clock, takes button actions and hands out the repainted frame. All 173 stories draw the
  same pixels as their pictures. The story driver moved from `runner.c` to `stories/story-run.c`, shared by both.
  No change to the library or its ABI.
- Story inputs (live Storybook, milestone 3): `mp_story_text`, `mp_story_bool`, `mp_story_int` and
  `mp_story_choice` in `stories/story.h` give a story inputs that the Storybook shows as controls; everywhere else
  they return their defaults, so no picture changed. `mp-ui-stories args` lists them, `render ID OUT NAME=VALUE...`
  renders a story with some set, and the browser module gains `story_set_arg()` and `story_args()`. 18 stories
  ask for 43 inputs (texts, switches, numbers and choices of 13 components). The HUD story shows the HUD again
  when its kind or value changes, as the system does. `docs/STORIES.md` documents them.
- Story results (live Storybook, milestone 4): `mp_story_action`, `mp_story_took` and `mp_story_event` in
  `stories/story.h` report what a component returned; `mp-ui-stories render` lists them under `"actions"`. 18
  interactive stories of 17 components report theirs (rows, list, grid, choice cards, dialogs, keyboard, file
  picker, task switcher). The browser module sends them, and every button press with what took it (the element and
  its legend, else where focus moved), to `Module.onStoryEvent`; it reads the engine's routing state from
  `src/internal.h`, which only that statically linked module does. Inputs set before `story_open` apply from the
  first frame, as in `render NAME=VALUE`.
- Story scripts step by step (live Storybook, milestone 5): `stories/story-run.c` can list a script's input steps
  without running them and run one step at a time; the browser module opens a story before its script
  (`story_open_before_script`), lists the steps (`story_script`) and runs them (`story_script_step`), so each story's
  Storybook play function plays its script in the Interactions panel and checks the result. The browser module's
  frames now carry the real buffer age after a press or settle that ran several steps (only the last step's changes
  were repainted before).
- `tools/mpui_stories.py`: `render_draft` and `try_files` compile `stories/story-run.c` with the runner again (the
  MCP draft and try tools broke when the driver moved out of `runner.c`).
- The stories browser module gains `story_settle()` (run the open story until idle, as a script's press does) for the
  live Storybook's frozen time; after it, the page's clock goes on from where the engine stopped.

## 2.15.0 (2026-12-18)

- Stories (T165 phase 2): `stories/` holds 168 named examples of the 65 public components in their real states
  (`stories/story.h`, docs/STORIES.md). `mp-ui-stories` lists, renders and layout-checks them; the tests `stories`
  (no layout issue, no engine error), `stories-lint` (no screen-code lint finding) and `stories-coverage` (every public
  component has a story) run in CI.
- `tools/mpui-gallery.py`: every story rendered into one browsable page with each component's declaration and docs
  (`--single` puts the pictures inside the page).
- `tools/mpui-mcp.py`: the UI 2 reference as an MCP server for coding agents (list_components, get_component,
  list_stories, render_story, render_draft, check_stories, lint, read_doc, list_tokens); `tools/mpui_stories.py` builds
  and renders natively on Linux or in Docker, and `try` checks story files not yet in the build.
- BatteryMeter: it paints a copy of its props, so props may be a compound literal (2.14.0 read them at render and
  crashed when they had gone out of scope). Test `battery-meter` covers it.
- Layout check: `MP_UI_LAYOUT_TEXT_CUT` (`MP_UI_FEATURE_TEXT_CUT`) reports one line of text without an ellipsis cut
  mid-letter by a clipping ancestor, and such letters count at their whole width for the other kinds.
- Legend bar: as tall as what it shows (40 px, at least 40); it was 32 with its glyph and label 8 px below it, which
  screens hid with a spacer under it. The screen and step page footers and the examples take 8 px less padding under
  it, so screens that pad it look the same; one that ends with the bar now shows its whole line.
- Search input: a query wider than the field shows its end and the caret (it showed its start, the caret out of
  sight), from the first frame. Test `search`, story `long_query`.
- Choice dialog: a label wider than the dialog ends in dots inside the highlight (it ran past both); the layer keeps
  32 px above and below, so 30 choices no longer reach the screen's edges. Tests `choice-dialog`, story `many`.
- Image viewer: a detail line wider than the strip ends in dots beside the caption (it ran off the screen). Story
  `long_detail`.
- Rows: at least 16 px between a label that ends in dots and its value (they were one space apart).
- InfoField: a value word wider than the field (a path, a code) breaks between letters; it stretched the field to the
  word's width. Story `no_spaces`.
- Task switcher: with more tasks than fit, the last page is full and ends at the last task (after wrapping to it,
  the row showed it alone). Test `overlay-dialogs`, story `wrap_to_last`.
- `tools/mpui_stories.py try` rebuilds the library before it renders (it rendered with the last library built).

## 2.14.1 (2026-12-18)

- Choice dialog: a list longer than the screen (Wi-Fi's 11 priorities) no longer leaves it. The title is a fixed band
  (`heading`) above the panel, and the panel scrolls the choices; the choices keep their path (`panel/choice`), and
  short lists look as before. Test `choice-dialog`.
- Keyboard: a field that opens with its text selected draws the selection as tall as its text (32 px), inside the
  field; it was 2 px over its 30 px piece. Test `keyboard` covers it.
- Build: the desktop (SDL2) backend gets the public headers, so `-Dsdl=enabled` builds again (CI on Linux and macOS
  failed on `minpocket/ui/glyphs.h` since the 2.11.0 release).

## 2.14.0 (2026-12-18)

- BatteryMeter (`mp_ui_battery_meter`, `MP_UI_FEATURE_BATTERY_METER` 51, symbol node `MINPOCKET_UI_2.14`): the status
  bar's battery art on its own at 48 px times a whole scale, with the tray's level (0-3 bars), ALERT and BLANK states
  and icon palette, for the charging screen. Example `examples/charging`; test `battery-meter`.
- Size token `status-area` (`MP_UI_SZ_STATUS_AREA`, 52 px): the top band the system status bar covers on the device.
  A screen that leaves room for the bar uses `MP_UI_FIXED(MP_UI_SZ_STATUS_AREA)` instead of a fixed 52 px; the settings
  example does. A theme file without it keeps the default. Feature `MP_UI_FEATURE_STATUS_AREA` (50).
- Lint: MPUI009 also finds pixel art written in palette letters on a `.` background and bitmaps typed as number tables
  (arrays named for pixels, art, icons, glyphs, sprites or masks with 64 or more numbers); a generated file that is
  content, not UI, says so once with `mpui-lint: allow-file MPUInnn -- why` in its first 10 lines. Tests: the lint
  check covers both, a whole-file suppression (`tests/lint/generated.h`) and lookalikes that are not art (file
  extensions, plain tables).

## 2.13.0 (2026-12-18)

Adds (`MP_UI_FEATURE_STEP_ICON` 48, `MP_UI_FEATURE_ICON_TEXT` 49, symbol node `MINPOCKET_UI_2.13`) and a lint rule.

- Icon beside text: an icon next to a line of text is as tall as the text's capitals and centred on them (its box 6/5
  of the capitals, in a box of the line's height). `mp_ui_icon_text()` is the pair as a component; the step page and
  Settings page headers, the rail, list rows, Home's navigation and search tags follow the rule, and the layout check
  reports a pair that does not (`MP_UI_LAYOUT_ICON_TEXT`). Before, a centred row centred the icon on the text's line,
  about 2.5 pixels above the capitals at `lg`, and header icons had a fixed 40 pixels. Rail and Home navigation icons
  grow by a pixel at `sm`; the golden images of those screens changed.
- Icons: `MP_UI_ICON_CLOCK`, MinPocket's own clock on the Pixelarticons grid (`icons/clock.svg`), for date and time.
  An icon source (the OS icon families) supplies its own clock for it.
- Step page: `picture_icon` and `picture_tone` (appended to `mp_ui_step_page_props`) draw a UI 2 icon as the column's
  picture, 192 pixels square (8 times the icon grid) in a colour role: a done check in the success colour, without
  a hand-made picture. `picture` still takes an image.
- Lint: MPUI009 `hand-drawn-art` finds pictures drawn by hand: an opaque colour written into pixels outside a style
  (`0xffRRGGBB`, `alpha << 24 | 0xRRGGBB`) and pixel art spelled out in rows of `.` and `#`. The two example stand-ins
  for content (a markup tile, a system logo) carry a suppression.
- Examples: the steps example's Date and time page takes the clock and its Updates page the check.
- Tests: `icon-text` (the pair at five type sizes, and a hand-sized icon the check reports); `step-page` checks a page
  with an icon picture (192 pixels, between the title and the lines, no layout
  issue) and the clock's size; `lint` covers MPUI009.

## 2.12.0 (2026-12-18)

Fixes and a lint; no API change (no feature or symbol node).

- `tools/mpui-lint.py` (`docs/LINT.md`): checks C screen code against the UI 2 rules, like Biome for JavaScript.
  Eight numbered rules with a fix each (last id after a component, colour literals, pixel sizes, absolute positions,
  hand-painted widgets, dlsym tables, positional style fields, bad suppressions), suppressions that must give a reason,
  a JSON config and output, and an exit status for builds. `meson test` runs its own check (`lint`). The examples
  pass; the search example's header takes the header size token and its spacer became padding.
- Layout: elements left the layout once Clay's element map was full. Clay kept every element id it had ever seen and,
  past its capacity, left new elements out without an error, so their boxes could not be found: focus, scrolling and
  the layout check stopped working for them. Long lists walked row by row and screens whose pages get new ids filled it:
  the OS screen harness lost the first-run wizard's boxes after 18 pages that included the 48-network list and the
  313-zone chooser. The map now keeps only the ids the last layout declared (minpocket-clay `e8f1a03`).
- List: in a scrolling body it counts the rows that fit the body's room, not its own box. A scrolling parent never
  compresses its children, so a list that had room for nine rows kept them when an error appeared above it, the last
  rows under the footer (the first-run wizard's Wi-Fi page after a failed join).
- Tests: `id-churn` (a 3000-row list walked to its end and 64 page changes; every box still found), `layout-check`
  scene 4 (a list in a step page body when an error appears above it), `lint`.

## 2.11.0 (2026-12-18)

Adds (`MP_UI_FEATURE_LAYOUT_CHECK` 47, symbol node `MINPOCKET_UI_2.11`) and fixes layouts that could leave the screen.

- Layout check: `mp_ui_layout_issues()` reports elements outside the screen, outside a parent box or over a sibling;
  `MP_UI_LAYOUT_CHECK=1|abort|dump` logs them to stderr on every layout. Golden scenes and example runs fail on any.
- Step page fixed frame: header at the top, footer at the bottom, the body one scrolling region between them that keeps
  focus in view. 2.10.0 let a long body push the footer off the screen (the first-run wizard's Date and time step).
- `mp_ui_step_page_props.lines_beside` (appended): the first lines side by side (a clock and its date); line types
  `lg` and `xl` accepted.
- Choice cards are flexible by default: they share the row's width and are as tall as their content (`edge` > 0 still
  gives squares). 2.10.0 sized squares from the last layout, which overflowed in a scrolling body.
- Grid: its tiles are sized from the grid's width less the scrollbar; they pushed the grid out by the scrollbar width
  when there was more than a page.
- List: its rows clip, so the list shrinks to the room it is given, and it counts the rows that fit again within the
  same step when a layout resizes it. A list under a search field kept its old height when the legend came back as the
  keyboard closed, 15 px past the screen, with the focused row cut off (the first-run wizard's timezone chooser).
- Tests: unit test `layout-check` (the step page's worst case at 960x720, every row walked with the footer fixed and
  no issue; a search list whose legend comes back keeps its focused row whole), golden `step-page-worst`; scenes resized where they were too small for their content (two-pane,
  gallery, viewer and step pages 720x480, progress 640x420, row 192x136) and bottom room under the search scene's
  and example's legend bar, whose glyphs were cut by the screen edge.

## 2.10.0 (2026-12-17)

Adds (`MP_UI_FEATURE_SKIP_DISABLED` 43, `MP_UI_FEATURE_CHOICE_CARDS` 44, `MP_UI_FEATURE_STEP_PAGE` 45,
`MP_UI_FEATURE_ROW_ACCEPT` 46, symbol node `MINPOCKET_UI_2.10`), with one change of meaning the owner accepted.

- Changed meaning: a disabled row, field or button is no longer focusable. Up/Down go past it, a focus request on it
  is refused, and when the focused element becomes disabled focus moves to the nearest enabled one in its focus group
  (proposal 0016). Its Info can no longer be opened.
- `mp_ui_list_props.enabled` and `mp_ui_grid_props.enabled` (`mp_ui_enabled_fn`): rows or tiles that cannot be
  focused; moves and pages pass them and Accept is never taken there.
- `mp_ui_row_props.accept`: Accept's legend of a switch, slider, select or nav row ("Next").
- Choice cards: `mp_ui_choice_cards()`, a row of 2 to 4 square cards for a one-time choice (proposal 0017).
- Step page: `mp_ui_step_page_begin()`/`mp_ui_step_page_end()` and `MP_UI_STEP_PAGE`, the page of a short sequence:
  header, centred column, the screen's body, step dots and legends (proposal 0017).
- Example `examples/steps` rebuilt on them; unit tests `skip-disabled`, `choice-cards`, `step-page`; goldens
  `step-page-rows`, `step-page-cards`, `step-page-centred`.

## 2.9.0 (2026-12-17)

Adds only (`MP_UI_FEATURE_STEP_DOTS` 42, symbol node `MINPOCKET_UI_2.9`).

- Step dots: `mp_ui_step_dots()`, a row of small squares that says where a screen is in a short sequence (steps:
  `count` dots, the `current` one a wider accent bar that slides when it changes) or that something is working (busy:
  three dots, the lit one moving every 400 ms, still with reduced motion). Never focusable; the host places it
  (proposal 0015). Example `examples/steps` (mp-ui-steps), unit test, golden `step-dots`.

## 2.8.1 (2026-12-16)

- Media list: a row's backdrop art starts at half the row and fades in over 30 % of the row (was a third, over
  half), so the brief and detail text stay readable over bright art. Appearance only; no API change.

## 2.8.0 (2026-12-16)

Adds only (`MP_UI_FEATURE_LEVELS`, symbol node `MINPOCKET_UI_2.8`), for the one presenter of proposal 0014: images
composed by the host's GPU, the rest painted by the CPU, as the default way MinPocket shows every screen and app.

- `mp_ui_set_external()`: the host composes pictures (`MP_UI_EXTERNAL_PICTURES`, as `mp_ui_set_external_pictures()`),
  plain image elements too (`MP_UI_EXTERNAL_IMAGES`), and the output is split into levels instead of holes
  (`MP_UI_EXTERNAL_LEVELS`).
- Levels: `mp_ui_levels()`, `mp_ui_level_pictures()` and `mp_ui_render_level()`. A level is its pictures under its UI;
  a new one starts only where a picture would cover UI drawn before it (at most `MP_UI_MAX_LEVELS`, then a hole for
  an opaque picture or the CPU for any other), so the composed frame equals the software render. Plain fills a
  picture lands on (a row's or panel's background) are handed to the host as 1x1 images of their colour instead of
  starting a level, so a list of rows with art is one level.
- Overlay dialogs over a Backdrop fade only their panel, not a full-screen box, and a picture the host composes
  (a level picture) no longer marks the UI as changed when it appears, goes or changes: opening a dialog repaints
  the panel on the CPU, not the whole screen, each frame of its fade.
- Backdrop: `mp_ui_backdrop_props.sharp` and `.blurred` (appended): a host composing pictures that made both copies
  itself (a GPU) names them as picture handles; nothing is copied or blurred on the CPU, and source may be NULL.
- Backdrop: a host composing images (`MP_UI_EXTERNAL_IMAGES`) gets the sharp and blurred copies, the blurred one at
  the crossfade's opacity, so the crossfade costs the CPU nothing and each copy is uploaded once.
- `mp_ui_role_color()`: a colour role of the engine's current theme (the background the host draws under level 0).
- `mp_ui_set_placement()`: keeps the image element declared last on the CPU (`MP_UI_PLACE_CPU`), for small images
  that change rarely.
- Tests: `levels` (composed equals the software render through a script of moves, a modal, fades and more split
  points than levels; damage-only level buffers), and every golden scene is also composed with levels and compared
  with its software render. `mp-ui-bench` gains "media move, art composed by the host".

## 2.7.0 (2026-12-15)

Adds only (`MP_UI_FEATURE_SEARCH`, symbol node `MINPOCKET_UI_2.7`), for MinPocket's game search (proposal 0013,
request R13 / T068, design E2 approved by the owner on 2026-12-15).

- Floating keyboard: `mp_ui_keyboard()`, the PocketKeys keys alone at the bottom centre, with no panel or scrim,
  editing a buffer the screen shows itself on every key; it reports changes, Start and B, and slides in and out.
- Search input: `mp_ui_search_input()`, a full-width box with a magnifier, the text with a caret while typing, and a
  right-aligned result count.
- Media list: `mp_ui_media_list()`, virtualised banner rows with a thumbnail, a backdrop faded to the left and a
  one-line title over a brief line ("GBA / 2002") with the location tags at its right end; the focused row grows
  with a two-line heading (given by the screen, or the title wrapped) and a detail line, the tags staying in the
  bottom right corner, and growing and
  scrolling are animated. Optional fuzzy-match ranges drawn in the accent colour (`show_matches`, off by default).
- Keyboard labels: `cancel` in `mp_ui_keyboard_props` and (appended) `mp_ui_text_field_props` names B's legend,
  as `confirm` names Start's; NULL keeps "Cancel".
- Keyboard legends (the text field's too): each glyph is centred by its drawn part, so the rectangular L2, R2, Start
  and Select glyphs line up with the round ones; labels put their capitals on the glyphs' centre line; the legends
  spread evenly between the outer keys of the top row instead of packing in the middle.
- Icons `MP_UI_ICON_CARTRIDGE`, `MP_UI_ICON_SD_CARD` and `MP_UI_ICON_HANDHELD` (MinPocket's own, LGPL-2.1-only).
- Test `search`, goldens `search-typing`, `search-results` and `search-empty`, the `mp-ui-search` example and its
  smoke test, and a "media move" case in `mp-ui-bench` (frame time of a grow and scroll with art).

## 2.6.0 (2026-12-10)

Adds only (`MP_UI_FEATURE_FOCUS_WRAP`; no new symbols), so screens move like the MinPocket OS Settings (request R6
from the recovery).

- Focus flag `MP_UI_FOCUS_WRAP`: Up/Down from inside the element stay inside it and wrap from one end to the other;
  Left/Right are not affected, and a wrap outside a dialog does not hold the dialog's rows.
- The page and the rail set it: Down on the last rail item goes to the first and Up on the first to the last; inside
  a page Up/Down wrap between the top and last rows and never leave the page for the rail. Test `focus-wrap`.

## 2.5.0 (2026-12-10)

Adds only (`MP_UI_FEATURE_BUTTON`, `MP_UI_FEATURE_PROGRESS_VIEW`, symbol node `MINPOCKET_UI_2.5`), for the MinPocket
recovery's restore screen and any long task (proposal 0011).

- Button: `mp_ui_button()`, one focusable action as wide as its label, for an action that is not a list entry. Test
  `button`.
- Progress view: `mp_ui_progress_view()`, the middle of a long-task screen, centred: a picture, the title, a subtitle,
  then the bar, a large percentage and a hint while running, or a message and a button when done or failed (the
  message in the danger colour). Test `progress-view`, goldens `progress-running`, `progress-done` and
  `progress-failed`, the "Install update" row of the settings example and its smoke test.

## 2.4.0 (2026-12-10)

Adds only (`MP_UI_FEATURE_DATETIME`, symbol node `MINPOCKET_UI_2.4`), for manual date and time in MinPocket's
Settings (proposal 0010).

- Date and time picker: `mp_ui_datetime_field()` (a settings row) and `mp_ui_datetime_dialog()` (without a row) open
  a date picker (year, month, day) or a time picker (hour, minute, AM/PM with `hour12`) as a modal panel; Left/Right
  choose the field, Up/Down step it with hold-to-repeat, values wrap, the day follows the month and leap years, and
  `min`/`max` bound the value. `mp_ui_datetime_format()` gives the row's text. Test `datetime`, goldens
  `datetime-date`, `datetime-time` and `datetime-time12`, the System page of the settings example.
- Glyphs `MP_UI_GLYPH_UP` and `MP_UI_GLYPH_DOWN` (D-pad up and down) for legends.
- Fix: `tests/test-input.c` declared a box with no style arguments, which `-Wpedantic -Werror` refuses.

## 2.3.0 (not tagged; released with 2.4.0)

Adds only (`MP_UI_FEATURE_RAIL_LIST`), for the MinPocket recovery screens.

- `mp_ui_rail_with()` with `mp_ui_rail_props.list`: the rail's items as a plain list from the top instead of sharing
  its height. `mp_ui_rail()` is unchanged.
- Fix: disabled rows drew their label in the value colour; now muted, as setting rows do.
- Fix: a focus group forgot its last focused element a few frames after focus left it, so Back to a rail landed on
  the first item.
- Status meter `MP_UI_STATUS_METER_USB`: a cable connection, in the Wi-Fi meter's pixel art and palette.

## 2.2.1 (2026-12-09)

- Keyboard: key letters at type `sm` (scale 3, the UI 1 keyboard's size) instead of `lg`. At `lg` the 60-pixel text
  cell was taller than the 49-pixel key, so descenders (g, j, p, q, y) ran past or into the key's bottom edge.

## 2.2.0 (2026-12-09)

Static linking for programs that cannot load the system library (the planned MinPocket recovery), and a smaller
library. Adds only: no API or ABI change, every golden identical to 2.1.0. The same code as 2.2.0-pre.1.

## 2.2.0-pre.1 (2026-12-09)

- Build option `static_library` (off by default): also builds and installs `libminpocket-ui.a`, the same objects as
  the shared library with each function and data object in its own section, so a static program linked with
  `--gc-sections` keeps only what it uses. `pkg-config --static` adds `-lm`. New tests `static` (a screen linked
  from the archive renders and repaints a focus move) and `static-gc` (smaller than the whole archive). Checked on
  glibc and musl (aarch64). The shared library, its ABI and the default build are unchanged.
- Clay now comes from the MinPocket fork [minpocket-clay](https://github.com/mriverodorta/minpocket-clay) (branch
  `minpocket`, commit `8c225b5`): Clay 0.14 with the three earlier patches as fork commits, plus
  `CLAY_DISABLE_DEBUG_VIEW`, which the library now defines. Clay's debug view, never used but always reachable, is
  no longer compiled in: about 40 KB less code in the shared library (release build) and about 20 KB less in a
  static program. `vendor/clay/patches/` is gone; the fork's `MINPOCKET.md` lists the changes. Layout and every
  golden are unchanged.

## 2.1.0 (2026-12-09)

Font and icon styles (proposal 0008, done): hosts give the engine a text face and an icon source, and every
component, markup screen and canvas follows them; without either nothing changes (every golden is identical to
2.0.0). Adds only, symbol node `MINPOCKET_UI_2.1`. The same code as 2.1.0-pre.2.

## 2.1.0-pre.2 (2026-12-09)

Proposal 0008, milestone 3 device fix.

- The confirm and edit dialogs grow by the extra height of three body lines when a text face has a taller line box,
  so the body no longer runs into the buttons (seen on the MP1 with Source Sans 3). Without a face the panel stays
  280 and every golden is unchanged.
- Tests: `glyphs` checks the dialog body stays above the buttons with and without the fake face.

## 2.1.0-pre.1 (2026-12-09)

Proposal 0008, milestone 1: font and icon styles in the library. Adds only (symbol node `MINPOCKET_UI_2.1`).

- `glyphs.h`: `mp_ui_set_text_face()` and `mp_ui_set_icon_source()` (features `MP_UI_FEATURE_TEXT_FACE` = 33,
  `MP_UI_FEATURE_ICON_SOURCE` = 34). A host supplies 8-bit glyph coverage, face metrics and kerning, and icon coverage;
  the engine measures, lays out, clips and blends them on every canvas (oriented and layer canvases included).
- One text path: Clay measurement, line boxes, the ellipsis, the clip of descenders, markup line spacing and the
  list title scroll all go through the face. A type token of scale `s` asks for capital height `7 * s`; line height
  follows the face's line box (`style.line_rows` = twelfths of it).
- The status bar always keeps built-in Monogram and icons.
- Without a face or source nothing changes: every golden is identical to 2.0.0.
- Tests: `glyphs` (a fake proportional face with a taller line box and a fake icon source).

## 2.0.0 (2026-12-09)

The first stable release. UI 2 is the only MinPocket UI: the MinPocket OS draws Home, Settings, the tray and its
dialogs with it and every first-party app runs on it; the UI 1 library (`libminpocket-ui.so.1`) left the OS and its
SDK in this phase (T124 phase 7, milestone 7). The API and ABI are those of 2.0.0-pre.30, now frozen for 2.x: later
2.x releases add functions, fields at the end of `size`-tagged structs and features, and never change or remove them.

- Examples: `examples/app-template`, a MinPocket app to start from: a Screen with a list, an info and a confirm
  dialog and the hint bar, run on the device by the MinPocket UI 2 app host (`app.c`, `manifest.json`, `Makefile`
  with `preview`, `app` and `package` targets) and on a desktop by `preview.c`, which steps it with simulated buttons
  using only the public API.
- Docs: `docs/APP-TEMPLATE.md` walks through the template (model and declare, the app host, the preview, building,
  packaging, installing, the manifest). The README states the 2.0.0 status and points app authors to the template.
- Tests: `app-template` (suite `examples`): list, Open dialog, Remove dialog and Back on the template's screen.
- The MinPocket device runtime for this release is `minpocket-ui2` `2.0.0-r1` (it sorts after every `2.0.0-pre.N`,
  so apps that ask for a pre-release accept it).

## 2.0.0-pre.30 (2026-12-08)

Phase 7, milestone 6a: the tray's battery and Wi-Fi drawn by UI 2.

- StatusBar: meters (`MP_UI_FEATURE_STATUS_METERS`): `mp_ui_status_item.meter` draws the battery (0-3 bars, critical
  in danger, blank for a blink) or Wi-Fi (0-3 arcs, joining with a fade step, offline) Pixelarticons art from plain
  values, in the theme's icon palette (`meter_palette`, 13 colours; NULL = Storm), at the MinPocket tray's sizes.
  The host keeps the timing. Fields appended; older callers keep their behaviour. A meter is painted at render from
  the item array and palette, which stay valid until the next declaration.
- Tests: `status-bar` (meter widths, older callers), `golden-status-meters`, `api` (feature list).

## 2.0.0-pre.29 (2026-12-08)

Phase 7, milestone 4c: the keyboard shortcut page of Settings (button glyphs as values).

- Setting row: `value_glyph` (`MP_UI_FEATURE_SETTING_GLYPHS`) shows an icon id, such as a button glyph, as the value
  of a value or select row in place of its text.
- Choice dialog: `mp_ui_choice_dialog_glyphs()` draws an icon id before each choice's label.
- Tests: `setting-row` (a glyph value draws; the glyph dialog picks and closes), `api` (feature list).

## 2.0.0-pre.28 (2026-12-08)

Phase 7, milestone 4a: Settings drawn by UI 2 from the theme's markup.

- Setting row: `mp_ui_setting_row()` (`MP_UI_FEATURE_SETTING_ROW`) draws a row of the settings family (value, nav,
  switch, slider, select) from a given state, not focusable and reading no input, for markup `setting` nodes whose
  collection holds focus. The slider and switch rows share its track drawing.
- Tests: `setting-row` (fills its box, not focusable, focused look), `golden-setting-rows`, `api` (feature list).

## 2.0.0-pre.27 (2026-12-08)

Phase 7, milestone 2b: new tray items (owner choices: headphones and muted audio items, task and app items in theme
colours, UI 2 icons).

- StatusBar: glyph items (`MP_UI_FEATURE_STATUS_GLYPHS`): `mp_ui_status_item.glyph` draws an icon id in the tone colour
  at `mp_ui_status_bar_props.glyph_size` (30). Both fields are appended; older callers keep their behaviour.
- Icons: `MP_UI_ICON_HEADPHONE`, `_VOLUME_X`, `_DOWNLOAD`, `_TASK` (Pixelarticons clipboard-note) and `_WARNING`
  (warning-diamond), vendored from Pixelarticons 2.4.2.
- Tests: `status-bar` (glyph widths, unknown ids, older struct sizes), `golden-status-glyphs`, `input` (icon range),
  `api` (feature list).

## 2.0.0-pre.26 (2026-12-08)

Phase 7, milestone 2a: the system tray moves to UI 2 (owner choices: its own display plane, the approved look, tokens
only, extra items newest first while they fit).

- StatusBar: `mp_ui_status_bar()` (`MP_UI_FEATURE_STATUS_BAR`), the tray row at the top right. Reserved items keep
  their widest width at the right; extra items go to their left, newest leftmost, while the row fits `max_width`; items
  slide in and out by their width (out-cubic, 800 ms), and the engine is idle while nothing moves.
- Tests: `status-bar` (reserved widths, order, slides, the fit rule, idle), `golden-status-bar`, `api` (feature list).

## 2.0.0-pre.25 (2026-12-08)

Phase 6 (Home), milestone 6: the Library page becomes a screen of the Home markup (owner: "keep an empty Library page
because we will build it later").

- Markup: `mp_ui_markup_open()` and `mp_ui_markup_back()` (`MP_UI_FEATURE_MARKUP_SCREENS`) let the host run the
  `screen:<name>` and `back` actions itself: an opened screen goes on the back history with the node that had focus,
  and Back returns to it. `mp_ui_markup_show()` still clears the history.
- Tests: `markup` (open and back from the host, and Back on the opened screen, return focus to the node it left),
  `api` (feature list).

## 2.0.0-pre.24 (2026-12-08)

Phase 6 (Home), milestone 5 (owner: "a lot of frame drops while the tray bar is loading and if you start moving the
game selection carousel", in the first seconds after boot while Home draws UI 2 in software).

- Canvas: a scaled image or picture works out each destination column's source column once per draw instead of
  dividing for every pixel, and a picture on an upright target writes along the row. Same pixels; a full-screen
  faded picture on the MP1 (Cortex-A55) takes 19 ms instead of 25.
- Tests: `canvas` (scaled images, up and down, clipped and on a turned canvas, match the source pixel formula).

## 2.0.0-pre.23 (2026-12-08)

Phase 6 (Home), milestone 5 (owner: "it boots to home the first screen is showing good but then a quick jump to an empty
carousel").

- `mp_ui_step`: a declaration that needs a box of the layout it just made (a shelf's width, an outside frame's size on
  their first layout) asks to run again at once; the step now does that itself (twice at most) before returning. A
  host that renders after every step no longer shows a fresh engine's first frame with an empty shelf.
- Tests: `markup` (one step on a fresh engine lists the shelf's cards; fails without the change).

## 2.0.0-pre.22 (2026-12-08)

Phase 6 (Home), milestone 5: the boot snapshot is drawn by UI 2 (owner: "make the update for the first frame to use the
ui 2").

- Markup: a `border_position: outside` frame takes its size from the node's box in the last layout; on the node's first
  layout there is none, and the frame was a dot until something else declared the screen again (a host that steps only
  on changes, such as the launcher's boot snapshot, kept it). It now asks for one more declaration at once.
- Tests: `markup` (the first step asks to run again at once and declares again).

## 2.0.0-pre.21 (2026-12-08)

Phase 6 (Home), milestone 4 step 3, owner's third review: "when focusing on one section navigating with the arrow keys
we should never change section by default unless explicitly intended".

- Up/Down at either end of a markup collection with no declared target wrap to the other end of the same column; a
  shelf or carousel keeps its item. Neither leaves by the engine's spatial move any more (the Home rail went from
  Search to the content on Up). A declared `navigation` target still leaves. Held keys keep cycling.
- `mp_ui_list` always takes Up/Down and wraps at its ends; `mp_ui_list_params.wrap` is deprecated (no effect). The
  grid (`mp_ui_gallery`) wraps Up/Down within the column; Left/Right are unchanged.
- Tests: `markup` (list wrap both ways, shelf keeps focus), `collections`, `gallery`.

## 2.0.0-pre.20 (2026-12-08)

Phase 6 (Home), milestone 4 step 3 review (owner's feedback on the device: "the text is being cut off ... this needs to
be fixed in general everywhere not case specific").

- Text descenders: glyphs are drawn from the line top, so with `line_rows` below 12 the tails of g, j, p, q and y
  reach below the line box. A text's own clip (a one-line ellipsis) now cuts only horizontally, and a clipped
  multi-line text keeps its last line's descenders. Containers still clip as declared.
- `style.icon_fit` and markup `icon_fit: true` (`MP_UI_FEATURE_ICON_FIT`, feature 26): an icon fills its box, centred,
  with coverage alpha at the edges, as v1 draws Pixelarticons in its 32-pixel icon font. The Home rail's icons draw at
  v1's size with it. Example: `mp-ui-home-proto`'s play legend.
- Markup navigation `return: true`: the move goes back to the node focus came from when it is still there, else to
  `target` (the Home rail's Right returns to Recently added when focus came from there).
- An element placed with x/y (a markup overlay's child) still escapes every clip, but no longer its scroll container:
  Home's games cards stayed drawn over the details when focus scrolled down to Recently added.
- `MP_UI_SCROLL_Y_START` keeps its position while focus is outside the column (Home's page went back to the games
  when the rail opened from Recently added).
- With external pictures, a picture with neither a handle nor an image no longer clears the output under it (Home's
  Recently added cards without art lost their panel and caption). Test: `input`.
- Glyphs L, R, L2 and R2 take v1's shoulder-button outline (stepped top) and L and R read L1 and R1, as v1's legends.
- Golden: `markup-home` (the play legend's "y" keeps its tail), `two-pane` (L1 and R1 glyphs).
- Tests: `input` (icon_fit scale and coverage), `markup` (return navigation), `markup-compiler` (icon_fit rules),
  `api` (feature 26).

## 2.0.0-pre.19 (2026-12-08)

Phase 6 (Home), milestone 4 step 3a (owner: "Start step 3"). The icons v1 Home's navigation and preview video use,
so a markup host binds them as icon ids drawn in the text colour, as v1 tints them. `MP_UI_FEATURE_HOME_ICONS`
(feature 25).

- `icons.h` (appended): `MP_UI_ICON_SEARCH`, `_HOME`, `_STAR`, `_DENO`, `_PLAY`, `_STOP` (Pixelarticons 2.4.2, the
  pinned commit; search, home and star identical to the OS's vendored copies; play, stop and deno fetched from the
  same commit with the owner's OK).
- `mp_ui_markup_focused_source()`: the binding of the collection holding focus, so a host follows which collection
  its screen-level bindings describe (v1 `mp_ui_scene_focused_source()`; milestone 4 step 3c).
- `mp_ui_markup_focus_source()`: focus the collection bound to a source (v1 `mp_ui_scene_focus_source()`).
- Example: `mp-ui-home-proto`'s rail and video legend use them in place of stand-ins (Search, Library, Achievements,
  Network, the play legend).
- Tests: `input` (each new icon 24x24, the next id unknown), `api` (feature range), `icons` (`gen-icons.py --check`).

## 2.0.0-pre.18 (2026-12-08)

Phase 6 (Home), closing milestone 3 (owner: "do the speed test update the proposal and the markup options so we can
fully close and start with m4"). The markup options that were accepted and ignored now work, through public SDK
pieces any application can use. `MP_UI_FEATURE_MARKUP_OPTIONS` (feature 24).

- `MP_UI_OVERFLOW_SENTENCE`: text cut at `lines` ends its last line at the last sentence end in it (v1 Home's rule:
  . ! ? with closing quotes or brackets, not after listed abbreviations or single capitals), else "...".
- `MP_UI_SCROLL_Y_START`: a scroll column that brings the child holding focus to its top (past the content's end if
  need be), easing over the base duration, without a scrollbar.
- `mp_ui_style` (appended): `z` (drawing order 0-99 of floating elements, inherited by floating descendants; a
  stack's first child with `z` floats), `hidden` (laid out, not drawn), `min_h_px` with `MP_UI_PX_MIN_H`.
- Shelf: `MP_UI_SHELF_CENTER` (the focused card centred, a carousel) and `mp_ui_shelf_props.wrap` (appended): Left
  and Right wrap at the ends; centred, the row loops and steps take the short way.
- Markup: `overflow: sentence`, `anchor: last-line`, `reserve_lines`, `layer`, `carousel` (centred, `wrap`),
  `focus-start` columns and `opacity: 0` (hidden) use them. Golden `markup-home` updated: a caption faded to 0 was
  drawn at 1/255 and is now not drawn (3,888 pixels, one level).
- Fixed: a stack's floating children (not placed with `position`) stay inside their parent's clip. A shelf card cut by
  the row's edge drew its caption band whole, over the rail (seen mid-scroll; a carousel rests with cut cards).
- Example: `mp-ui-home-proto --carousel` (smoke test `home-proto-smoke-carousel`).
- Tests: `engine` (sentence and abbreviation, z over a later sibling, hidden, min height, focus-start ease and
  overshoot), `home` (carousel centred, ends, wrap the short way, focus moved by the screen), `markup` (a fourth
  fixture screen with the options; screen count 4 in `markup` and `markup-compiler`).

## 2.0.0-pre.17 (2026-12-07)

Phase 6 (Home), milestone 3 follow-up (owner: "Yes, add line height").

- `mp_ui_style.line_rows` (appended) and `MP_UI_FEATURE_LINE_HEIGHT` (feature 23): line height in font rows, 1-12,
  inherited by text; 0 keeps the whole 12-row Monogram cell. Glyphs are drawn from the line top, so their descenders
  reach into the space below a shorter line.
- Markup sets 10 rows on each screen, the v1 Home line height: multi-line theme text is as tall as in v1, so theme 0's
  Consoles shelf stays on screen and theme 1's description shows three lines again. Goldens `markup-home` and
  `markup-menu` updated.
- Test `engine` checks inherited, own and capped line heights.

## 2.0.0-pre.16 (2026-12-07)

Phase 6 (Home), milestone 3 of proposal 0006: theme markup (owner answer 2: today's theme JSON keeps working, no
format break).

- Markup: `<minpocket/ui/markup.h>`, `mp_ui_markup_load()`, `_validate()`, `_free()`, `_identity()`,
  `_screen_count()`, `_screen_name()`, `_show()`, `_current_screen()`, `_focus()`, `_element()` and `_declare()`
  (11 symbols in the 2.0 node), and `MP_UI_FEATURE_MARKUP` (feature 22). The interpreter declares theme screens
  through the public C API, with the v1 rules for bindings, navigation, actions and screen history. `docs/MARKUP.md`.
- Compiler: `tools/mp-ui-markup.py`, installed as `mp-ui-markup`; byte-identical output to the OS compiler for every
  theme it accepts (the four native themes and five ES-DE ports), plus the rejections for unknown props (named),
  missing tokens and unreachable focus.
- `mp_ui_style` (appended): `exact` with `gap_px`, `pad_px`, `radius_px`, `border_px`; `position` with `x`, `y`;
  `anchor`; literal colours `bg_argb`, `fg_argb`, `border_argb`; `shrink`.
- `clip` only clips drawing; children of a clipped box still shrink to fit (Clay patches 0002 and 0003). Golden
  `drawer-compact` now shows the scrollbar of its overflowing info pane.
- A single-line text that is centred or end-aligned and wider than its box is ellipsized from its start.
- Tests `markup` and `markup-compiler`; goldens `markup-home` and `markup-menu` from a synthetic fixture theme;
  smoke test `markup-preview-headless`.
- `examples/markup` (`mp-ui-markup-preview`): previews a compiled theme with placeholder content.

## 2.0.0-pre.15 (2026-12-07)

Phase 6 (Home), milestone 2 of proposal 0006: the Home components, for draw path 3 (owner decision: UI 2 draws its
layer, the GPU composes the pictures).

- `style.opacity` (appended; 0 = unset): an element and its children at a fixed opacity. A style with `size` 0 now
  covers the fields up to 2.0.0-pre.4, so the appended field reads as unset for callers built before it.
- Picture: `mp_ui_picture()` with a host handle, edge fades and the curved mask of v1 Home's background.
- External pictures: `mp_ui_set_external_pictures()` and `mp_ui_pictures()`; pictures clear their part of the UI's
  output and are listed for the host's compositor with their final opacity.
- Shelf: `mp_ui_shelf()` (virtualised horizontal cards, v1 scrolling, focus growth, preload window) and the default
  card `mp_ui_shelf_card_view()` (focus frame, caption fading with growth).
- NavRail: `mp_ui_nav_rail()` with the opening drawer and the shortcut legend.
- BackdropArt: `mp_ui_backdrop_art()` with an optional spring cross-fade.
- `MP_UI_FEATURE_HOME` (feature 21); seven symbols added to the 2.0 node.
- Test `home`; goldens `home`, `home-drawer`, `home-shortcuts`.
- The source audit no longer scans approved golden images as text (a picture without zero bytes matched the address
  patterns); an unlisted or changed one still is.
- `examples/home-proto` (`mp-ui-home-proto`): the MinPocket default Home declared with the public API and timed while
  a direction is held (proposal 0006, milestone 1), now built from the Home components. Smoke tests for paths 1 and 3.

## 2.0.0-pre.14 (2026-12-07)

Phase 5 (apps): the cost of a D-pad step (owner decision on the File Manager per-tap CPU).

- The focus look of every component (list rows, settings rows, dialogs, pages, task switcher, pane headers) changes
  at once instead of easing with the snappy spring. A step now draws one frame instead of about seven; on the MP1 a
  File Manager step cost 12.5 ms of CPU against v1's 1.5 ms. Movement (list and grid scrolling, drawers, toasts)
  still animates. No API change.
- Fixed: Clay kept a record for every clip element ever declared (each one-line ellipsized text is one) and scanned
  them all for every clip element, so layout slowed as a session browsed (about 4x after 4,000 list rows). The layout
  now drops the records of elements no longer declared after each pass.
- Test `collections`: a step leaves nothing to animate; layout keeps its cost after a 4,000-row walk.
- Fixed after the tag (examples only): `mp-ui-picker` passed a 1,024-byte buffer to `realpath()`, which needs
  `PATH_MAX`; glibc builds with `_FORTIFY_SOURCE` aborted the `picker-headless` smoke test. The library is unchanged.

## 2.0.0-pre.13 (2026-12-07)

Phase 5 (apps): the owner's answers to the Scraper review.

- `mp_ui_screen_end_tone()` with `mp_ui_tone` (neutral, info, success, warning, danger): a Screen's status line in a
  tone for notices, in the theme's role colours. `mp_ui_screen_end()` stays the neutral, muted line
  (`MP_UI_FEATURE_SCREEN_TONE`, feature 20; symbol added to the 2.0 node).
- TextField values may be up to the new size token `field` (`MP_UI_SZ_FIELD`, 400 px) wide instead of the slider
  track (144 px), so usernames show in full (about 22 characters).
- Golden `screen-tone`.

## 2.0.0-pre.12 (2026-12-07)

Phase 5 (apps), milestone 8 follow-up: a smooth gallery scroll.

- The flow grid (`MP_UI_GRID_FLOW`) eases its scroll to the focused row with the snappy spring (200 ms) instead of
  jumping a row per step; a held direction now scrolls at 30 fps on the MP1 (was one frame per repeat, 12 fps).
  `mp_ui_grid_view` reports the tiles at the drawn position. Reduced motion keeps the jump. No API change.
- Test `gallery`: the eased scroll and the reduced-motion jump.

## 2.0.0-pre.11 (2026-12-07)

Phase 5 (apps), milestone 7: the Picker, on List.

- `mp_ui_file_picker()` with `mp_ui_picker_props`, `mp_ui_picker_entry` and `mp_ui_picker_event`: a file or folder
  picker over the whole output (Screen, virtualised List, EmptyState, Places menu). The app supplies the directory
  model; the picker reports enter, up, place, chosen file, chosen folder or cancelled (`MP_UI_FEATURE_PICKER`,
  feature 19). The names do not clash with the v1 picker of minpocket-picker.h.
- `examples/picker` (mp-ui-picker): the picker over a real folder tree with opendir/readdir, headless with actions.
- Golden `picker`; test `picker`; smoke test `picker-headless`.

## 2.0.0-pre.10 (2026-12-07)

Phase 5 (apps), milestone 5: Canvas, for the input tester.

- `mp_ui_canvas()` with `mp_ui_canvas_props` (paint callback, user data, revision): custom painting inside the layout,
  clipped to its box and repainted only where it changed; an unchanged revision repaints nothing
  (`MP_UI_FEATURE_CANVAS`, feature 18).
- Painter: `mp_ui_paint_fill`, `mp_ui_paint_frame`, `mp_ui_paint_circle`, `mp_ui_paint_disc`, `mp_ui_paint_text`,
  `mp_ui_paint_text_width` and `mp_ui_paint_color` (theme role colours), in logical pixels from the box, scaled and
  turned by the engine.
- Golden `canvas`; test `paint` (placement, clipping, revision damage, scale 2).

## 2.0.0-pre.9 (2026-12-07)

Phase 5 (apps), milestone 4: the owner's compact drawer (round 5) and its animation.

- `mp_ui_info_title()` and `mp_ui_info_fact()`: the compact form of the information rows. A title in small type,
  at most two lines and ellipsized after that; a fact is one extra-small line, the muted label then its value.
- Text with `lines > 1` and `MP_UI_OVERFLOW_ELLIPSIS` is now at most that many lines tall and ends its last line
  with "..." when more text follows (before, the hidden lines kept their height and nothing showed the cut).
- Drawer: slides over the new duration token `drawer` (`MP_UI_DUR_DRAWER`, 500 ms; it was `base`, 167 ms). Its
  first frame no longer shows it fully open (a 0 px slide width meant "fit the content"). Content taller than the
  room is clipped above the legend (vertical scroll clip) instead of pushing the legend off the screen.
  While it slides out it keeps its rows' width: its footer stays the same height without legends (it showed the
  screen's own legends, whose width stretched the panel and rewrapped the title).
- Golden `drawer-compact`.

## 2.0.0-pre.8 (2026-12-06)

Phase 5 (apps), milestone 4 redesign: the Screenshots app as the owner approved it in the round 3 mockups.

- `mp_ui_screen_props.compact`: the title is a label in the system tray bar's row, in the tray's text size; no
  status line; the legend bar is inline with even space above and below.
- `mp_ui_grid_props.layout = MP_UI_GRID_FLOW`: pictures only, filling the width at their shape with 10 px gaps; the
  grid scrolls by pixels to keep the focused row whole, so the next row shows in part. The focus ring is inside the
  focused picture; GridTile drops its caption in this layout.
  Without pictures its EmptyState wraps inside the screen (golden `gallery-flow-empty`): the cells clip only while
  they hold tiles.
- `mp_ui_drawer_begin()`/`mp_ui_drawer_end()`: a panel that slides in from the right over the page as a modal layer,
  on the new translucent `MP_UI_C_GLASS` colour (surface at 80 %), with its own inline legends.
- `mp_ui_info_section()` and `mp_ui_info_field()`: rows of facts for drawers and details panes.
- ImageViewer: `toggle` picks the button that hides and shows the strips; `info` adds an information drawer on Info
  (Y), makes Accept (A) the toggle by default and hides the bottom strip's legends while the drawer is open; the top
  strip leaves the tray bar's row free and splits the caption (left) and the detail (right); the bottom strip's
  legends are inline. Open it with `*hidden` set to show the picture alone first.
- `MP_UI_LEGEND_INLINE`: legend items as tall as their content, glyphs and labels centred on one line.
- Tokens: colour `glass` (`recess/204`), sizes `tray` (44, the tray bar's row) and `drawer` (400).
- Goldens `gallery-flow` and `drawer`; `viewer` updated for the new strips.

## 2.0.0-pre.7 (2026-12-06)

Phase 5 (apps), milestone 4: Grid and ImageViewer, for the Screenshots app.

- `mp_ui_grid()` and `mp_ui_grid_tile()` (`MP_UI_FEATURE_COLLECTIONS`): a page of picture tiles that declares only
  the page (a step costs the same with 1,000 tiles as with 40), moves through the order and by rows, scrolls by
  whole rows with a scrollbar, and reports the page and the picture size to decode at (`mp_ui_grid_view`).
- `mp_ui_image_viewer()`: one picture over the whole output as a modal layer, with caption and position strips that
  Info hides, Left/Right browsing, the screen's own actions and a preview while the picture loads.
- `mp_ui_image.opaque`: draws XRGB pictures (decoded JPEG files) opaque.
- `mp_ui_screen_props.detail`: muted text after the screen title ("3 of 12").
- Glyphs `MP_UI_GLYPH_LEFT` and `MP_UI_GLYPH_RIGHT`; `mp_ui_action_glyph()` returns them for Left and Right, and
  the legend bar shows a Left/Right legend as one item with both glyphs, before the others.
- Goldens `gallery` and `viewer`.

## 2.0.0-pre.6 (2026-12-06)

Phase 5 (apps), as approved in [proposal 0005](docs/proposals/0005-phase5-apps.md): milestone 2.

- Collections (`MP_UI_FEATURE_COLLECTIONS`): `mp_ui_list()` and `mp_ui_list_item()`, a virtualised list that declares
  only the rows that fit (a step costs the same with 5,000 entries as with 50), with whole-row scrolling, a
  scrollbar, hold-to-repeat, optional wrap and L1/R1 paging, an Accept legend and the screen's own row actions;
  `mp_ui_empty_state()`; `mp_ui_progress()` (determinate or busy) and `mp_ui_spinner()`, which time their own frames.
- Token `MP_UI_SZ_ROW_LIST` (`row-list`, 39): list row height, as the v1 file manager's rows.
- Milestone 3 pieces: `mp_ui_screen_begin()`/`_end()` (title, content, status line, legends),
  `mp_ui_pane_begin()`/`_end()` (one side of a two-pane screen), `mp_ui_text_dialog()` (the keyboard without a row),
  `MP_UI_ICON_FILE` (MinPocket's own icon), and list `stripes`, `detail_width` and `title_skip`. The list's focused
  row now has the v1 file manager's look: a raised background with an accent mark, muted icons, marked rows in the
  success colour with a check in place of the icon. List `pages` takes `MP_UI_LIST_PAGES_TRIGGERS` (L2/R2; `true`
  stays L1/R1) and `scroll_titles` scrolls the focused row's long title with Left/Right as far as its end.
  `mp_ui_menu_dialog()`: the choice dialog for commands, which reports every pick (the choice dialog reports only a
  changed value).
- The legend bar shows Select, L2 and R2 legends too (they were declared but never drawn): Select first, L2/R2 after
  the shoulders.

## 2.0.0-pre.5 (2026-12-06)

Phase 4 (overlays), as approved in [proposal 0004](docs/proposals/0004-phase4-overlays.md).

- Button glyphs: the letter in the round A, B, X and Y glyphs sat one row (2 px) above the circle's centre; it is
  centred now.
- Action dialog: the legends sit 12 px further below the message (16 px, as the panel's top padding), so they no
  longer crowd it.
- Toasts (`MP_UI_FEATURE_OVERLAYS`): `mp_ui_toast_post()`, `mp_ui_toast_stack()`, `mp_ui_toast_count()` and
  `mp_ui_toast_clear()`, with the behaviour of the MinPocket system toasts: five types, an optional 32x32 icon, three
  shown and eight queued, duplicates dropped, 2-5 s by length from when each is shown. They fade in and out and never
  take focus.
- Hud (`mp_ui_hud()`): the volume or brightness level, as the MinPocket volume indicator shows it: a 380x54 panel
  that slides down from the top edge, hides 2 s after the last change, and moves its fill to a new value.
- `MP_UI_LAYER_TOAST`: a layer above modal layers that holds neither focus nor actions. Code that tested
  `style.layer` for being non-zero now tests for `MP_UI_LAYER_MODAL`.
- Timers: a component can ask the engine to declare again at a given time; `mp_ui_step()` returns the time until then
  instead of `MP_UI_IDLE`, so a host sleeps until the next change without polling.
- Images follow `style.presence`: an image inside a fading element fades with it. Before, it appeared and vanished at
  once.
- Transparent targets: `mp_ui_target.flags` (appended; 0 when the caller's struct is older) takes
  `MP_UI_TARGET_TRANSPARENT`, which renders with straight alpha and clears the damaged area to 0 instead of filling it
  with the background, for a surface composed over other content (an overlay plane). Callers that fill
  `mp_ui_target` positionally get one more missing-initializer warning under `-Wextra`.
- `mp_ui_painted_bounds()`: the union of everything the last step draws, so a host sizes its overlay surface to it.
- Backdrop (`mp_ui_backdrop()`): the screen below a modal as one opaque image, sharp at once and then cross-fading to
  a blurred copy over 500 ms; the cross-fade is composed from cached copies, so a renderer writing into uncached
  scanout memory never reads it back. Copied once and released a second after its last declaration. With a Backdrop
  the overlay dialogs fade their panel, not the whole layer.
- Action dialog (`mp_ui_action_dialog()`): title, message and up to three actions; A and X are returned with the
  dialog left open, B closes it, and `pending` holds every button while an action runs. It takes an optional
  backdrop.
- Task switcher (`mp_ui_task_switcher()`): a row of task icons with the selected name and status, wraparound moves,
  paging, and per-task Switch, Close, Stop job and Force close (X with SELECT held), as the MinPocket task manager.
- Floating children of a stack inside a modal layer now draw in that layer. Before, they could draw below the
  layer's own content.
- MinPocket's launcher draws its system toasts and volume Hud with these components on an overlay plane over Home,
  apps and games (proposal 0004, milestone 4).
- TextField and Keyboard (`MP_UI_FEATURE_TEXT_INPUT`): `mp_ui_text_field()` is a settings row whose Accept opens
  MinPocket's PocketKeys keyboard as a modal layer, with today's layouts, accents on a held A, letter suggestions,
  text focus and selection on L2, copy/cut/paste, X delete with repeat, R2 space, L/R layouts, a PIN pad, Start to
  commit (after an optional `validate`), Select for help and, held, to reveal a password. The text is written only on
  commit and erased from the engine's memory when the keyboard closes.
- Input: `MP_UI_ACT_SELECT`, `MP_UI_ACT_L2` and `MP_UI_ACT_R2` (appended; `mp_ui_action_from_evdev()` maps
  BTN_SELECT, BTN_TL2 and BTN_TR2), their glyphs `MP_UI_GLYPH_L2`/`MP_UI_GLYPH_R2` (Select had one), and
  `mp_ui_action_down()`, which tells a component that a button is held and since when and declares it again on the
  release, for long presses and holds without host timers. `MP_UI_ACT_COUNT_` grew by three.
- Colours `MP_UI_C_SCRIM_LIGHT` (a light dim that keeps the page readable under a docked panel) and `MP_UI_C_INPUT`
  (keys and other raised input controls), appended.

## 2.0.0-pre.4 (unreleased)

Phase 3 (layers and composition), as approved in [proposal 0003](docs/proposals/0003-phase3-layers-composition.md).

- Oriented targets (`MP_UI_FEATURE_ORIENTED_TARGETS`): `mp_ui_target.orientation` (`MP_UI_ORIENT_0/90/180/270`, a
  clockwise rotation) renders into a buffer stored rotated, for panels mounted sideways; the MP1's 720x960 panel takes
  a 960x720 UI with `MP_UI_ORIENT_270`. The damaged area is painted in place, each primitive writing its turned
  pixels (no upright pass and no rotation afterwards), so presenting needs row copies instead of a rotation. `mp_ui_target_rect()` maps a damage rectangle to the buffer's coordinates.
  The field is appended; callers built against an older, shorter struct get 0 (upright).
- Buffer age: steps that change nothing no longer use up the damage history, which now keeps the last 8 changes. A
  host that renders straight into its double buffers counts age in steps (`mp_ui_stats.frames`) and repaints only
  what changed even when idle wakeups happened in between; before, five steps of any kind forced a full repaint.
- Callers that fill `mp_ui_target` positionally now get a missing-initializer warning under `-Wextra`; the examples
  and README use designated initializers.
- Layer cache (`MP_UI_FEATURE_LAYER_CACHE`): `style.cache = MP_UI_CACHE_AUTO` makes an element a repaint boundary.
  Once its content has stayed the same for two steps, `mp_ui_render()` keeps it in an offscreen buffer (turned like
  the target) and composes that in place of its commands; while the buffer exists, only what changed inside it is
  painted again. Moving the element costs a copy, and a `.presence` fade of the cached element applies to it as a
  whole (group opacity). A first command that fills the whole element (a scrim, a background) is drawn directly, so the
  buffer holds only the rest. At most 16 layers and 16 MiB, least recently composed first out; a layer that changes
  most of itself in one step is painted directly that step. The pixels equal painting directly whenever nothing
  fades. Off unless an element asks for it: on the MP1 the SDK's flat screens repaint faster than they compose
  (proposal 0003, "Milestone 4 results"), so no component sets it.
- `mp_ui_stats` gains `layers`, `layer_bytes`, `layer_hits` and `layer_misses`; the perf HUD shows them on a fifth
  line.
- Exact, faster blending: translucent fills and layer composition compute `(s*a + d*(255-a) + 127) / 255` two
  channels at a time, and with NEON four pixels at a time, with identical results (checked for every input by the new
  `canvas` test). On the MP1 a full-screen translucent fill went from 6.0 to 2.1 ms, and a dialog fade frame of the
  settings example from 9.9 to 6.1 ms on average.
- `mp-ui-bench --orientation` and `mp-ui-settings --headless ... --orientation`.
- Milestone 1 measured how frames reach the MP1's portrait panel (proposal 0003, "Milestone 1 results").

## 2.0.0-pre.3 (2026-12-05)

A settings screen (roadmap phase 2), as approved in [proposal 0002](docs/proposals/0002-phase2-settings-slice.md).
Clay stays the layout solver after the device comparison with Yoga (see the proposal).
On the MP1 the example renders identically to its headless output and idles like a v1 app; navigation costs
about 16 % more system CPU than v1 because animation frames are presented (proposal 0002, "Device results").

- Input and focus (`<minpocket/ui/input.h>`, `MP_UI_FEATURE_INPUT`): logical actions, `mp_ui_input()` with engine-owned
  hold-to-repeat (400/80 ms by default), the controls policy (`mp_ui_set_controls()`, A/B swap), evdev mapping and
  button glyphs; `mp_ui_handles()`/`mp_ui_took()` route an action from the focused element up its ancestors;
  unhandled directions move focus by position; focus groups remember their last element; `mp_ui_focus()`,
  `mp_ui_has_focus()`, `mp_ui_focused()`.
- Scrolling: `.scroll = MP_UI_SCROLL_Y` keeps the focused element visible and draws a 2 px scrollbar.
- Motion (`<minpocket/ui/motion.h>`, `MP_UI_FEATURE_MOTION`): springs from the theme's motion tokens, colour
  transitions (`.transition`), fade presence (`.presence`, also on exit) and `mp_ui_animate()`; `mp_ui_step()`
  returns at most 33 ms while something moves, `MP_UI_IDLE` otherwise; `mp_ui_set_reduced_motion()`.
- Modal layers (`.layer = MP_UI_LAYER_MODAL`, `MP_UI_FEATURE_LAYERS`): drawn above the page, trap focus, stop action
  bubbling and give focus back to the element that opened them.
- Icons (`<minpocket/ui/icons.h>`, `MP_UI_FEATURE_ICONS`): 16 Pixelarticons (MIT) and original A/B/X/Y/L/R/Start/
  Select glyphs as 1-bit masks, coloured by `fg`; `mp_ui_icon()`, `mp_ui_icon_size()`.
- Settings components (`<minpocket/ui/components.h>`, `MP_UI_FEATURE_SETTINGS_COMPONENTS`; see
  [docs/COMPONENTS.md](docs/COMPONENTS.md)): Page with header and scrolling rows, Rail, slider/select/switch/
  navigation/value rows, info/confirm/choice dialogs and the legend bar derived from the focused path (compact or
  slotted).
- New length `MP_UI_PX(n)` for measured or animated sizes; `mp_ui_id_child()` names an element before it is
  declared.
- Tokens: colour roles `scrim` and `track`, focus text in `abyss` (the darkest tone of the current theme), sizes for
  settings rows, rail items, tracks, switches, dialogs, glyphs and legend slots.
- Layout: single-line ellipsis text may shrink below its text width, and vertical scrolling no longer stops rows
  from fitting the width.
- `mp-ui-settings` example (`examples/settings/`): a settings screen with synthetic data, in a desktop window or
  headless with a list of actions.
- Tests: input, focus, repeat, layers, scrolling, motion, icons, components driven by actions, goldens of a
  settings page and a choice dialog, icon generator check, example smoke tests. 59 exported symbols.

## 2.0.0-pre.2 (2026-12-05)

Foundations (roadmap phase 1), as approved in [proposal 0001](docs/proposals/0001-pre2-foundations-api.md).

- Tokens (`<minpocket/ui/tokens.h>`): enums for colour roles, spacing, type, radius, border, sizes, durations and
  springs; the built-in default theme (`mp_ui_theme_default()`) and token lookups. `mp_ui_theme_load()` returns
  `ENOSYS` until the theme compiler lands.
- Styles and recipes (`<minpocket/ui/style.h>`): token-only `mp_ui_style` (zero = inherit/default), lengths
  `MP_UI_FIT`, `MP_UI_GROW(n)`, `MP_UI_FIXED(size)`, `MP_UI_PCT(p)`, recipes with variants, sizes and state
  overlays (`mp_ui_recipe_resolve()`, `mp_ui_style_merge()`).
- Engine (`<minpocket/ui/engine.h>`): `mp_ui_create()`/`destroy()`/`invalidate()`/`resize()`; declaration with
  `mp_ui_open()`/`close()`, `mp_ui_open_stack()`, `mp_ui_text()`, `mp_ui_image_element()`, `mp_ui_spacer()` and
  the block macros `MP_UI_BOX`, `MP_UI_ROW`, `MP_UI_COL`, `MP_UI_STACK`; IDs hashed from (parent, key, index);
  `mp_ui_element_box()` and `mp_ui_last_error()`. Config structs start with `size` for compatibility.
- Layout on the private Clay solver; text wrap by words, line caps and single-line ellipsis with the Monogram metrics.
- Render (`<minpocket/ui/render.h>`, `<minpocket/ui/run.h>`): `mp_ui_step()` declares only when invalidated and
  returns `MP_UI_IDLE` when nothing is due; `mp_ui_render()` paints the damage for a target's buffer age (up to 16
  merged rectangles, full repaint above half the screen or for unknown age).
- Perf HUD (`<minpocket/ui/run.h>`): `mp_ui_stats_get()` returns frame statistics (steps, declarations, idle
  steps, declare/layout/diff/render times, elements, commands, damage, painted area); `mp_ui_set_perf_hud()` shows
  them in an overlay in the top-right corner. The HUD only repaints its corner after a step that declared, so an idle
  screen stays idle. `mp-ui-hello --hud` shows it.
- New features: `MP_UI_FEATURE_TOKENS`, `_STYLE`, `_ENGINE`, `_RENDER`, `_STEP`, `_PERF_HUD`. 31 exported symbols
  in `MINPOCKET_UI_2.0`.
- `mp-ui-hello` declares its screen with the engine; `mp-ui-bench` times create, step, render and the idle loop
  on a settings-like screen (public API only).
- Tests: engine (layout boxes, damage, buffer age, errors, scale), ID/state store, statistics and HUD damage, and
  headless goldens of the primitives and the HUD.

On the MP1 (960x720): step 0.12-0.18 ms, value repaint ~0.01 ms, focus repaint ~0.14 ms, first full paint ~9 ms,
1 wakeup in 30 s idle. Against the v1 SDK workspace component on the same screen and toolchain: 11-25x less CPU per
update (v1 repaints the whole screen each time), the same cost for a full repaint, and the same idle behaviour.
Rendering is CPU only in this release; the 2D blitter, GLES and display-plane backends come with roadmap phase 3.
- musl support is tested: `cross/aarch64-linux-musl.ini` and a CI job on Alpine. The suite also passes with the
  MinPocket Buildroot musl toolchain (gcc 13.4, cortex-a55).

## 2.0.0-pre.1 (unreleased)

Project skeleton.

- Library `libminpocket-ui.so.2` (SONAME `.so.2`) with symbol version node `MINPOCKET_UI_2.0`, pkg-config
  `minpocket-ui`, headers under `<minpocket/ui/...>`.
- Public API: `mp_ui_version()` and `mp_ui_has()` with `MP_UI_FEATURE_CORE`.
- Default theme tokens (`themes/default/tokens.json`), validated at build time: Tokyo Night Storm palette with
  19 colour roles, Monogram type scales, square corners and the sizes of the current MinPocket Default theme.
- Monogram bitmap font (CC0) compiled in; vendored Clay 0.14 (zlib) as a private solver, not exported.
- Internal software canvas, SDL2 desktop backend stub and headless PPM output.
- `mp-ui-hello` example (window or `--headless`).
- Tests: API, text, synthetic golden image, ABI/symbol-map check, tokens, font table, source audit.
- Source audit with pre-commit and pre-push hooks; GitHub Actions for Linux x86_64 (GCC, Clang, sanitizers),
  aarch64 cross build under qemu, macOS, audit and DCO.
