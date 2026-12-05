#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-only
# Copyright (C) 2026 Maikel Dorta
"""ABI checks for libminpocket-ui.

  abi-check.py check --lib LIB --map MAP --include DIR [--soname NAME]
      The library exports exactly the global symbols of MAP, each in its map
      node (ELF), all prefixed mp_ui_; no Clay symbol is exported; public
      headers never mention Clay; the SONAME / install name is as expected.

  abi-check.py darwin-exports MAP OUT
      Writes the macOS exported-symbols list generated from MAP.
"""
import os
import re
import shutil
import subprocess
import sys


def parse_map(path):
    text = open(path, encoding="utf-8").read()
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    nodes = {}
    for match in re.finditer(r"([A-Za-z0-9_.]+)\s*\{(.*?)\}\s*([A-Za-z0-9_.]*)\s*;", text, flags=re.S):
        node, body = match.group(1), match.group(2)
        symbols = []
        section = None
        for token in re.split(r"[\s;]+", body):
            if token in ("global:", "local:"):
                section = token
            elif token and section == "global:":
                symbols.append(token)
        nodes[node] = symbols
    if not nodes:
        sys.exit("abi-check: no version node found in " + path)
    return nodes


def tool(names):
    for name in names:
        if name and shutil.which(name):
            return name
    sys.exit("abi-check: none of these tools found: " + ", ".join(n for n in names if n))


def run(cmd):
    return subprocess.run(cmd, check=True, capture_output=True, text=True).stdout


def elf_exports(lib, node_names=()):
    readelf = tool([os.environ.get("READELF"), "readelf", "llvm-readelf"])
    exports = {}
    for line in run([readelf, "-W", "--dyn-syms", lib]).splitlines():
        fields = line.split()
        if len(fields) < 8 or not fields[0].rstrip(":").isdigit():
            continue
        bind, ndx, name = fields[4], fields[6], fields[7]
        if ndx == "UND" or bind not in ("GLOBAL", "WEAK"):
            continue
        symbol, _, version = name.partition("@")
        version = version.lstrip("@")
        if fields[3] == "OBJECT" and ndx == "ABS" and (symbol == version or symbol in node_names):
            continue  # the version node definition itself
        exports[symbol] = version
    soname = None
    for line in run([readelf, "-W", "-d", lib]).splitlines():
        match = re.search(r"\(SONAME\)\s+Library soname: \[(.+)\]", line)
        if match:
            soname = match.group(1)
    return exports, soname


def darwin_exports(lib):
    exports = {}
    for line in run(["nm", "-gU", lib]).splitlines():
        fields = line.split()
        if len(fields) >= 3:
            exports[fields[2][1:] if fields[2].startswith("_") else fields[2]] = None
    install_name = run(["otool", "-D", lib]).splitlines()[-1].strip()
    return exports, os.path.basename(install_name)


def check(args):
    lib = args["--lib"]
    nodes = parse_map(args["--map"])
    expected = {symbol: node for node, symbols in nodes.items() for symbol in symbols}
    errors = []
    for symbol in expected:
        if not symbol.startswith("mp_ui_"):
            errors.append(f"map exports {symbol}, which lacks the mp_ui_ prefix")
    with open(lib, "rb") as handle:
        is_elf = handle.read(4) == b"\x7fELF"
    exports, soname = elf_exports(lib, set(nodes)) if is_elf else darwin_exports(lib)
    for symbol in sorted(set(exports) - set(expected)):
        errors.append(f"exported but not in the map: {symbol}")
    for symbol in sorted(set(expected) - set(exports)):
        errors.append(f"in the map but not exported: {symbol}")
    for symbol, version in exports.items():
        if "clay" in symbol.lower():
            errors.append(f"Clay symbol leaked: {symbol}")
        if is_elf and symbol in expected and version != expected[symbol]:
            errors.append(f"{symbol} has version node {version!r}, map says {expected[symbol]!r}")
    wanted = args.get("--soname")
    if wanted and soname != wanted:
        errors.append(f"SONAME/install name is {soname!r}, expected {wanted!r}")
    for root, _, files in os.walk(args["--include"]):
        for name in files:
            path = os.path.join(root, name)
            if re.search(r"clay", open(path, encoding="utf-8").read(), flags=re.I):
                errors.append(f"public header mentions Clay: {path}")
    if errors:
        print("\n".join("abi-check: " + e for e in errors), file=sys.stderr)
        return 1
    print(f"abi-check: OK, {len(exports)} symbols, soname {soname}")
    return 0


def main(argv):
    if len(argv) == 4 and argv[1] == "darwin-exports":
        nodes = parse_map(argv[2])
        with open(argv[3], "w", encoding="utf-8") as out:
            for symbols in nodes.values():
                for symbol in symbols:
                    out.write("_" + symbol + "\n")
        return 0
    if len(argv) >= 2 and argv[1] == "check":
        args = dict(zip(argv[2::2], argv[3::2]))
        if not {"--lib", "--map", "--include"} <= set(args):
            sys.exit(__doc__)
        return check(args)
    sys.exit(__doc__)


if __name__ == "__main__":
    sys.exit(main(sys.argv))
