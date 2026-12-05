# SPDX-License-Identifier: LGPL-2.1-only
test('api', executable('test-api', 'test-api.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('text', executable('test-text', 'test-text.c', dependencies: core_dep), suite: 'unit')
test('engine', executable('test-engine', 'test-engine.c', dependencies: minpocket_ui_dep), suite: 'unit')
test('state', executable('test-state', 'test-state.c', dependencies: core_dep), suite: 'unit')

test_goldens = executable('test-goldens', 'test-goldens.c', dependencies: [minpocket_ui_dep, core_dep])
foreach scene : ['box', 'row', 'col', 'stack', 'text', 'image']
  test('golden-' + scene, test_goldens,
    args: [scene, files('golden' / scene + '.ppm'), meson.current_build_dir() / scene + '.actual.ppm'],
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
  test('hello-headless', hello,
    args: ['--headless', meson.current_build_dir() / 'hello.ppm'], suite: 'smoke')
endif

test('abi', py, args: [files('../tools/abi-check.py'), 'check',
    '--lib', libminpocket_ui.full_path(),
    '--map', files('../src/libminpocket-ui.map'),
    '--include', meson.project_source_root() / 'include',
    '--soname', host_system == 'darwin' ? 'libminpocket-ui.' + soversion + '.dylib'
                                        : 'libminpocket-ui.so.' + soversion],
  depends: libminpocket_ui, suite: 'abi')
test('tokens', py, args: [files('../tools/gen-tokens.py'), '--check', tokens_json], suite: 'unit')
test('monogram-table', py, args: [files('../fonts/monogram/generate.py'), '--check'], suite: 'unit')
test('golden-sums', py, args: [files('../tools/audit.py'), '--check-golden-sums'],
  workdir: meson.project_source_root(), suite: 'audit')
test('audit', py, args: [files('../tools/audit.py')], workdir: meson.project_source_root(), suite: 'audit')
test('audit-rules', py, args: [files('test-audit.py')], suite: 'audit')
if get_option('examples') and sdl_dep.found()
  test('hello-sdl-dummy', hello, args: ['--frames', '3'],
    env: ['SDL_VIDEODRIVER=dummy'], suite: 'smoke')
endif
