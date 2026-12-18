/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
/* Component stories: named examples of one public component in one state (default, longest, empty, disabled,
 * busy, ...). tools/gen-stories.py indexes every MP_STORY in the stories folder; mp-ui-stories lists, renders and
 * layout-checks them, the gallery shows them and the MCP server (tools/mpui-mcp.py) serves them. A story uses only
 * the public API, the way a screen would; every story must lay out with no layout issue (the `stories` test).
 *
 *   MP_STORY(mp_ui_button, disabled, 480, 120, "A button that cannot be pressed") {
 *     MP_STORY_FRAME(ui) {
 *       mp_ui_button(ui, "save", "Save", &(mp_ui_row_props){.disabled = true});
 *     }
 *   }
 *
 * The first argument is the public function the story shows, the second the story's name (a C identifier), then
 * the output size in pixels and a one-line summary (a plain string literal). The body declares one frame; it runs
 * every step, so state lives in static variables. A story can press buttons once it has settled (a script only
 * calls the mp_story_* input functions: the live Storybook lists its steps before running them one by one):
 *
 *   MP_STORY_SCRIPT(mp_ui_button, disabled) { mp_story_press(story, MP_UI_ACT_DOWN); }
 *
 * A story can ask for inputs where it uses them; the live Storybook shows them as controls, everything else (the
 * pictures, the checks, the gallery) gets the defaults:
 *
 *   mp_ui_button(ui, "save", mp_story_text("label", "Save"),
 *                &(mp_ui_row_props){.disabled = mp_story_bool("disabled", false)});
 */
#ifndef MINPOCKET_UI_STORY_H
#define MINPOCKET_UI_STORY_H

#include <minpocket/ui/ui.h>

#include <stdbool.h>
#include <stdint.h>

typedef struct mp_story_ctx mp_story_ctx;

#define MP_STORY(component, name, width, height, summary)                                                              \
  void mp_story__##component##__##name(mp_ui *ui, void *story_user);                                                \
  void mp_story__##component##__##name(mp_ui *ui, void *story_user __attribute__((unused)))
#define MP_STORY_SCRIPT(component, name)                                                                               \
  void mp_story_script__##component##__##name(mp_story_ctx *story);                                                 \
  void mp_story_script__##component##__##name(mp_story_ctx *story)

/* The usual frame: the whole output, padded, children in a column. */
#define MP_STORY_FRAME(ui)                                                                                             \
  MP_UI_COL(ui, "frame", .w = MP_UI_GROW(1), .h = MP_UI_GROW(1), .p = MP_UI_SP_4, .gap = MP_UI_SP_3)

/* Input for scripts: a press is down then up; each settles the frame (motion finishes) before it returns. */
void mp_story_press(mp_story_ctx *story, mp_ui_action action);
void mp_story_down(mp_story_ctx *story, mp_ui_action action);
void mp_story_up(mp_story_ctx *story, mp_ui_action action);
void mp_story_hold(mp_story_ctx *story, mp_ui_action action, unsigned ms);
void mp_story_wait(mp_story_ctx *story, unsigned ms);
mp_ui *mp_story_ui(mp_story_ctx *story);

/* Inputs (2.16.0): each returns its default unless the viewer set the input; call them in the story body, every
 * frame. A name is one word, unique in its story; at most MP_STORY_MAX_ARGS per story. mp_story_choice's options are
 * labels separated by '|' ("value|nav|switch") and it returns the picked index. mp-ui-stories args lists them. */
enum { MP_STORY_MAX_ARGS = 16 };
const char *mp_story_text(const char *name, const char *fallback);
bool mp_story_bool(const char *name, bool fallback);
int mp_story_int(const char *name, int fallback, int min, int max);
int mp_story_choice(const char *name, int fallback, const char *options);

/* Results (2.16.0): what a component reported, shown in the live Storybook's Actions panel and listed under "actions"
 * in mp-ui-stories render. mp_story_took reports name when result is true; mp_story_event reports name and the label
 * of a nonzero event (labels for 1, 2, ... separated by '|'); both return their value, so they wrap the call:
 *
 *   mp_story_took("restart: pressed", mp_ui_button(ui, "restart", "Restart now", NULL));
 *   mp_story_event("power", mp_ui_action_dialog(ui, "power", &open, &props), "accept|alternate|back");
 */
void mp_story_action(const char *name, const char *format, ...) __attribute__((format(printf, 2, 3)));
bool mp_story_took(const char *name, bool result);
int mp_story_event(const char *name, int event, const char *labels);

typedef struct mp_story {
  const char *component;
  const char *name;
  const char *summary;
  int width, height;
  mp_ui_declare_fn declare;
  void (*script)(mp_story_ctx *story);
  const char *file;
  int line;
} mp_story;

extern const mp_story mp_stories[];
extern const unsigned mp_story_count;

#endif
