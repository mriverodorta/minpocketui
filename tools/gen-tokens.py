#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-only
# Copyright (C) 2026 Maikel Dorta
"""Validate a MinPocket UI token file and generate the internal C header.

Usage: gen-tokens.py TOKENS.json OUTPUT.h
       gen-tokens.py --check TOKENS.json   (validate only)
"""
import json
import re
import sys

COLOR_ROLES = ["bg", "surface", "surface-2", "overlay", "border", "border-strong", "fg", "fg-muted", "fg-subtle",
               "accent", "accent-fg", "focus", "focus-bg", "focus-fg", "selection", "info", "danger", "warning",
               "success", "scrim", "track", "scrim-light", "input", "glass"]
SPACE_KEYS = ["0", "1", "1.5", "2", "2.5", "3", "4", "5", "6", "8", "10", "12", "16"]
RADIUS_KEYS = ["none", "sm", "md", "lg", "full"]
TYPE_KEYS = ["xs", "sm", "md", "lg", "xl", "2xl"]
BORDER_KEYS = ["0", "1", "2", "3"]
DURATION_KEYS = ["instant", "fast", "base", "slow", "page", "drawer"]
SPRING_KEYS = ["snappy", "smooth", "gentle", "bouncy"]
SIZE_KEYS = ["icon-sm", "icon-md", "icon-lg", "row-sm", "row-md", "row-lg", "rail", "rail-expanded", "header",
             "page-top", "inset", "legend", "row-setting", "rail-item", "track", "switch-w", "switch-h", "dialog",
             "dialog-min", "dialog-max", "glyph", "legend-slots", "row-list", "tray", "drawer", "field",
             "status-area"]
BREAKPOINT_KEYS = ["sm", "md", "lg"]


def fail(message):
    sys.exit("gen-tokens: " + message)


def ints(group, table, keys, low=0, high=65535):
    if not isinstance(table, dict):
        fail(f"{group} must be an object")
    missing = [k for k in keys if k not in table]
    extra = [k for k in table if k not in keys]
    if missing or extra:
        fail(f"{group}: missing {missing}, unknown {extra}")
    values = []
    for key in keys:
        value = table[key]
        if not isinstance(value, int) or isinstance(value, bool) or not low <= value <= high:
            fail(f"{group}.{key} must be an integer in [{low}, {high}]")
        values.append(value)
    return values


def ident(name):
    return re.sub(r"[^A-Z0-9]", "_", name.upper().replace(".", "_"))


def load(path):
    with open(path, encoding="utf-8") as handle:
        tokens = json.load(handle)
    if tokens.get("$schema_version") != 1:
        fail("$schema_version must be 1")
    palette = {k: v for k, v in tokens.get("palette", {}).items() if not k.startswith("$")}
    for key, value in palette.items():
        if not isinstance(value, str) or not re.fullmatch(r"#[0-9a-fA-F]{6}", value):
            fail(f"palette.{key} must be #rrggbb")
    colors = tokens.get("color", {})
    if sorted(colors) != sorted(COLOR_ROLES):
        fail(f"color roles must be exactly {COLOR_ROLES}")
    color_values = []
    for role in COLOR_ROLES:
        # "name" or "name/alpha" (alpha 0-255), for example a scrim.
        value = colors[role]
        name, _, alpha_text = value.partition("/") if isinstance(value, str) else ("", "", "")
        if name not in palette:
            fail(f"color.{role} must name a palette entry, got {value!r}")
        alpha = 255
        if alpha_text:
            if not alpha_text.isdigit() or not 0 <= int(alpha_text) <= 255:
                fail(f"color.{role}: alpha must be 0-255, got {alpha_text!r}")
            alpha = int(alpha_text)
        color_values.append((alpha << 24) | int(palette[name][1:], 16))
    if tokens.get("type", {}).get("font") != "monogram":
        fail("type.font must be monogram")
    type_table = {k: v for k, v in tokens["type"].items() if k != "font"}
    motion = tokens.get("motion", {})
    springs = motion.get("spring", {})
    if sorted(springs) != sorted(SPRING_KEYS):
        fail(f"motion.spring must be exactly {SPRING_KEYS}")
    spring_values = [ints(f"motion.spring.{k}", springs[k], ["duration_ms", "bounce_permille"], 0, 5000)
                     for k in SPRING_KEYS]
    stagger = ints("motion.stagger", motion.get("stagger"), ["step_ms", "max_items"], 0, 1000)
    elevation = tokens.get("elevation", {})
    if sorted(elevation) != ["0", "1", "2"]:
        fail("elevation must have levels 0, 1, 2")
    elevation_values = [ints(f"elevation.{k}", elevation[k], ["dim", "outline"], 0, 255) for k in ["0", "1", "2"]]
    known_paths = set()
    for group in ("palette", "color", "radius", "type", "elevation", "size", "breakpoint", "space", "border"):
        for key in tokens.get(group, {}):
            known_paths.add(f"{group}.{key}")
    for path_name in tokens.get("provisional", []):
        if path_name not in known_paths:
            fail(f"provisional entry {path_name} names no token")
    return {
        "colors": color_values,
        "space": ints("space", tokens.get("space"), SPACE_KEYS),
        "radius": ints("radius", tokens.get("radius"), RADIUS_KEYS),
        "type": ints("type", type_table, TYPE_KEYS, 1, 64),
        "border": ints("border", tokens.get("border"), BORDER_KEYS, 0, 16),
        "elevation": elevation_values,
        "durations": ints("motion.duration_ms", motion.get("duration_ms"), DURATION_KEYS, 0, 5000),
        "springs": spring_values,
        "stagger": stagger,
        "size": ints("size", tokens.get("size"), SIZE_KEYS),
        "breakpoint": ints("breakpoint", tokens.get("breakpoint"), BREAKPOINT_KEYS),
    }


def table(lines, ctype, name, prefix, keys, values, fmt="%d"):
    lines.append(f"enum {{")
    for key in keys:
        lines.append(f"  MP_UI__{prefix}_{ident(key)},")
    lines.append(f"  MP_UI__{prefix}_COUNT")
    lines.append("};")
    body = ", ".join(fmt % v for v in values)
    lines.append(f"static const {ctype} {name}[MP_UI__{prefix}_COUNT] = {{{body}}};")
    lines.append("")


def generate(t):
    lines = ["/* SPDX-License-Identifier: LGPL-2.1-only */",
             "/* Generated by tools/gen-tokens.py from themes/default/tokens.json. Do not edit. */",
             "#ifndef MP_UI_INTERNAL_DEFAULT_TOKENS_H", "#define MP_UI_INTERNAL_DEFAULT_TOKENS_H",
             "#include <stdint.h>", ""]
    table(lines, "uint32_t", "mp_ui__default_color", "COLOR", COLOR_ROLES, t["colors"], "0x%08xu")
    table(lines, "uint16_t", "mp_ui__default_space", "SPACE", SPACE_KEYS, t["space"])
    table(lines, "uint16_t", "mp_ui__default_radius", "RADIUS", RADIUS_KEYS, t["radius"])
    table(lines, "uint8_t", "mp_ui__default_type_scale", "TYPE", TYPE_KEYS, t["type"])
    table(lines, "uint8_t", "mp_ui__default_border", "BORDER", BORDER_KEYS, t["border"])
    table(lines, "uint16_t", "mp_ui__default_duration_ms", "DURATION", DURATION_KEYS, t["durations"])
    table(lines, "uint16_t", "mp_ui__default_size", "SIZE", SIZE_KEYS, t["size"])
    table(lines, "uint16_t", "mp_ui__default_breakpoint", "BREAKPOINT", BREAKPOINT_KEYS, t["breakpoint"])
    lines.append("/* {duration_ms, bounce_permille} */")
    table(lines, "uint16_t", "mp_ui__default_spring_duration_ms", "SPRING", SPRING_KEYS, [s[0] for s in t["springs"]])
    lines.append("static const uint16_t mp_ui__default_spring_bounce_permille[MP_UI__SPRING_COUNT] = {"
                 + ", ".join(str(s[1]) for s in t["springs"]) + "};")
    lines.append("/* {dim alpha, outline width} for elevation 0, 1, 2 */")
    lines.append("static const uint8_t mp_ui__default_elevation[3][2] = {"
                 + ", ".join("{%d, %d}" % tuple(e) for e in t["elevation"]) + "};")
    lines.append("#define MP_UI__STAGGER_STEP_MS %d" % t["stagger"][0])
    lines.append("#define MP_UI__STAGGER_MAX_ITEMS %d" % t["stagger"][1])
    lines.extend(["", "#endif", ""])
    return "\n".join(lines)


def main(argv):
    if len(argv) == 3 and argv[1] == "--check":
        load(argv[2])
        return 0
    if len(argv) != 3:
        sys.exit(__doc__)
    text = generate(load(argv[1]))
    with open(argv[2], "w", encoding="utf-8") as handle:
        handle.write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
