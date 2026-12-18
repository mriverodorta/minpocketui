#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-only
# Copyright (C) 2026 Maikel Dorta
"""Rasterises the vendored Pixelarticons SVGs and MinPocket's button glyphs
into 1-bit masks for the library.

Usage: gen-icons.py SVG_DIR GLYPHS.txt OUTPUT.h
       gen-icons.py --check SVG_DIR GLYPHS.txt

Pixelarticons are drawn on a 24x24 grid with axis-aligned paths; a pixel is
ink when its centre is inside the path (non-zero winding)."""
import re
import sys

# mp_ui_icon_id order (append only) -> Pixelarticons file name.
ICONS = [
    ("MONITOR", "monitor"), ("VOLUME", "volume-2"), ("POWER", "power"), ("WIFI", "wifi"),
    ("GAMEPAD", "gamepad"), ("ALBUM", "album"), ("BOOK_OPEN", "book-open"), ("GRID", "grid-3x3"),
    ("TOOLS", "tools"), ("FOLDER", "folder"), ("GLOBE", "globe"), ("SLIDERS", "sliders-vertical"),
    ("CHEVRON_RIGHT", "chevron-right"), ("CHECK", "check"), ("CLOSE", "close"), ("INFO", "info-box"),
    ("FILE", "@file"),
    ("SEARCH", "search"), ("HOME", "home"), ("STAR", "star"), ("DENO", "deno"), ("PLAY", "play"), ("STOP", "stop"),
    ("HEADPHONE", "headphone"), ("VOLUME_X", "volume-x"), ("DOWNLOAD", "download"), ("TASK", "clipboard-note"),
    ("WARNING", "warning-diamond"),
    ("CARTRIDGE", "@cartridge"), ("SD_CARD", "@sd-card"), ("HANDHELD", "@handheld"),
    ("CLOCK", "@clock"),  # 2.13.0
]
# "@name": MinPocket's own icon, icons/name.svg next to glyphs.txt (LGPL-2.1-only).
# mp_ui_icon_id order from MP_UI_GLYPH_A (append only).
GLYPHS = ["A", "B", "X", "Y", "L", "R", "START", "SELECT", "L2", "R2", "LEFT", "RIGHT", "UP", "DOWN"]
GLYPH_GRID, GLYPH_SCALE = 14, 2


def fail(message):
    sys.exit("gen-icons: " + message)


def path_polygons(d):
    tokens = re.findall(r"[MmLlHhVvZz]|-?\d*\.?\d+", d)
    polys, cur, x, y, start, cmd, i = [], [], 0.0, 0.0, (0.0, 0.0), None, 0
    while i < len(tokens):
        t = tokens[i]
        if re.fullmatch(r"[A-Za-z]", t):
            cmd = t
            i += 1
            if cmd in "Zz":
                if cur:
                    polys.append(cur)
                cur, (x, y) = [], start
                continue
        if cmd is None or cmd not in "MmLlHhVv":
            fail(f"unsupported path command near {t!r}")
        if cmd in "MmLl":
            nx, ny = float(tokens[i]), float(tokens[i + 1])
            i += 2
            if cmd.islower():
                nx, ny = x + nx, y + ny
            if cmd in "Mm":
                if cur:
                    polys.append(cur)
                cur, start = [(nx, ny)], (nx, ny)
                cmd = "l" if cmd == "m" else "L"  # further pairs are line-to
            else:
                cur.append((nx, ny))
            x, y = nx, ny
        elif cmd in "Hh":
            v = float(tokens[i])
            i += 1
            x = x + v if cmd == "h" else v
            cur.append((x, y))
        else:
            v = float(tokens[i])
            i += 1
            y = y + v if cmd == "v" else v
            cur.append((x, y))
    if cur:
        polys.append(cur)
    return polys


def winding(polys, px, py):
    w = 0
    for poly in polys:
        n = len(poly)
        for k in range(n):
            (x0, y0), (x1, y1) = poly[k], poly[(k + 1) % n]
            if y0 <= py < y1 or y1 <= py < y0:
                xc = x0 + (py - y0) * (x1 - x0) / (y1 - y0)
                if xc > px:
                    w += 1 if y1 > y0 else -1
    return w


def raster_svg(path):
    text = open(path, encoding="utf-8").read()
    if 'viewBox="0 0 24 24"' not in text:
        fail(f"{path}: expected a 24x24 viewBox")
    polys = []
    for d in re.findall(r'<path[^>]*\sd="([^"]+)"', text):
        polys.extend(path_polygons(d))
    if not polys:
        fail(f"{path}: no paths")
    rows = []
    for y in range(24):
        bits = 0
        for x in range(24):
            if winding(polys, x + 0.5, y + 0.5) != 0:
                bits |= 1 << x
        rows.append(bits)
    return 24, 24, rows


def read_glyphs(path):
    glyphs, name, grid = {}, None, []
    for raw in open(path, encoding="utf-8"):
        line = raw.strip()
        if not line or line.startswith("#") and not set(line) <= set("#."):
            continue
        if line.startswith("glyph "):
            name, grid = line.split()[1], []
            glyphs[name] = grid
            continue
        if name is None or not set(line) <= set("#.") or len(line) != GLYPH_GRID:
            fail(f"{path}: bad glyph line {raw!r}")
        grid.append(line)
    out = {}
    for name in GLYPHS:
        grid = glyphs.get(name)
        if not grid or len(grid) != GLYPH_GRID:
            fail(f"{path}: glyph {name} needs {GLYPH_GRID} rows")
        size = GLYPH_GRID * GLYPH_SCALE
        rows = []
        for line in grid:
            bits = 0
            for x, c in enumerate(line):
                if c == "#":
                    for s in range(GLYPH_SCALE):
                        bits |= 1 << (x * GLYPH_SCALE + s)
            rows.extend([bits] * GLYPH_SCALE)
        out[name] = (size, size, rows)
    return out


def generate(svg_dir, glyph_path):
    own_dir = glyph_path.rsplit("/", 1)[0] if "/" in glyph_path else "."
    icons = [(name, raster_svg(f"{own_dir}/{file[1:]}.svg" if file.startswith("@") else f"{svg_dir}/{file}.svg"))
             for name, file in ICONS]
    glyphs = read_glyphs(glyph_path)
    lines = ["/* SPDX-License-Identifier: LGPL-2.1-only AND MIT */",
             "/* Generated by tools/gen-icons.py. Do not edit. MP_UI_ICON_* masks come from Pixelarticons",
             " * (MIT, Gerrit Halfmann, vendor/pixelarticons/LICENSE), except MP_UI_ICON_FILE (icons/file.svg);",
             " * MP_UI_GLYPH_* from icons/glyphs.txt. */",
             "#ifndef MP_UI_INTERNAL_ICONS_DATA_H", "#define MP_UI_INTERNAL_ICONS_DATA_H", "#include <stdint.h>", "",
             "typedef struct mp_ui__icon_data { uint8_t width, height; uint32_t rows[28]; } mp_ui__icon_data;", ""]

    def entry(name, data):
        w, h, rows = data
        body = ", ".join("0x%07xu" % r for r in rows)
        return f"  {{{w}, {h}, {{{body}}}}}, /* {name} */"

    lines.append(f"static const mp_ui__icon_data mp_ui__icons[{len(icons)}] = {{")
    lines.extend(entry(n, d) for n, d in icons)
    lines.append("};")
    lines.append(f"static const mp_ui__icon_data mp_ui__glyphs[{len(GLYPHS)}] = {{")
    lines.extend(entry(n, glyphs[n]) for n in GLYPHS)
    lines.append("};")
    lines.extend(["", "#endif", ""])
    return "\n".join(lines), icons, glyphs


def main(argv):
    if len(argv) == 4 and argv[1] == "--check":
        generate(argv[2], argv[3])
        return 0
    if len(argv) == 5 and argv[1] == "--preview":
        _, icons, glyphs = generate(argv[2], argv[3])
        for name, (w, h, rows) in icons + list(glyphs.items()):
            if argv[4] in (name, "all"):
                print(name)
                for r in rows[:h]:
                    print("".join("#" if r >> x & 1 else "." for x in range(w)))
        return 0
    if len(argv) != 4:
        sys.exit(__doc__)
    text, _, _ = generate(argv[1], argv[2])
    with open(argv[3], "w", encoding="utf-8") as handle:
        handle.write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
