# SPDX-License-Identifier: LGPL-2.1-only
# Component stories (stories/story.h): one file per component, every story checked for layout issues.
story_files = files(
  'backdrop.c',
  'battery-meter.c',
  'button.c',
  'choice-cards.c',
  'collections.c',
  'datetime.c',
  'dialogs.c',
  'empty-state.c',
  'file-picker.c',
  'grid.c',
  'home.c',
  'hud.c',
  'icon-text.c',
  'image-viewer.c',
  'info.c',
  'keyboard.c',
  'legend-bar.c',
  'list.c',
  'page.c',
  'progress.c',
  'rail.c',
  'rows.c',
  'search.c',
  'setting-row.c',
  'status-bar.c',
  'step-dots.c',
  'step-page.c',
  'task-switcher.c',
  'text-field.c',
  'toasts.c',
)
# Page templates (templates/README.md): starting files a screen copies; each one's usual state and worst case are
# stories here, so they pass the layout check and the lint like every story.
story_files += files(
  '../templates/about-page.c',
  '../templates/choice-page.c',
  '../templates/home-screen.c',
  '../templates/list-details.c',
  '../templates/list-screen.c',
  '../templates/message-page.c',
  '../templates/picture-grid.c',
  '../templates/search.c',
  '../templates/settings-page.c',
  '../templates/task-progress.c',
  '../templates/two-panes.c',
  '../templates/wizard-step.c',
)
story_index = custom_target('story-index',
  input: story_files, output: 'story-index.c',
  command: [py, files('../tools/gen-stories.py'), '@OUTPUT@', '@INPUT@'])
mp_ui_stories = executable('mp-ui-stories', 'runner.c', 'story-run.c', story_index, story_files,
  include_directories: include_directories('.'),
  dependencies: [minpocket_ui_dep], install: false)
test('stories', mp_ui_stories, args: ['check'], suite: 'unit')
test('stories-coverage', py,
  args: [files('../tools/gen-stories.py'), '--coverage', files('../include/minpocket/ui/components.h'), story_files],
  suite: 'stories-coverage')
# Stories show how screens should use the components: they pass the screen-code lint with no finding.
test('stories-lint', py,
  args: [files('../tools/mpui-lint.py'), '--warnings-as-errors', story_files],
  suite: 'unit')

# 2.16.0: the stories as a browser module for the live Storybook (stories/wasm-host.c), on WebAssembly only.
if host_system == 'emscripten'
  # src (and its generated token header): the press log reads the engine's routing state (wasm-host.c).
  executable('mp-ui-stories-web', 'wasm-host.c', 'story-run.c', story_index, story_files, default_tokens_h,
    include_directories: [include_directories('.'), src_inc],
    dependencies: [minpocket_ui_dep],
    link_args: ['-sMODULARIZE=1', '-sEXPORT_ES6=1', '-sEXPORT_NAME=createStories', '-sENVIRONMENT=web,node',
                '-sALLOW_MEMORY_GROWTH=1', '-sEXPORTED_RUNTIME_METHODS=ccall,cwrap,UTF8ToString,HEAPU8',
                '-sNODERAWFS=0', '-sFILESYSTEM=0', '-O2'],
    name_suffix: 'js', install: false)
endif
