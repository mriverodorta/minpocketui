# SPDX-License-Identifier: LGPL-2.1-only
test('api', executable('test-api', 'test-api.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('text', executable('test-text', 'test-text.c', dependencies: core_dep), suite: 'unit')
test('glyphs', executable('test-glyphs', 'test-glyphs.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('engine', executable('test-engine', 'test-engine.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('state', executable('test-state', 'test-state.c', dependencies: core_dep), suite: 'unit')
test('canvas', executable('test-canvas', 'test-canvas.c', dependencies: core_dep), suite: 'unit')
test('input', executable('test-input', 'test-input.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('components', executable('test-components', 'test-components.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('orient', executable('test-orient', 'test-orient.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('levels', executable('test-levels', 'test-levels.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('layers', executable('test-layers', 'test-layers.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('toasts', executable('test-toasts', 'test-toasts.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('level-hud', executable('test-level-hud', 'test-level-hud.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('status-bar', executable('test-status-bar', 'test-status-bar.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('setting-row', executable('test-setting-row', 'test-setting-row.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('overlay-dialogs', executable('test-overlay-dialogs', 'test-overlay-dialogs.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('keyboard', executable('test-keyboard', 'test-keyboard.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('button', executable('test-button', 'test-button.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('search', executable('test-search', 'test-search.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('focus-wrap', executable('test-focus-wrap', 'test-focus-wrap.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('progress-view', executable('test-progress-view', 'test-progress-view.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('step-dots', executable('test-step-dots', 'test-step-dots.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('skip-disabled', executable('test-skip-disabled', 'test-skip-disabled.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('choice-cards', executable('test-choice-cards', 'test-choice-cards.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('step-page', executable('test-step-page', 'test-step-page.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('layout-check', executable('test-layout-check', 'test-layout-check.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('icon-text', executable('test-icon-text', 'test-icon-text.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('battery-meter', executable('test-battery-meter', 'test-battery-meter.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('usage-row', executable('test-usage-row', 'test-usage-row.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('motion-engine', executable('test-motion-engine', 'test-motion-engine.c', dependencies: [minpocket_ui_dep, m_dep]), suite: 'unit')
test('choice-dialog', executable('test-choice-dialog', 'test-choice-dialog.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('id-churn', executable('test-id-churn', 'test-id-churn.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('datetime', executable('test-datetime', 'test-datetime.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('collections', executable('test-collections', 'test-collections.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('gallery', executable('test-gallery', 'test-gallery.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('paint', executable('test-paint', 'test-paint.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('picker', executable('test-picker', 'test-picker.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('home', executable('test-home', 'test-home.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('shelf-icon', executable('test-shelf-icon', 'test-shelf-icon.c', dependencies: minpocket_ui_dep), suite: 'unit')
markup_fixture = custom_target('markup-fixture', input: 'markup/fixture.json', output: 'markup-fixture.mpl', build_by_default: true,
  command: [py, files('../tools/mp-ui-markup.py'), '@INPUT@', '@OUTPUT@'])
test('markup', executable('test-markup', 'test-markup.c', dependencies: minpocket_ui_dep),
  args: [markup_fixture], suite: 'unit')
test('markup-compiler', py, args: [files('test-markup-compiler.py'), meson.current_build_dir() / 'markup-check.json'],
  suite: 'unit')

# 2.2.0 static archive: a small screen linked statically with unused code dropped renders, and is smaller than the
# same screen linked with the whole archive (GNU ld --gc-sections; Linux only).
if build_static and host_system == 'linux'
  static_dep = declare_dependency(link_with: libminpocket_ui_static, include_directories: public_inc,
    sources: version_h, dependencies: m_dep)
  static_shaken = executable('test-static', 'test-static.c', dependencies: static_dep,
    link_args: ['-Wl,--gc-sections'])
  static_whole = executable('test-static-whole', 'test-static.c', dependencies: m_dep,
    include_directories: public_inc, link_whole: libminpocket_ui_static)
  test('static', static_shaken, suite: 'unit')
  test('static-gc', py, args: ['-c', 'import os,sys; a,b=os.path.getsize(sys.argv[1]),os.path.getsize(sys.argv[2]); print(a,b); sys.exit(0 if a < b*0.8 else 1)',
    static_shaken, static_whole], suite: 'unit')
endif

test_goldens = executable('test-goldens', 'test-goldens.c', dependencies: [minpocket_ui_dep, core_dep])
foreach scene : ['box', 'row', 'col', 'stack', 'text', 'image', 'settings', 'dialog', 'toasts', 'level-hud', 'status-bar', 'status-glyphs', 'status-meters', 'setting-rows', 'power', 'switcher', 'collections', 'two-pane', 'gallery', 'viewer', 'gallery-flow', 'drawer', 'gallery-flow-empty', 'drawer-compact', 'canvas', 'picker', 'screen-tone', 'home', 'home-drawer', 'home-shortcuts', 'datetime-date', 'datetime-time', 'datetime-time12', 'progress-running', 'progress-done', 'progress-failed', 'search-typing', 'search-results', 'search-empty', 'step-dots', 'step-page-rows', 'step-page-cards', 'step-page-centred', 'step-page-worst']
  test('golden-' + scene, test_goldens,
    args: [scene, files('golden' / scene + '.ppm'), meson.current_build_dir() / scene + '.actual.ppm'],
    suite: 'golden')
endforeach

foreach scene : ['markup-home', 'markup-menu']
  test('golden-' + scene, test_goldens,
    args: [scene, files('golden' / scene + '.ppm'), meson.current_build_dir() / scene + '.actual.ppm', markup_fixture],
    suite: 'golden')
endforeach

test('golden-hud', executable('test-hud', 'test-hud.c', dependencies: core_dep),
  args: [files('golden/hud.ppm'), meson.current_build_dir() / 'hud.actual.ppm'], suite: 'golden')

golden = files('golden/synthetic-fixture.ppm')
test('golden-synthetic',
  executable('test-golden', 'test-golden.c', dependencies: core_dep),
  args: [golden, meson.current_build_dir() / 'synthetic-fixture.actual.ppm'],
  suite: 'golden')

if get_option('examples')
  # 2.11.0: every example run aborts on a layout issue (anything off the screen, out of its box or over a sibling).
  layout_env = ['MP_UI_LAYOUT_CHECK=abort']
  # The picker example browses this source tree: tests/golden -> Up -> choose the first file in tests.
  test('picker-headless', picker_example,
    args: [meson.project_source_root() / 'tests', '--headless', meson.current_build_dir() / 'picker.ppm',
           '--actions', 'accept,back,down,accept'], suite: 'smoke', env: layout_env)
  # The markup previewer on the synthetic fixture theme: Accept opens the focused game, then a few moves.
  test('markup-preview-headless', markup_example,
    args: [markup_fixture, '--headless', meson.current_build_dir() / 'markup-preview.ppm',
           '--actions', 'accept,down,back,right'], suite: 'smoke', env: layout_env)
  # The search example: "t" typed, Start to the results, Down twice, Start back to the keyboard and Start again,
  # then A plays the third match ("The Lost Tower" by the example's matcher).
  test('search-headless', search_example,
    args: ['--headless', meson.current_build_dir() / 'search.ppm', '--type', 't', '--matches',
           '--actions', 'menu,down,down,menu,menu,accept'], suite: 'smoke', env: layout_env)
  # The steps example: Start, Join the first network, Down from the switch past the disabled Date and Time rows to
  # Next, Next, then Back: Date and time is the step shown.
  test('steps-headless', steps_example,
    args: ['--headless', meson.current_build_dir() / 'steps.ppm', '--actions', 'accept,accept,down,accept,back'],
    suite: 'smoke', env: layout_env)
  test('settings-headless', settings_example,
    args: ['--headless', meson.current_build_dir() / 'settings.ppm',
           '--actions', 'accept,right,down,accept,up,accept,down,down,info'], suite: 'smoke', env: layout_env)
  test('settings-headless-270', settings_example,
    args: ['--headless', meson.current_build_dir() / 'settings-270.ppm', '--orientation', '270',
           '--actions', 'accept,down,info'], suite: 'smoke', env: layout_env)
  test('settings-headless-keyboard', settings_example,
    args: ['--headless', meson.current_build_dir() / 'settings-keyboard.ppm',
           '--actions', 'accept,down,down,down,down,accept,accept,r2,secondary,select'], suite: 'smoke', env: layout_env)
  test('settings-headless-datetime', settings_example,
    args: ['--headless', meson.current_build_dir() / 'settings-datetime.ppm',
           '--actions', 'down,down,down,down,down,down,down,down,down,down,down,accept,down,accept,down,right,down'], suite: 'smoke', env: layout_env)
  test('settings-headless-progress', settings_example,
    args: ['--headless', meson.current_build_dir() / 'settings-progress.ppm',
           '--actions', 'down,down,down,down,down,down,down,down,down,down,down,accept,down,down,down,down,accept'], suite: 'smoke', env: layout_env)
  test('hello-headless', hello,
    args: ['--headless', meson.current_build_dir() / 'hello.ppm'], suite: 'smoke', env: layout_env)
endif

# The exported symbols of the shared library (none on WebAssembly, where the library is a static archive).
if host_system != 'emscripten'
  test('abi', py, args: [files('../tools/abi-check.py'), 'check',
      '--lib', libminpocket_ui.full_path(),
      '--map', files('../src/libminpocket-ui.map'),
      '--include', meson.project_source_root() / 'include',
      '--soname', host_system == 'darwin' ? 'libminpocket-ui.' + soversion + '.dylib'
                                          : 'libminpocket-ui.so.' + soversion],
    depends: libminpocket_ui, suite: 'abi')
endif
test('tokens', py, args: [files('../tools/gen-tokens.py'), '--check', tokens_json], suite: 'unit')
test('icons', py, args: [files('../tools/gen-icons.py'), '--check',
    meson.project_source_root() / 'vendor/pixelarticons/svg', files('../icons/glyphs.txt')], suite: 'unit')
test('monogram-table', py, args: [files('../fonts/monogram/generate.py'), '--check'], suite: 'unit')
test('golden-sums', py, args: [files('../tools/audit.py'), '--check-golden-sums'],
  workdir: meson.project_source_root(), suite: 'audit')
test('audit', py, args: [files('../tools/audit.py')], workdir: meson.project_source_root(), suite: 'audit')
test('audit-rules', py, args: [files('test-audit.py')], suite: 'audit')
if get_option('examples') and sdl_dep.found()
  test('hello-sdl-dummy', hello, args: ['--frames', '3'],
    env: ['SDL_VIDEODRIVER=dummy'], suite: 'smoke')
  test('settings-sdl-dummy', settings_example, args: ['--frames', '3'],
    env: ['SDL_VIDEODRIVER=dummy'], suite: 'smoke')
endif

# mpui-lint (tools/mpui-lint.py): every rule fires on tests/lint/bad.c and nothing on good.c
python3 = find_program('python3', required: false)
if python3.found()
  test('lint', python3, args: files('test-lint.py'), suite: 'unit')
endif

# 2.18.0 loading stub (docs/STUB.md): a program linked with libminpocket-ui-stub.a calls the real library through it,
# and a function called too early, or missing from an older library, aborts naming itself.
if build_stub
  stub_fake = shared_library('stub-fake', 'stub-fake.c', install: false)
  test('stub', executable('test-stub', 'test-stub.c', dependencies: minpocket_ui_stub_dep),
    args: [libminpocket_ui.full_path(), stub_fake.full_path()], depends: [libminpocket_ui, stub_fake], suite: 'unit')
endif
