# mpui-lint

`tools/mpui-lint.py` checks C screen code written with MinPocket UI against the rules a screen must keep: the layout
places everything, the theme gives every colour and size, components draw every widget. It is the C counterpart of a
JavaScript linter such as Biome: numbered rules, a fix for each, a config file, a machine-readable output and an exit
status a build can stop on. It needs only Python 3.9 (standard library) and reads the source as text; it does not
compile anything.

It is for screen and app code. MinPocket UI's own components (`src/`) are what the rules point to, so they are not
linted.

## Run it

```sh
python3 tools/mpui-lint.py examples                   # files and folders (*.c, *.h, *.inc)
python3 tools/mpui-lint.py                            # the files mpui-lint.json lists, from the current folder
python3 tools/mpui-lint.py --config path/mpui-lint.json --json
python3 tools/mpui-lint.py --warnings-as-errors src
python3 tools/mpui-lint.py --rules                    # the rules, one per line
```

Each finding prints as `file:line:col: CODE severity: message: detail [name] (fix: ...)`, then a total line. The exit
status is 1 when there is an error (or a warning, with `--warnings-as-errors`), else 0. `--json` prints the findings
as a JSON array (`path`, `line`, `column`, `code`, `name`, `severity`, `message`, `detail`, `fix`) for editors and
agents.

`meson test` runs the lint's own check (`tests/test-lint.py`: `tests/lint/bad.c` gives exactly the findings in
`tests/lint/expected.txt`, `tests/lint/good.c` none).

## Config

`mpui-lint.json` in the folder it runs from (or `--config`):

```json
{
  "include": ["native/*-ui2.c", "native/apps/**/*.c"],
  "exclude": ["native/tests/**"],
  "rules": {"MPUI006": "warn", "MPUI003": "error"}
}
```

`include` and `exclude` are globs relative to the config's folder (`**` crosses folders). `rules` sets a rule to
`error`, `warn` or `off`. Paths on the command line are linted whatever the config includes.

## Rules

| Code | Name | Severity | Finds | Fix |
|---|---|---|---|---|
| MPUI001 | last-id-after-component | error | `mp_ui_last_id()` after a component: it names one of the component's children, not the component | take the id by key before declaring: `mp_ui_id_of(ui, key, 0)` or `mp_ui_id_child(parent, key, 0)` |
| MPUI002 | colour-literal | error | `.bg_argb`, `.fg_argb`, `.border_argb`, or `.bg`/`.fg`/`.border_color` set to a number | a colour token (`MP_UI_C_*`); a colour the theme lacks goes into the theme |
| MPUI003 | pixel-size-literal | error | `MP_UI_PX(number or CONSTANT)`, `.gap_px`, `.pad_px`, `.radius_px`, `.border_px`, `.min_h_px`, `.exact` | `GROW`, `FIT`, `PCT`, size tokens (`MP_UI_FIXED(MP_UI_SZ_*)`) and spacing tokens (`MP_UI_SP_*`); a size taken from content (`MP_UI_PX(image->width)`) is fine |
| MPUI004 | absolute-position | error | `.position`, `.anchor`, `.x`, `.y` in a style | rows, columns and stacks place elements; overlays, toasts and dialogs are components |
| MPUI005 | custom-paint | error | `mp_ui_canvas()` or a `.paint` callback | a component; a missing one is asked of the Minpocket-UI session |
| MPUI006 | hand-api-table | warn | UI 2 functions resolved by hand with `dlsym` (one finding per file, with the count) | call `mp_ui_*` directly through the loading stub (docs/STUB.md), which replaces these tables |
| MPUI007 | bad-suppression | error | a suppression without a reason or for an unknown code | `mpui-lint: allow MPUInnn -- why` |
| MPUI008 | positional-style-field | error | a style item that is not a `.field =` designator: C gives it to whatever field comes next | name the field; an element index goes to `mp_ui_open(ui, key, index, style)` |
| MPUI009 | hand-drawn-art | error | a picture drawn by hand: an opaque colour written into pixels outside a style (`0xffRRGGBB`, `alpha << 24 \| 0xRRGGBB`), pixel art spelled out in rows of strings (`#`, or palette letters on a `.` background), or a bitmap typed as a number table (an array named for pixels, art, icons, glyphs, sprites or masks with 64 or more numbers) | use a UI 2 icon or component in a theme colour (a step page's `picture_icon`, `mp_ui_icon`); ask the Minpocket-UI session for a missing icon or picture. Generated content (artwork, an icon family's coverage) carries a whole-file suppression |

Styles are the bodies of `(mp_ui_style){...}`, `ST(...)` and the block macros `MP_UI_COL`, `MP_UI_ROW`,
`MP_UI_STACK` and `MP_UI_BOX` (whose first two arguments are the ui and the key). Comments and strings are ignored.

### Examples

```c
/* MPUI001 */
mp_ui_list(ui, "rows", n, &focus, row, NULL, &props);
mp_ui_focus(ui, mp_ui_last_id(ui));               /* a row's child, not the list */
const mp_ui_id rows = mp_ui_id_of(ui, "rows", 0); /* fix: taken before the list is declared */

/* MPUI003 */
MP_UI_ROW(ui, "header", .h = MP_UI_PX(52));                  /* a fixed height */
MP_UI_ROW(ui, "header", .h = MP_UI_FIXED(MP_UI_SZ_HEADER));  /* fix: the theme's header size */

/* MPUI008 */
MP_UI_COL(ui, "page", index, .w = MP_UI_GROW(1));            /* index lands in the field after .dir */
mp_ui_open(ui, "page", index, &(mp_ui_style){.size = sizeof(mp_ui_style), .dir = MP_UI_DIR_COL,
                                             .w = MP_UI_GROW(1)});  /* fix */
```

## Allowing a finding

A finding that is right on purpose is allowed with a comment that names the rule and says why:

```c
/* mpui-lint: allow MPUI003 -- the frame matches the camera's fixed preview size */
mp_ui_open(ui, "frame", 0, &(mp_ui_style){.size = sizeof(mp_ui_style), .w = MP_UI_PX(320), .h = MP_UI_PX(240)});
```

The comment covers its own line, or the statement that starts on the next line (through its `;`; for a block that
opens with `{` at the end of the line, only that line). Several codes can be listed (`allow MPUI003, MPUI004 -- ...`).
A suppression without a reason, or for an unknown code, is itself an error (MPUI007). A suppression is a debt to
record: when it waits for a component, say which (`-- T165 P3: until UI 2 has a battery gauge`).

A generated file whose content is not UI (artwork, an icon family's coverage, a blend table) is allowed as a whole with
`mpui-lint: allow-file MPUInnn -- why` in its first 10 lines; its generator writes the line, so a regeneration keeps
it. Further down, or without a reason, it is an error (MPUI007).

## In the MinPocket OS build

The OS keeps its own `native/mpui-lint.json`, listing the OS screens and first-party apps. `production/build.sh` runs
the lint from the UI 2 source it builds with (`$MP1_UI2_SOURCE/tools/mpui-lint.py`) before anything is compiled, and
stops on an error.
