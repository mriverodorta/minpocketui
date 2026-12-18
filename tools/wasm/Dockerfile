# SPDX-License-Identifier: LGPL-2.1-only
# Build image for the WebAssembly build of UI 2 (the live Storybook): Emscripten 7.0.5, pinned by digest, with Meson 1.7.0
# (as the other public checks) and Ninja 1.13.2 (the nearest on PyPI). Build it with tools/wasm/build.sh.
FROM emscripten/emsdk@sha256:b65cf3fb6a6737d45401458342164e1e5a1f20b5917bc4dc6c445bae6a0f10c1
RUN pip3 install --break-system-packages --no-cache-dir meson==1.7.0 ninja==1.13.2
