# SPDX-License-Identifier: LGPL-2.1-only
if host_machine.system() != 'windows'
  home_proto = executable('mp-ui-home-proto', 'home-proto.c',
    dependencies: [minpocket_ui_dep, cc.find_library('m', required: false)],
    install: false)
  test('home-proto-smoke', home_proto, args: ['--quick'], suite: 'smoke')
  test('home-proto-smoke-path3', home_proto, args: ['--quick', '--path', '3'], suite: 'smoke')
  test('home-proto-smoke-carousel', home_proto, args: ['--quick', '--carousel'], suite: 'smoke')
endif
