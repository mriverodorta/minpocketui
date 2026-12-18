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

### Inputs (2.16.0)

A story can ask for inputs where it uses them. The live Storybook (minpocket-ui-storybook) shows them as controls;
the pictures, the checks and the gallery get the defaults, so a story's picture does not change when it gains one:

```c
MP_STORY(mp_ui_hud, volume, 560, 120, "The volume Hud shown at 40 percent over a page") {
  static bool visible = true;
  MP_STORY_FRAME(ui) {
    mp_ui_hud(ui, "volume", &visible,
              &(mp_ui_hud_props){.kind = mp_story_choice("kind", 0, "volume|brightness") ? MP_UI_HUD_BRIGHTNESS
                                                                                           : MP_UI_HUD_VOLUME,
                                 .value = mp_story_int("value", 40, 0, 100), .maximum = 100});
  }
}
```

`mp_story_text(name, default)`, `mp_story_bool(name, default)`, `mp_story_int(name, default, min, max)` and
`mp_story_choice(name, default index, "a|b|c")` return the default unless the viewer set the input. Call them in the
body every frame; a name is one word, unique in its story (at most 16 per story). Data the library reads after the
declaration (a status bar's items, image pixels) must still outlive it: keep it in a static and fill it each frame.
`mp-ui-stories args` lists every story's inputs as JSON, and `render ID OUT.ppm NAME=VALUE...` renders a story with
some set, with the usual layout check, which is the quick way to try the longest text a control allows.

### Results (2.16.0)

A story reports what its component returned, the way a screen uses it, and the live Storybook shows it in the
Actions panel next to every button press and what took it:

```c
if (mp_ui_list(ui, "games", 6, &focused, game_row, NULL, &(mp_ui_list_props){.accept = "Open"}))
  mp_story_action("games", "accepted row %u", focused);
mp_story_event("power", mp_ui_action_dialog(ui, "power", &open, &props), "power off|restart|cancel");
```

`mp_story_action(name, format, ...)` reports a result, `mp_story_took(name, result)` reports name when result is
true and `mp_story_event(name, event, "a|b|c")` the label of a nonzero event; the last two return their value.
`mp-ui-stories render` lists what a story reported while it settled and ran its script under `"actions"`.

## Running them

```sh
meson test -C build stories stories-lint stories-coverage
build/stories/mp-ui-stories check                     # every story, its layout issues
build/stories/mp-ui-stories render mp_ui_button/disabled out.ppm
build/stories/mp-ui-stories render mp_ui_hud/volume out.ppm kind=brightness value=90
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
