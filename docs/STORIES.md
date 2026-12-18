# Stories, gallery and the MCP reference

A story is a named example of one public component in one state: a button focused, disabled and with its longest
label; a choice dialog with three entries and with eleven; a progress view running, done and failed. Stories are
written as a screen would use the component (public API, theme tokens, no hand-drawn parts), so they are both the
reference for people and agents and a check: CI renders every story and fails when one has a layout issue
(`docs/COMPONENTS.md`, Layout check), does not pass the screen-code lint (`docs/LINT.md`), or when a public component
has no story.

## Writing a story

One file per component in `stories/`, listed in `stories/meson.build`:

```c
#include "story.h"

MP_STORY(mp_ui_button, disabled, 480, 160, "A disabled button: muted, never focused, Accept ignored") {
  MP_STORY_FRAME(ui) {
    mp_ui_button(ui, "restart", "Restart now", NULL);
    mp_ui_button(ui, "update", "Install update", &(mp_ui_row_props){.disabled = true});
  }
}
```

`MP_STORY(component, name, width, height, "summary")` takes the public function it shows, the story's name (a C
identifier), the output size in pixels and a one-line summary, all on the line with the opening brace
(`tools/gen-stories.py` reads them from there). The body declares one frame and runs every step, so state lives in
static variables. `MP_STORY_FRAME(ui)` is the usual padded column; screens, pages and dialogs use 960x720, the MP1
screen, and declare their own layout.

A story reaches a state with input once it has settled:

```c
MP_STORY_SCRIPT(mp_ui_choice_dialog, long_list) {
  for (int i = 0; i < 10; ++i)
    mp_story_press(story, MP_UI_ACT_DOWN);
}
```

`mp_story_press`, `mp_story_down`, `mp_story_up`, `mp_story_hold(story, action, ms)` and `mp_story_wait(story, ms)`
each settle the frame before they return; `mp_story_ui(story)` gives the `mp_ui`.

Cover the states that matter for the worst case: the longest realistic text, empty, the most items, disabled, busy,
failed. A story that only shows the common case does not prove a screen will fit.

## Running them

```sh
meson test -C build stories stories-lint stories-coverage
build/stories/mp-ui-stories check                     # every story, its layout issues
build/stories/mp-ui-stories render mp_ui_button/disabled out.ppm
python3 tools/mpui_stories.py try stories/new.c --png /tmp/png   # a file not yet in meson.build
python3 tools/mpui-gallery.py                         # .cache/gallery/index.html
```

`mp-ui-stories list` prints every story as JSON, `render-all DIR` renders them all. The Python tools build
`mp-ui-stories` in `.cache/stories`: natively on Linux when meson and ninja are on PATH, otherwise in Docker with the
source mounted read-only and no network (`MPUI_DOCKER_IMAGE`, default `minpocket-public-check`: any image with
meson, ninja, a C compiler and python3).

## The gallery

`tools/mpui-gallery.py [OUTDIR]` writes one self-contained page: the components in the order of
`docs/COMPONENTS.md`, each with its purpose, declaration and docs, then its stories at their real pixel size with the
layout check result and the source. Components without a story are marked.

## The MCP server

`tools/mpui-mcp.py` serves the same reference to coding agents and design tools over MCP (stdio, Python standard
library only):

| Tool | What it gives |
|---|---|
| `list_components` | every public component, its purpose, docs section and number of stories |
| `get_component` | declaration and comment, props structs, docs section, stories with their source |
| `list_stories` | the stories (id, summary, size, file and line) |
| `render_story` | a story as PNG with its layout check |
| `render_draft` | C code compiled as a story body against the library: PNG and layout check, or compiler messages |
| `check_stories` | renders stories and reports layout issues |
| `lint` | mpui-lint on a piece of screen code |
| `read_doc` | COMPONENTS, DESIGN, LINT, MARKUP or APP-TEMPLATE, whole or one section |
| `list_tokens` | the default theme's tokens |

Register it in a project's `.mcp.json`:

```json
{"mcpServers": {"minpocket-ui": {"command": "python3", "args": ["/path/to/minpocket-ui/tools/mpui-mcp.py"]}}}
```
