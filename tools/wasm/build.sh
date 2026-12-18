#!/bin/sh
# SPDX-License-Identifier: LGPL-2.1-only
# Builds UI 2 for WebAssembly in Docker (tools/wasm/Dockerfile) and copies the stories module to OUT (default
# .cache/wasm/out): mp-ui-stories-web.js and .wasm, for the live Storybook. TESTS=1 also runs the test suite under Node.
set -eu
here=$(cd "$(dirname "$0")/../.." && pwd)
out=${1:-$here/.cache/wasm/out}
image=${MPUI_WASM_IMAGE:-minpocket-wasm}
mkdir -p "$here/.cache/wasm" "$out"
docker image inspect "$image" >/dev/null 2>&1 || docker build -q -t "$image" "$here/tools/wasm" >/dev/null
docker run --rm --network none -v "$here:/s:ro" -v "$here/.cache/wasm:/c" -v "$out:/o" -e TESTS="${TESTS:-0}" "$image" sh -c '
  set -e
  [ -f /c/build/build.ninja ] || meson setup /c/build /s --cross-file /s/cross/wasm32-emscripten.ini \
    -Dsdl=disabled -Dexamples=false -Dtests=true --buildtype=release >/c/setup.log 2>&1 || { tail -30 /c/setup.log; exit 3; }
  if [ "$TESTS" = 1 ]; then ninja -C /c/build >/c/ninja.log 2>&1 || { grep -E "error|FAILED" /c/ninja.log | head -30; exit 3; }
    meson test -C /c/build --no-rebuild --print-errorlogs >/c/test.log 2>&1 || true; grep -E "^(Ok|Fail|Expected Fail|Skipped|Timeout):" /c/test.log
  else ninja -C /c/build stories/mp-ui-stories-web.js >/c/ninja.log 2>&1 || { grep -E "error|FAILED" /c/ninja.log | head -30; exit 3; }; fi
  cp /c/build/stories/mp-ui-stories-web.js /c/build/stories/mp-ui-stories-web.wasm /o/'
ls -l "$out"
