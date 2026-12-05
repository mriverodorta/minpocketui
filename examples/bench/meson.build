# SPDX-License-Identifier: LGPL-2.1-only
if host_machine.system() != 'windows'
  bench = executable('mp-ui-bench', 'bench.c',
    dependencies: [minpocket_ui_dep],
    install: false)
  test('bench-smoke', bench, args: ['--quick'], suite: 'smoke')
endif
