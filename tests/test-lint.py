#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-only
# Copyright (C) 2026 Maikel Dorta
"""mpui-lint's own check: bad.c gives exactly the findings in expected.txt (line and code), good.c and generated.h (a whole-file suppression) give none, and the
exit status says whether an error was found."""
import json
import os
import subprocess
import sys

here = os.path.dirname(os.path.abspath(__file__))
lint = os.path.join(here, "..", "tools", "mpui-lint.py")


def run(name):
    p = subprocess.run([sys.executable, lint, "--json", os.path.join(here, "lint", name)], capture_output=True,
                       text=True)
    return p.returncode, json.loads(p.stdout)


code, bad = run("bad.c")
got = sorted("%d %s" % (f["line"], f["code"]) for f in bad)
with open(os.path.join(here, "lint", "expected.txt")) as f:
    want = sorted(line.strip() for line in f if line.strip())
if got != want or code != 1:
    print("bad.c: exit %d, got %s, want %s" % (code, got, want))
    sys.exit(1)
code, good = run("good.c")
if good or code != 0:
    print("good.c: exit %d, findings %s" % (code, good))
    sys.exit(1)
code, generated = run("generated.h")  # a whole-file suppression
if generated or code != 0:
    print("generated.h: exit %d, findings %s" % (code, generated))
    sys.exit(1)
print("lint ok")
