# SPDX-License-Identifier: LGPL-2.1-only
version_h = configure_file(input: 'version.h.in', output: 'version.h',
  configuration: version_conf, format: 'cmake@',
  install: true, install_dir: get_option('includedir') / 'minpocket' / 'ui')
install_headers('components.h', 'engine.h', 'export.h', 'features.h', 'glyphs.h', 'icons.h', 'input.h', 'markup.h', 'motion.h', 'render.h',
  'run.h', 'stub.h', 'style.h', 'tokens.h', 'ui.h',
  subdir: 'minpocket' / 'ui')
