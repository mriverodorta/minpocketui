#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-only
# Copyright (C) 2026 Maikel Dorta
"""mpui-lint: checks C screen code written with minpocketui (UI 2) against the UI 2 rules (docs/LINT.md).

Usage: mpui-lint.py [--config FILE] [--json] [--warnings-as-errors] [PATH ...]

Without paths it reads the config (mpui-lint.json in the current folder by default): {"include": [globs],
"exclude": [globs], "rules": {"MPUI003": "warn" | "off" | "error"}}. Each finding prints as
`file:line:col: CODE severity: message (fix: ...)`. The exit status is 1 when an error is found, else 0.

A finding is allowed on purpose with a comment on its line, or on the line above the statement that holds it (the
comment then covers the whole statement):
    /* mpui-lint: allow MPUI003 -- the battery outline is drawn to the charger art's exact size */
A suppression needs a reason after `--`; one without a reason, or one that allows nothing, is itself an error.
`mpui-lint: allow-file MPUInnn -- why` in a file's first 10 lines covers the whole file (generated content such as
artwork or an icon family's coverage).
"""
import fnmatch
import glob
import json
import os
import re
import sys

RULES = {
    "MPUI001": ("error", "last-id-after-component",
                "last_id() after a component names one of the component's children, not the component",
                "take the id by its key before declaring it: id_of(ui, key, 0), or id_child(parent, key, 0)"),
    "MPUI002": ("error", "colour-literal",
                "a style colour given as a number, not a theme colour token",
                "use a colour token (MP_UI_C_*); a colour the theme lacks goes to the theme, not the screen"),
    "MPUI003": ("error", "pixel-size-literal",
                "a fixed pixel size or spacing in a style",
                "use GROW, FIT, PCT or a size token (MP_UI_FIXED(MP_UI_SZ_*)) and spacing tokens (MP_UI_SP_*); "
                "a size taken from content (an image's own width) is fine"),
    "MPUI004": ("error", "absolute-position",
                "an element placed by position or x/y offsets instead of by the layout",
                "let rows, columns and stacks place it; overlays, toasts and dialogs are components"),
    "MPUI005": ("error", "custom-paint",
                "a canvas or paint callback draws a widget by hand",
                "use a UI 2 component; a missing one is requested from the Minpocket-UI session"),
    "MPUI006": ("warn", "hand-api-table",
                "UI 2 functions resolved by hand with dlsym",
                "call mp_ui_* directly (the generated loading stub replaces these tables)"),
    "MPUI008": ("error", "positional-style-field",
                "a style item that is not a `.field =` designator (C gives it to whatever field comes next)",
                "name the field; an element index goes to mp_ui_open(ui, key, index, style), not to the style"),
    "MPUI009": ("error", "hand-drawn-art",
                "a picture drawn by hand: an opaque colour written into pixels, pixel art spelled out in strings, or a bitmap "
                "typed as a number table",
                "use a UI 2 icon or component in a theme colour; a missing icon or picture is requested from the "
                "Minpocket-UI session"),
    "MPUI007": ("error", "bad-suppression",
                "an mpui-lint suppression without a reason or for an unknown rule",
                "write `mpui-lint: allow MPUInnn -- why` with a known code and a reason"),
}

STYLE_OPENERS = re.compile(r"\(\s*(?:const\s+)?mp_ui_style\s*\)\s*\{|\bST\s*\(|\bMP_UI_(?:COL|ROW|STACK|BOX)\s*\(")
SUPPRESS = re.compile(r"mpui-lint:\s*allow\s+([A-Z0-9, ]+?)(?:\s+--\s*(.*?))?\s*(?:\*/|$)")
# A whole file (generated content: artwork, an icon family's coverage), in its first 10 lines.
FILE_SUPPRESS = re.compile(r"mpui-lint:\s*allow-file\s+([A-Z0-9, ]+?)(?:\s+--\s*(.*?))?\s*(?:\*/|$)")


def strip(source):
    """Comments and string contents blanked out (newlines and length kept, so offsets map back to lines)."""
    out = list(source)
    i, n = 0, len(source)
    while i < n:
        c = source[i]
        if source.startswith("//", i):
            j = source.find("\n", i)
            j = n if j < 0 else j
            for k in range(i, j):
                out[k] = " "
            i = j
        elif source.startswith("/*", i):
            j = source.find("*/", i + 2)
            j = n if j < 0 else j + 2
            for k in range(i, j):
                if out[k] != "\n":
                    out[k] = " "
            i = j
        elif c in "\"'":
            j = i + 1
            while j < n and source[j] != c:
                j += 2 if source[j] == "\\" else 1
            for k in range(i + 1, min(j, n)):
                if out[k] != "\n":
                    out[k] = " "
            i = j + 1
        else:
            i += 1
    return "".join(out)


def balanced(text, start):
    """End offset of the bracket that opens at start (exclusive), or len(text)."""
    pairs = {"(": ")", "{": "}", "[": "]"}
    stack = []
    for i in range(start, len(text)):
        c = text[i]
        if c in pairs:
            stack.append(pairs[c])
        elif stack and c == stack[-1]:
            stack.pop()
            if not stack:
                return i + 1
    return len(text)


class Finding:
    def __init__(self, path, line, col, code, detail=""):
        self.path, self.line, self.col, self.code, self.detail = path, line, col, code, detail
        self.severity = RULES[code][0]

    def text(self):
        _, name, message, fix = RULES[self.code]
        extra = ": " + self.detail if self.detail else ""
        return "%s:%d:%d: %s %s: %s%s [%s] (fix: %s)" % (self.path, self.line, self.col, self.code, self.severity,
                                                         message, extra, name, fix)

    def json(self):
        _, name, message, fix = RULES[self.code]
        return {"path": self.path, "line": self.line, "column": self.col, "code": self.code, "name": name,
                "severity": self.severity, "message": message, "detail": self.detail, "fix": fix}


def statement_start(text, offset):
    """Offset just after the `;`, `{` or `}` that ends the statement before offset, skipping bracketed parts."""
    depth = 0
    i = offset - 1
    while i >= 0:
        c = text[i]
        if c in ")]":
            depth += 1
        elif c in "([":
            if depth > 0:
                depth -= 1  # at depth 0 the offset sits inside these brackets: the statement goes on before them
        elif c == "}":
            if depth == 0:
                # a closing brace of a compound literal inside parentheses is skipped with them; here it ends a block
                return i + 1
            depth += 1
        elif c == "{":
            if depth == 0:
                return i + 1
            depth -= 1
        elif c == ";" and depth == 0:
            return i + 1
        i -= 1
    return 0


def statement_end_line(text, number):
    """Last line of the statement that starts on the line after `number` (a suppression covers all of it)."""
    offset = 0
    for _ in range(number):
        nl = text.find("\n", offset)
        if nl < 0:
            return number
        offset = nl + 1
    depth = 0
    for i in range(offset, len(text)):
        c = text[i]
        if c == "{" and depth == 0 and text[i + 1:].lstrip(" \t").startswith("\n"):
            return text.count("\n", 0, i) + 1  # a block opens: the suppression covers its header, not its body
        if c in "([{":
            depth += 1
        elif c in ")]}":
            depth -= 1
            if depth < 0:
                break
            if c == "}" and depth == 0:  # a statement that ends with its block (a loop or an MP_UI_* block)
                return text.count("\n", 0, i) + 1
        elif c == ";" and depth == 0:
            return text.count("\n", 0, i) + 1
    return number + 1


def line_col(text, offset):
    line = text.count("\n", 0, offset) + 1
    return line, offset - (text.rfind("\n", 0, offset) + 1) + 1


def check_style(path, text, start, end, found):
    body = text[start:end]

    def add(rel, code, detail):
        line, col = line_col(text, start + rel)
        found.append(Finding(path, line, col, code, detail))

    for m in re.finditer(r"\.(bg_argb|fg_argb|border_argb)\s*=", body):
        add(m.start(), "MPUI002", "." + m.group(1))
    for m in re.finditer(r"\.(bg|fg|border_color)\s*=\s*(0x[0-9a-fA-F]+|\d+)\b", body):
        add(m.start(), "MPUI002", ".%s = %s" % (m.group(1), m.group(2)))
    for m in re.finditer(r"\bMP_UI_PX\s*\(", body):
        arg_end = balanced(body, m.end() - 1)
        arg = body[m.end():arg_end - 1].strip()
        if re.fullmatch(r"[0-9]+u?|[A-Z][A-Z0-9_]*", arg):  # a number or a constant: a fixed size, not content's own
            add(m.start(), "MPUI003", "MP_UI_PX(%s)" % arg)
    for m in re.finditer(r"\.(gap_px|pad_px|radius_px|border_px|min_h_px|exact)\s*=", body):
        add(m.start(), "MPUI003", "." + m.group(1))
    for m in re.finditer(r"\.(position|anchor)\s*=|\.(x|y)\s*=(?!=)", body):
        add(m.start(), "MPUI004", "." + (m.group(1) or m.group(2)))


def top_items(inner):
    """(offset, item) for each comma-separated item of inner at bracket depth 0."""
    items, depth, begin = [], 0, 0
    for i, c in enumerate(inner):
        if c in "([{":
            depth += 1
        elif c in ")]}":
            depth -= 1
        elif c == "," and depth == 0:
            items.append((begin, inner[begin:i]))
            begin = i + 1
    items.append((begin, inner[begin:]))
    return items


def check_positional(path, text, opener, start, end, found):
    """MPUI008: every style item is a designator; the block macros' first two arguments are the ui and the key."""
    skip = 2 if opener.startswith("MP_UI_") else 0
    for index, (rel, item) in enumerate(top_items(text[start + 1:end - 1])):
        if index < skip or not item.strip() or item.strip().startswith(".") or item.strip() == "__VA_ARGS__":
            continue
        lead = len(item) - len(item.lstrip())
        line, col = line_col(text, start + 1 + rel + lead)
        found.append(Finding(path, line, col, "MPUI008", item.strip()[:40]))


MASKS = {"000000", "ffffff"}


def check_art(path, source, text, spans, found):
    """MPUI009: colours put into pixels outside a style, and '.'/'#' pixel-art rows."""
    def inside_style(offset):
        return any(a <= offset < b for a, b in spans)

    patterns = (r"\b0x[fF]{2}([0-9a-fA-F]{6})[uU]?\b",                  # an opaque 0xAARRGGBB colour
                r"<<\s*24\s*\)?\s*\|\s*0x([0-9a-fA-F]{6})[uU]?\b")      # alpha << 24 | 0xRRGGBB
    for pattern in patterns:
        for m in re.finditer(pattern, text):
            if m.group(1).lower() in MASKS or inside_style(m.start()):
                continue
            line, col = line_col(text, m.start())
            found.append(Finding(path, line, col, "MPUI009", m.group(0).split("|")[-1].strip()))
    # three or more string literals of one length close together, each a row of a few symbols with a background
    # ('.' or ' '): a bitmap typed by hand, in '#' or in palette letters
    def art_row(body):
        return (len(body) >= 5 and re.fullmatch(r"[.# a-zA-Z0-9@*+=-]+", body) is not None and
                "." in body and len(set(body)) <= 8)
    rows = [m for m in re.finditer(r'"([^"\\\n]*)"', source) if text[m.start()] == '"' and art_row(m.group(1))]
    i = 0
    while i < len(rows):
        j = i
        while (j + 1 < len(rows) and rows[j + 1].start() - rows[j].end() < 16 and
               len(rows[j + 1].group(1)) == len(rows[i].group(1))):
            j += 1
        if j - i >= 2:
            line, col = line_col(source, rows[i].start())
            found.append(Finding(path, line, col, "MPUI009", "%d rows of pixel art" % (j - i + 1)))
        i = j + 1
    # a bitmap as a number table: an array named for pixels, art, icons or glyphs with 64 or more numbers
    for m in re.finditer(r"\b(?:static\s+)?(?:const\s+)?(?:uint8_t|uint16_t|uint32_t|unsigned\s+char|char)\s+"
                         r"(\w*(?:pixel|art|icon|glyph|sprite|bitmap|mask)\w*)\s*(?:\[[^]]*\])+\s*=\s*\{", text, re.I):
        end = balanced(text, m.end() - 1)
        numbers = len(re.findall(r"\b(?:0x[0-9a-fA-F]+|\d+)[uU]?\b", text[m.end():end]))
        if numbers >= 64:
            line, col = line_col(text, m.start())
            found.append(Finding(path, line, col, "MPUI009", "%s: a %d-value bitmap" % (m.group(1), numbers)))


def lint_file(path, display):
    with open(path, encoding="utf-8", errors="replace") as f:
        source = f.read()
    text = strip(source)
    found = []
    seen = set()
    for m in STYLE_OPENERS.finditer(text):
        start = m.end() - 1
        end = balanced(text, start)
        if (start, end) in seen:
            continue
        seen.add((start, end))
        check_style(display, text, start, end, found)
        check_positional(display, text, m.group(0), start, end, found)
    check_art(display, source, text, seen, found)

    # MPUI001: last_id() not in the statement that opens the caller's own element or the one right after it.
    for m in re.finditer(r"(?:\bmp_ui_|(?<![A-Za-z0-9_]))last_id\s*\(", text):
        cur = statement_start(text, m.start())
        prev = statement_start(text, cur - 1) if cur > 0 else 0
        if not re.search(r"\b(?:open|open_stack|mp_ui_open|mp_ui_open_stack)\s*\(", text[prev:m.start()]):
            line, col = line_col(text, m.start())
            found.append(Finding(display, line, col, "MPUI001", "last_id()"))

    for m in re.finditer(r"\bmp_ui_canvas\s*\(|\.paint\s*=", text):
        line, col = line_col(text, m.start())
        found.append(Finding(display, line, col, "MPUI005", m.group(0).rstrip("( =")))
    table = list(re.finditer(r"dlsym\s*\([^;]*?\"mp_ui_|\bRESOLVE(?:_OPTIONAL)?\s*\(\s*\w+\s*,\s*\"mp_ui_", source))
    if table:  # one finding per file: the table is one piece of work
        line, col = line_col(source, table[0].start())
        found.append(Finding(display, line, col, "MPUI006", "%d function(s)" % len(table)))
    return apply_suppressions(display, source, text, found)


def apply_suppressions(display, source, text, found):
    lines = source.split("\n")
    allowed = {}  # line -> set of codes
    whole = set()  # codes allowed in the whole file
    out = []
    for number, line in enumerate(lines, 1):
        for m in FILE_SUPPRESS.finditer(line):
            codes = [c for c in re.split(r"[ ,]+", m.group(1).strip()) if c]
            reason = (m.group(2) or "").strip()
            bad = [c for c in codes if c not in RULES or c == "MPUI007"]
            if not reason or bad or not codes or number > 10:
                out.append(Finding(display, number, m.start() + 1, "MPUI007",
                                   "not in the first 10 lines" if number > 10 else
                                   "no reason" if not reason else "unknown " + ", ".join(bad)))
            else:
                whole.update(codes)
        for m in SUPPRESS.finditer(line):
            codes = [c for c in re.split(r"[ ,]+", m.group(1).strip()) if c]
            reason = (m.group(2) or "").strip()
            bad = [c for c in codes if c not in RULES or c == "MPUI007"]
            if not reason or bad or not codes:
                out.append(Finding(display, number, m.start() + 1, "MPUI007",
                                   "no reason" if not reason else "unknown " + ", ".join(bad)))
                continue
            for target in range(number, statement_end_line(text, number) + 1):
                allowed.setdefault(target, set()).update(codes)
    for f in found:
        if f.code in allowed.get(f.line, ()) or f.code in whole:
            continue
        out.append(f)
    return out


def files_from(config_path, paths, explicit):
    """The files to lint and the rule levels. Paths on the command line replace the config's include list; its rule
    levels still apply when the config exists (or was named with --config)."""
    if paths:
        result = []
        for p in paths:
            if os.path.isdir(p):
                for root, _, names in os.walk(p):
                    result += [os.path.join(root, n) for n in names if n.endswith((".c", ".h", ".inc"))]
            else:
                result.append(p)
        levels = {}
        if explicit or os.path.exists(config_path):
            with open(config_path) as f:
                levels = json.load(f).get("rules", {})
        return sorted(set(result)), levels
    with open(config_path) as f:
        config = json.load(f)
    base = os.path.dirname(os.path.abspath(config_path))
    result = set()
    for pattern in config.get("include", []):
        result.update(glob.glob(os.path.join(base, pattern), recursive=True))
    excluded = [os.path.join(base, p) for p in config.get("exclude", [])]
    result = [r for r in result if os.path.isfile(r) and not any(fnmatch.fnmatch(r, e) for e in excluded)]
    return sorted(result), config.get("rules", {})


def main(argv):
    config_path, explicit, as_json, strict, paths = "mpui-lint.json", False, False, False, []
    it = iter(argv)
    for a in it:
        if a == "--config":
            config_path, explicit = next(it), True
        elif a == "--json":
            as_json = True
        elif a == "--warnings-as-errors":
            strict = True
        elif a in ("-h", "--help"):
            print(__doc__)
            return 0
        elif a == "--rules":
            for code, (severity, name, message, fix) in sorted(RULES.items()):
                print("%s %-5s %-26s %s (fix: %s)" % (code, severity, name, message, fix))
            return 0
        else:
            paths.append(a)
    try:
        files, levels = files_from(config_path, paths, explicit)
    except (OSError, ValueError) as e:
        print("mpui-lint: %s" % e, file=sys.stderr)
        return 2
    findings = []
    for path in files:
        display = os.path.relpath(path)
        for f in lint_file(path, display):
            level = levels.get(f.code, f.severity)
            if level == "off":
                continue
            f.severity = "error" if strict and level == "warn" else level
            findings.append(f)
    findings.sort(key=lambda f: (f.path, f.line, f.col, f.code))
    if as_json:
        print(json.dumps([f.json() for f in findings], indent=2))
    else:
        for f in findings:
            print(f.text())
        errors = sum(f.severity == "error" for f in findings)
        print("mpui-lint: %d file(s), %d error(s), %d warning(s)" % (len(files), errors, len(findings) - errors),
              file=sys.stderr)
    return 1 if any(f.severity == "error" for f in findings) else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
