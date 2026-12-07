#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-only
# Copyright (C) 2026 Maikel Dorta
"""Proves tools/audit.py blocks each class of private material.

Every sample is assembled at run time (the pieces are split) so this file
itself passes the audit. Each case runs the audit in a fresh temporary tree
that holds only that one sample and must be rejected; a clean tree must pass.
"""
import hashlib
import os
import subprocess
import sys
import tempfile

AUDIT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools", "audit.py")
J = "".join

CASES = {
    "private key": ("notes.txt", J(["-----BEGIN OPENSSH ", "PRIVATE KEY-----\nabc\n"])),
    "GitHub token": ("ci.txt", "token " + J(["gh", "p_", "A" * 36])),
    "API key": ("x.c", J(['const char *k = "sk', '-ant-', 'api03-xyz";'])),
    "credential assignment": ("app.conf", J(["pass", "word = hunter22\n"])),
    "Wi-Fi configuration": ("net.txt", J(["ss", "id=Home\n", "ps", "k=secret123\n"])),
    "home-directory path": ("doc.md", J(["see /Us", "ers/someone/project\n"])),
    "private workspace reference": ("doc.md", J(["copied from local", "dev/build\n"])),
    "e-mail address": ("AUTHORS", J(["someone", "@", "mail", ".com\n"])),
    "IPv4 address": ("doc.md", J(["ssh root@", "10.1", "2.3", ".4\n"])),
    "MAC address": ("doc.md", J(["a", "a:bb:cc:dd:ee:", "ff\n"])),
    "environment file": (".env", "X=1\n"),
    "key or certificate": ("server.pem", "x\n"),
    "image file": ("screens/home.png", "not really a png\n"),
    "disk/firmware image or archive": ("payload.img", "x\n"),
    "ROM or save file": ("roms/game.gba", "x\n"),
    "private folder": ("journal/2026.md", "x\n"),
    "binary file not listed": ("blob.dat", "\0\1\2"),
}


def run_audit(tree):
    env = dict(os.environ, GIT_CEILING_DIRECTORIES=os.path.dirname(tree))
    return subprocess.run([sys.executable, AUDIT], cwd=tree, capture_output=True, text=True, env=env)


def write(tree, path, text):
    full = os.path.join(tree, path)
    os.makedirs(os.path.dirname(full), exist_ok=True)
    with open(full, "w", encoding="utf-8") as handle:
        handle.write(text)


def main():
    failures = []
    with tempfile.TemporaryDirectory() as base:
        clean = os.path.join(base, "clean")
        write(clean, "README.md", "MinPocket UI, see https://example.org and 2.0.0-pre.1\n")
        write(clean, "tests/golden/SHA256SUMS", "")
        result = run_audit(clean)
        if result.returncode != 0:
            failures.append("clean tree was rejected:\n" + result.stderr)
        # A reviewed golden image without zero bytes is not scanned as text, but only with its listed hash.
        pixels = "P6\n2 1\n255\nwho" + "@" + "mailbox.net"
        golden = os.path.join(base, "golden")
        write(golden, "tests/golden/a.ppm", pixels)
        digest = hashlib.sha256(pixels.encode()).hexdigest()
        write(golden, "tests/golden/SHA256SUMS", f"{digest}  a.ppm\n")
        result = run_audit(golden)
        if result.returncode != 0:
            failures.append("approved golden was rejected:\n" + result.stderr)
        write(golden, "tests/golden/SHA256SUMS", f"{'0' * 64}  a.ppm\n")
        result = run_audit(golden)
        if result.returncode == 0 or "e-mail address" not in result.stderr:
            failures.append("golden with a wrong hash was not scanned as text")
        for index, (rule, (path, text)) in enumerate(CASES.items()):
            tree = os.path.join(base, f"case{index}")
            write(tree, path, text)
            result = run_audit(tree)
            if result.returncode == 0 or rule not in result.stderr:
                failures.append(f"{rule}: not blocked (exit {result.returncode})\n{result.stdout}{result.stderr}")
    if failures:
        print("\n".join(failures), file=sys.stderr)
        return 1
    print(f"test-audit: {len(CASES)} samples blocked, clean tree passes")
    return 0


if __name__ == "__main__":
    sys.exit(main())
