# SPDX-License-Identifier: LGPL-2.1-only
# The template's screen on the build host (no device, no MinPocket SDK): preview.c steps it with simulated buttons.
# app.c, which runs it on the device, builds with the Makefile against the MinPocket SDK.
app_template_preview = executable('mp-ui-app-template-preview', 'preview.c', 'view.c',
  dependencies: [minpocket_ui_dep],
  install: false)
if get_option('tests')
  test('app-template', app_template_preview, suite: 'examples')
endif
