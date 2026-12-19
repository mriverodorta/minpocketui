# SPDX-License-Identifier: LGPL-2.1-only
# Copyright (C) 2026 Maikel Dorta
project('minpocket-ui', 'c',
  version: '2.20.0',
  license: 'LGPL-2.1-only',
  license_files: ['LICENSE'],
  meson_version: '>= 1.3.0',
  default_options: ['c_std=c11', 'warning_level=3', 'buildtype=debugoptimized'])

cc = meson.get_compiler('c')
py = import('python').find_installation('python3')
host_system = host_machine.system()

full_version = meson.project_version()
version_parts = full_version.split('-')
numeric = version_parts[0].split('.')
soversion = numeric[0]
version_conf = configuration_data({
  'MAJOR': numeric[0], 'MINOR': numeric[1], 'PATCH': numeric[2],
  'PRERELEASE': version_parts.length() > 1 ? version_parts[1] : '',
  'VERSION': full_version,
})

add_project_arguments(cc.get_supported_arguments(
  '-Wshadow', '-Wstrict-prototypes', '-Wmissing-prototypes', '-Wformat=2', '-Wvla', '-Wundef'),
  language: 'c')
if host_system in ['linux', 'emscripten']  # 2.16.0: Emscripten's libc too (strnlen, clock_gettime)
  add_project_arguments('-D_POSIX_C_SOURCE=200809L', language: 'c')
endif
# 2.2.0: a static archive for programs that cannot load the system library (MinPocket recovery). Every function and
# object gets its own section, so a static link with --gc-sections keeps only what the program reaches.
build_static = get_option('static_library')
if build_static
  add_project_arguments(cc.get_supported_arguments('-ffunction-sections', '-fdata-sections'), language: 'c')
endif

subdir('include/minpocket/ui')
public_inc = include_directories('include')
src_inc = include_directories('src')
font_inc = include_directories('fonts/monogram')
clay_inc = include_directories('vendor/clay', is_system: true)

# Default theme tokens: validated and turned into an internal header.
tokens_json = files('themes/default/tokens.json')
default_tokens_h = custom_target('default-tokens.h',
  input: tokens_json, output: 'default-tokens.h',
  command: [py, files('tools/gen-tokens.py'), '@INPUT@', '@OUTPUT@'])

# Built-in icons: vendored Pixelarticons SVGs and MinPocket's button glyphs as 1-bit masks.
icon_svg_dir = meson.current_source_dir() / 'vendor' / 'pixelarticons' / 'svg'
icon_glyphs = files('icons/glyphs.txt')
icons_data_h = custom_target('icons-data.h',
  input: [icon_glyphs, files('tools/gen-icons.py')], output: 'icons-data.h',
  depend_files: files('vendor/pixelarticons/svg/monitor.svg', 'vendor/pixelarticons/svg/volume-2.svg',
    'vendor/pixelarticons/svg/power.svg', 'vendor/pixelarticons/svg/wifi.svg', 'vendor/pixelarticons/svg/gamepad.svg',
    'vendor/pixelarticons/svg/album.svg', 'vendor/pixelarticons/svg/book-open.svg',
    'vendor/pixelarticons/svg/grid-3x3.svg', 'vendor/pixelarticons/svg/tools.svg', 'vendor/pixelarticons/svg/folder.svg',
    'vendor/pixelarticons/svg/globe.svg', 'vendor/pixelarticons/svg/sliders-vertical.svg',
    'vendor/pixelarticons/svg/chevron-right.svg', 'vendor/pixelarticons/svg/check.svg',
    'vendor/pixelarticons/svg/close.svg', 'vendor/pixelarticons/svg/info-box.svg', 'icons/file.svg',
    'vendor/pixelarticons/svg/headphone.svg', 'vendor/pixelarticons/svg/volume-x.svg',
    'vendor/pixelarticons/svg/download.svg', 'vendor/pixelarticons/svg/clipboard-note.svg',
    'vendor/pixelarticons/svg/warning-diamond.svg', 'icons/cartridge.svg', 'icons/sd-card.svg',
    'icons/handheld.svg', 'icons/clock.svg'),
  command: [py, files('tools/gen-icons.py'), icon_svg_dir, '@INPUT0@', '@OUTPUT@'])

# Internal core: canvas, Monogram text, PPM I/O, Clay. Linked whole into the
# shared library with hidden visibility; tests and examples link it directly.
clay_c_args = cc.get_supported_arguments('-Wno-missing-prototypes', '-Wno-shadow', '-Wno-unused-parameter',
  '-Wno-missing-field-initializers', '-Wno-pedantic', '-Wno-strict-prototypes', '-Wno-sign-compare',
  '-Wno-unused-variable', '-Wno-unused-function', '-Wno-format-nonliteral', '-Wno-undef')
clay_lib = static_library('mp-ui-clay', 'src/layout/clay-impl.c',
  include_directories: clay_inc, c_args: clay_c_args,
  gnu_symbol_visibility: 'hidden', pic: true, install: false)
root_inc = include_directories('.')
m_dep = cc.find_library('m', required: false)
core_lib = static_library('mp-ui-core',
  'src/core/canvas.c', 'src/core/text.c', 'src/core/ppm.c',
  'src/theme.c', 'src/style.c', 'src/engine.c', 'src/check.c', 'src/render.c', 'src/hud.c', 'src/clock.c',
  'src/input.c', 'src/motion.c', 'src/icons.c',
  'src/components/common.c', 'src/components/page.c', 'src/components/rows.c', 'src/components/dialogs.c',
  'src/components/legend.c', 'src/components/toasts.c',
  'src/components/level-hud.c', 'src/components/status-bar.c', 'src/components/backdrop.c', 'src/components/task-switcher.c', 'src/components/keyboard.c', 'src/components/datetime.c', 'src/components/progress-view.c', 'src/components/step-dots.c', 'src/components/choice-cards.c', 'src/components/step-page.c', 'src/components/icon-text.c',
  'src/components/search.c',
  'src/components/collections.c', 'src/components/picker.c', 'src/components/home.c',
  'src/markup/markup.c',
  'src/layout/layout-clay.c',
  version_h, default_tokens_h, icons_data_h,
  include_directories: [root_inc, public_inc, src_inc, font_inc, clay_inc],
  dependencies: m_dep,
  gnu_symbol_visibility: 'hidden', pic: true, install: false)
core_dep = declare_dependency(link_with: [core_lib, clay_lib], sources: [default_tokens_h, version_h, icons_data_h],
  include_directories: [root_inc, public_inc, src_inc], dependencies: m_dep)

# Public shared library ----------------------------------------------------
# 2.16.0: WebAssembly (Emscripten, cross/wasm32-emscripten.ini) has no shared libraries; there the library is the same
# objects as a static archive, and the stories also build as a browser module (stories/wasm-host.c).
if host_system == 'emscripten'
  libminpocket_ui = static_library('minpocket-ui',
    'src/version.c', 'src/features.c', version_h,
    include_directories: public_inc,
    link_whole: [core_lib, clay_lib],
    dependencies: m_dep,
    install: false)
else
  map_file = files('src/libminpocket-ui.map')
  lib_link_args = []
  lib_link_depends = [map_file]
  if host_system == 'darwin'
    darwin_exports = custom_target('libminpocket-ui.exports',
      input: map_file, output: 'libminpocket-ui.exports',
      command: [py, files('tools/abi-check.py'), 'darwin-exports', '@INPUT@', '@OUTPUT@'])
    lib_link_args += ['-Wl,-exported_symbols_list,' + darwin_exports.full_path()]
    lib_link_depends += [darwin_exports]
  else
    lib_link_args += ['-Wl,--version-script=' + (meson.current_source_dir() / 'src' / 'libminpocket-ui.map'),
                      '-Wl,-z,relro', '-Wl,-z,now']  # --no-undefined comes from b_lundef
  endif

  libminpocket_ui = shared_library('minpocket-ui',
    'src/version.c', 'src/features.c', version_h,
    include_directories: public_inc,
    link_whole: [core_lib, clay_lib],
    dependencies: m_dep,
    gnu_symbol_visibility: 'hidden',
    link_args: lib_link_args, link_depends: lib_link_depends,
    version: version_parts[0], soversion: soversion,
    darwin_versions: [soversion, version_parts[0]],
    install: true)
endif

# The same objects as a static archive (option static_library). Static programs link it with
# `pkg-config --static --libs minpocket-ui` and -static; the public API and its behaviour are the shared library's.
if build_static
  libminpocket_ui_static = static_library('minpocket-ui',
    'src/version.c', 'src/features.c', version_h,
    include_directories: public_inc,
    link_whole: [core_lib, clay_lib],
    dependencies: m_dep,
    pic: false,
    install: true)
endif

# The loading stub (2.18.0, docs/STUB.md): every exported function as a jump through a table that
# mp_ui_stub_load() fills from libminpocket-ui.so.2 opened with dlopen(), generated from the version map, so programs
# call mp_ui_* directly and still load UI 2 on first use. ELF Linux on x86_64 and aarch64.
build_stub = host_system == 'linux' and host_machine.cpu_family() in ['x86_64', 'aarch64']
if build_stub
  stub_c = custom_target('mp-ui-stub.c',
    input: files('src/libminpocket-ui.map'), output: 'mp-ui-stub.c',
    depend_files: files('tools/mpui-stub.py', 'tools/abi-check.py'),
    command: [py, files('tools/mpui-stub.py'), '@INPUT@', '@OUTPUT@'])
  dl_dep = cc.find_library('dl', required: false)
  thread_dep = dependency('threads')
  libminpocket_ui_stub = static_library('minpocket-ui-stub', stub_c, 'src/stub/stub.c',
    include_directories: [public_inc, include_directories('src/stub')],
    dependencies: [dl_dep, thread_dep],
    install: true)
  minpocket_ui_stub_dep = declare_dependency(link_with: libminpocket_ui_stub,
    include_directories: public_inc, sources: version_h, dependencies: [dl_dep, thread_dep])
  import('pkgconfig').generate(libminpocket_ui_stub,
    name: 'minpocket-ui-stub',
    description: 'MinPocket UI loading stub: call mp_ui_* directly, load libminpocket-ui.so.2 on first use',
    url: 'https://github.com/mriverodorta/minpocketui',
    libraries: dl_dep.found() ? ['-ldl', '-pthread'] : ['-pthread'],
    version: full_version)
endif

minpocket_ui_dep = declare_dependency(link_with: libminpocket_ui,
  include_directories: public_inc, sources: version_h)
meson.override_dependency('minpocket-ui', minpocket_ui_dep)

import('pkgconfig').generate(libminpocket_ui,
  name: 'minpocket-ui',
  description: 'MinPocket UI: native C UI framework (tokens, components, layout, motion)',
  url: 'https://github.com/mriverodorta/minpocketui',
  libraries_private: m_dep.found() ? ['-lm'] : [],
  version: full_version)

# The theme markup compiler (docs/MARKUP.md)
install_data('tools/mp-ui-markup.py', install_dir: get_option('bindir'), rename: 'mp-ui-markup',
  install_mode: 'rwxr-xr-x')
install_data('themes/default/tokens.json', install_dir: get_option('datadir') / 'minpocket-ui' / 'themes' / 'default')
install_data('LICENSE', 'THIRD_PARTY.md', 'vendor/clay/LICENSE.md', 'fonts/monogram/CC0-1.0.txt',
  'vendor/pixelarticons/LICENSE',
  rename: ['LICENSE', 'THIRD_PARTY.md', 'clay-LICENSE.md', 'monogram-CC0-1.0.txt', 'pixelarticons-LICENSE'],
  install_dir: get_option('datadir') / 'doc' / 'minpocket-ui')

# Desktop backend (SDL2) ---------------------------------------------------
sdl_dep = dependency('sdl2', required: get_option('sdl'))
if sdl_dep.found()
  # The backend includes core/canvas.h, which uses the public headers (glyphs.h, the generated version.h).
  sdl_lib = static_library('mp-ui-sdl', 'src/backend/sdl.c', version_h,
    include_directories: [public_inc, src_inc], dependencies: sdl_dep,
    c_args: cc.get_supported_arguments('-Wno-pedantic'), install: false)
  backend_dep = declare_dependency(link_with: sdl_lib, dependencies: sdl_dep,
    compile_args: '-DMP_UI_HAVE_SDL=1')
else
  backend_dep = declare_dependency()
endif

if get_option('examples')
  subdir('examples/hello')
  subdir('examples/bench')
  subdir('examples/home-proto')
  subdir('examples/settings')
  subdir('examples/picker')
  subdir('examples/search')
  subdir('examples/steps')
  subdir('examples/charging')
  subdir('examples/markup')
  subdir('examples/app-template')
endif
if get_option('tests')
  subdir('stories')
  subdir('tests')
endif
