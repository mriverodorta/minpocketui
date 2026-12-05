#!/bin/sh
# SPDX-License-Identifier: LGPL-2.1-only
# Points this clone's git hooks at tools/hooks (pre-commit and pre-push audit).
set -eu
cd "$(git rev-parse --show-toplevel)"
git config core.hooksPath tools/hooks
echo "hooks enabled: $(git config core.hooksPath)"
