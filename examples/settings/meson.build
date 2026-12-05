# SPDX-License-Identifier: LGPL-2.1-only
settings_example = executable('mp-ui-settings', 'settings.c', 'screen.c',
  dependencies: [minpocket_ui_dep, core_dep, backend_dep],
  c_args: sdl_dep.found() ? cc.get_supported_arguments('-Wno-pedantic') : [],
  install: false)
