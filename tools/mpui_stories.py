# SPDX-License-Identifier: LGPL-2.1-only
# Copyright (C) 2026 Maikel Dorta
"""Shared by tools/mpui-gallery.py and tools/mpui-mcp.py: builds mp-ui-stories and renders component stories,
draft layouts, and the reference text (header declarations, docs/COMPONENTS.md sections, tokens).

The build lives in .cache/stories in the checkout (ignored by Git). Where meson and ninja are on PATH on Linux it
builds natively; otherwise (macOS) it builds and runs in Docker: MPUI_DOCKER_IMAGE names an image with meson,
ninja, a C compiler and python3 (default minpocket-public-check), run without network and with the source
read-only.
"""
import json
import os
import platform
import re
import shutil
import struct
import subprocess
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CACHE = os.environ.get('MPUI_CACHE') or os.path.join(ROOT, '.cache', 'stories')
IMAGE = os.environ.get('MPUI_DOCKER_IMAGE', 'minpocket-public-check')
COMPONENTS_H = os.path.join(ROOT, 'include', 'minpocket', 'ui', 'components.h')
HEADERS = os.path.join(ROOT, 'include', 'minpocket', 'ui')
COMPONENTS_MD = os.path.join(ROOT, 'docs', 'COMPONENTS.md')
TOKENS = os.path.join(ROOT, 'themes', 'default', 'tokens.json')


# Public functions of components.h that need no story of their own: the second half of a pair (shown by the
# first half's stories) and calls that draw nothing.
COVERED_BY = {
    'mp_ui_page_end': 'mp_ui_page_begin',
    'mp_ui_step_page_end': 'mp_ui_step_page_begin',
    'mp_ui_pane_end': 'mp_ui_pane_begin',
    'mp_ui_screen_end': 'mp_ui_screen_begin',
    'mp_ui_screen_end_tone': 'mp_ui_screen_begin',
    'mp_ui_drawer_end': 'mp_ui_drawer_begin',
    'mp_ui_toast_post': 'mp_ui_toast_stack',
    'mp_ui_list_item': 'mp_ui_list',
    'mp_ui_grid_tile': 'mp_ui_grid',
    'mp_ui_info_field': 'mp_ui_info_section',
    'mp_ui_info_title': 'mp_ui_info_section',
    'mp_ui_info_fact': 'mp_ui_info_section',
    'mp_ui_shelf_card_view': 'mp_ui_shelf',
    'mp_ui_rail_with': 'mp_ui_rail',
    'mp_ui_choice_dialog_glyphs': 'mp_ui_choice_dialog',
}
NO_PICTURE = {'mp_ui_toast_count', 'mp_ui_toast_clear', 'mp_ui_datetime_format'}

class StoryError(Exception):
    pass


def native():
    return platform.system() == 'Linux' and shutil.which('meson') and shutil.which('ninja') and not os.environ.get(
        'MPUI_DOCKER_IMAGE')


def shell(script, timeout=600):
    """Runs a sh script with $S = the source, $C = the cache; returns (status, stdout, stderr)."""
    os.makedirs(CACHE, exist_ok=True)
    if native():
        env = dict(os.environ, S=ROOT, C=CACHE)
        p = subprocess.run(['sh', '-c', script], capture_output=True, text=True, env=env, timeout=timeout)
    else:
        p = subprocess.run(['docker', 'run', '--rm', '--network', 'none', '-e', 'S=/s', '-e', 'C=/c',
                            '-v', f'{ROOT}:/s:ro', '-v', f'{CACHE}:/c', IMAGE, 'sh', '-c', script],
                           capture_output=True, text=True, timeout=timeout)
    return p.returncode, p.stdout, p.stderr


BUILD = ('set -e; [ -f "$C/build/build.ninja" ] || meson setup "$C/build" "$S" -Dsdl=disabled -Dexamples=false '
         '>"$C/setup.log" 2>&1 || { tail -20 "$C/setup.log" >&2; exit 3; }; '
         'ninja -C "$C/build" stories/mp-ui-stories >"$C/ninja.log" 2>&1 || { grep -E "error|FAILED" "$C/ninja.log" '
         '| head -40 >&2; exit 3; }; ')
RUNNER = '"$C/build/stories/mp-ui-stories"'


def run_runner(args, timeout=600):
    quoted = ' '.join("'" + a.replace("'", "'\\''") + "'" for a in args)
    status, out, err = shell(BUILD + 'set +e; ' + RUNNER + ' ' + quoted, timeout)
    if status == 3:
        raise StoryError('build failed:\n' + err.strip())
    return status, out, err


def stories():
    status, out, err = run_runner(['list'])
    if status:
        raise StoryError(err.strip() or 'mp-ui-stories list failed')
    return json.loads(out)


def story_args():
    """The inputs each story asks for (story.h, 2.16.0): {story id: [{name, type, default, ...}]}."""
    status, out, err = run_runner(['args'])
    if status:
        raise StoryError(err.strip() or 'mp-ui-stories args failed')
    return json.loads(out)


def ppm_to_png(data):
    m = re.match(rb'P6\s+(\d+)\s+(\d+)\s+255\s', data)
    if not m:
        raise StoryError('not a PPM picture')
    w, h, pixels = int(m.group(1)), int(m.group(2)), data[m.end():]
    raw = b''.join(b'\0' + pixels[y * w * 3:(y + 1) * w * 3] for y in range(h))

    def chunk(kind, body):
        return struct.pack('>I', len(body)) + kind + body + struct.pack('>I', zlib.crc32(kind + body) & 0xffffffff)
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) +
            chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b''))


def _picture(name):
    path = os.path.join(CACHE, 'out', name)
    with open(path, 'rb') as f:
        data = f.read()
    os.unlink(path)
    return ppm_to_png(data)


def render(story_id):
    """Returns (png bytes, result dict with ok, engine_error and issues)."""
    os.makedirs(os.path.join(CACHE, 'out'), exist_ok=True)
    name = re.sub(r'[^A-Za-z0-9_.-]', '-', story_id) + '.ppm'
    status, out, err = run_runner(['render', story_id, '/c/out/' + name if not native() else
                                   os.path.join(CACHE, 'out', name)])
    if status == 2:
        raise StoryError(err.strip() or f'no story {story_id}')
    if not out.strip():
        raise StoryError(err.strip() or f'{story_id} could not render')
    return _picture(name), json.loads(out)


def render_all(directory):
    """Renders every story as PNG into directory; returns the results list."""
    os.makedirs(os.path.join(CACHE, 'all'), exist_ok=True)
    for old in os.listdir(os.path.join(CACHE, 'all')):
        os.unlink(os.path.join(CACHE, 'all', old))
    status, out, err = run_runner(['render-all', '/c/all' if not native() else os.path.join(CACHE, 'all')])
    if not out.strip():
        raise StoryError(err.strip() or 'render-all failed')
    results = json.loads(out)
    os.makedirs(directory, exist_ok=True)
    for r in results:
        component, name = r['id'].split('/', 1)
        src = os.path.join(CACHE, 'all', f'{component}--{name}.ppm')
        if os.path.exists(src):
            with open(src, 'rb') as f:
                png = ppm_to_png(f.read())
            with open(os.path.join(directory, f'{component}--{name}.png'), 'wb') as f:
                f.write(png)
    return results


def check(ids=()):
    status, out, err = run_runner(['check'] + list(ids))
    return status, (out + err).strip()


DRAFT = '''/* draft */
#include "story.h"
MP_STORY(draft, draft, %d, %d, "draft") {
#line 1 "draft"
%s
}
'''


def render_draft(code, width=960, height=720):
    """Compiles code as the body of a story (see stories/story.h) against the library and renders it. Returns
    (png or None, result dict or None, compiler messages)."""
    if not (16 <= width <= 1920 and 16 <= height <= 1920):
        raise StoryError('width and height must be 16..1920')
    d = os.path.join(CACHE, 'draft')
    os.makedirs(d, exist_ok=True)
    with open(os.path.join(d, 'draft.c'), 'w', encoding='utf-8') as f:
        f.write(DRAFT % (width, height, code))
    script = BUILD + (
        'set +e; D="$C/draft"; rm -f "$D/run" "$D/out.ppm"; '
        'python3 "$S/tools/gen-stories.py" "$D/index.c" "$D/draft.c" >&2 || exit 4; '
        'cc -std=c11 -Wall -Wextra -Wno-unused-parameter -I"$S/stories" -I"$S/include" -I"$C/build/include" '
        '"$S/stories/runner.c" "$S/stories/story-run.c" "$D/index.c" "$D/draft.c" -L"$C/build" -lminpocket-ui -Wl,-rpath,"$C/build" '
        '-o "$D/run" 2>"$D/cc.log"; cc=$?; cat "$D/cc.log" >&2; [ $cc = 0 ] || exit 4; '
        '"$D/run" render draft/draft "$D/out.ppm"')
    status, out, err = shell(script, 300)
    if status == 3:
        raise StoryError('build failed:\n' + err.strip())
    messages = re.sub(r'[^\n]*/draft/(index|draft)\.c', 'draft', err).strip()
    if status == 4 or not out.strip():
        return None, None, messages or 'the draft did not compile'
    result = json.loads(out)
    with open(os.path.join(d, 'out.ppm'), 'rb') as f:
        png = ppm_to_png(f.read())
    return png, result, messages


# ---- reference text ----

def _read(path):
    with open(path, encoding='utf-8') as f:
        return f.read()


def public_functions():
    return re.findall(r'^MP_UI_API\s+[^(]*?\b(mp_ui_\w+)\s*\(', _read(COMPONENTS_H), re.M)


def _comment_and_declaration(text, start):
    """The comment block right above position start and the declaration from start to its ';'."""
    end = text.index(';', start) + 1
    before = text[:start].rstrip('\n').split('\n')
    comment = []
    while before and (before[-1].strip().startswith(('/*', '*', '//')) or before[-1].strip().endswith('*/')):
        comment.insert(0, before.pop())
        if comment[0].strip().startswith(('/*', '//')):
            break
    return '\n'.join(comment), text[start:end]


def declaration(function):
    """Where a public function is declared, its comment and declaration, and the props structs it takes."""
    for name in sorted(os.listdir(HEADERS)):
        if not name.endswith('.h'):
            continue
        text = _read(os.path.join(HEADERS, name))
        m = re.search(r'^MP_UI_API\s+[^(;]*?\b' + re.escape(function) + r'\s*\(', text, re.M)
        if not m:
            continue
        comment, decl = _comment_and_declaration(text, m.start())
        types = []
        for t in dict.fromkeys(re.findall(r'\b(mp_ui_\w+_props|mp_ui_\w+_item|mp_ui_choice|mp_ui_task)\b', decl)):
            s = re.search(r'typedef struct ' + t + r' \{.*?\} ' + t + ';', text, re.S)
            if s:
                c, _ = _comment_and_declaration(text, s.start()) if s.start() else ('', '')
                types.append((c + '\n' if c else '') + s.group(0))
        return {'header': 'minpocket/ui/' + name, 'comment': comment, 'declaration': decl, 'types': types}
    return None


def doc_sections():
    """docs/COMPONENTS.md as (title, text) per '## ' section."""
    sections, title, lines = [], None, []
    for line in _read(COMPONENTS_MD).split('\n'):
        if line.startswith('## '):
            if title:
                sections.append((title, '\n'.join(lines).strip()))
            title, lines = line[3:].strip(), []
        elif title:
            lines.append(line)
    if title:
        sections.append((title, '\n'.join(lines).strip()))
    return sections


def doc_for(function):
    """The COMPONENTS.md section that calls the function most (`function(args`), else the one naming it most."""
    call = re.compile(re.escape(function) + r'\((?!\))')
    words = re.sub(r'_(begin|end|end_tone)$', '', function[len('mp_ui_'):]).replace('_', ' ')
    for title, text in doc_sections():  # a section named after the component ("Legend bar", "Step page (2.10.0)")
        if re.sub(r'\s*\(.*\)$', '', title).lower().replace('-', ' ') == words:
            return title, text
    best, count = None, (0, 0)
    for title, text in doc_sections():
        n = (len(call.findall(text)), text.count(function))
        if n > count:
            best, count = (title, text), n
    return best


def tokens():
    return json.loads(_read(TOKENS))


def story_source(story):
    lines = _read(os.path.join(ROOT, story['file'])).split('\n')
    start = story['line'] - 1
    depth, opened, out = 0, False, []
    for line in lines[start:]:
        out.append(line)
        text = re.sub(r'"(?:[^"\\]|\\.)*"', '""', line)
        depth += text.count('{') - text.count('}')
        opened = opened or '{' in text
        if opened and depth <= 0:
            break
    source = '\n'.join(out)
    script = re.search(r'^MP_STORY_SCRIPT\(\s*' + story['component'] + r'\s*,\s*' + story['name'] + r'\s*\).*?^\}',
                       '\n'.join(lines), re.S | re.M)
    return source + ('\n\n' + script.group(0) if script else '')


def try_files(paths, png_dir=None):
    """Builds the given story files (not yet in stories/meson.build) with the runner, checks them and, with
    png_dir, renders each story there as PNG. Returns (status, report text)."""
    rels = []
    for p in paths:
        full = os.path.abspath(p)
        if not full.startswith(ROOT + os.sep) or not full.endswith('.c'):
            raise StoryError(f'{p}: a .c file inside the checkout')
        rels.append(os.path.relpath(full, ROOT))
    tag = re.sub(r'[^A-Za-z0-9]+', '-', '-'.join(os.path.basename(r)[:-2] for r in rels))[:60]
    d = f'"$C/try-{tag}"'
    srcs = ' '.join(f'"$S/{r}"' for r in rels)
    script = (BUILD +
              f'set +e; D={d}; rm -rf "$D"; mkdir -p "$D/png"; '
              f'python3 "$S/tools/gen-stories.py" "$D/index.c" {srcs} || exit 4; '
              'cc -std=c11 -Wall -Wextra -Werror -Wmissing-prototypes -I"$S/stories" -I"$S/include" '
              f'-I"$C/build/include" "$S/stories/runner.c" "$S/stories/story-run.c" "$D/index.c" {srcs} -L"$C/build" -lminpocket-ui '
              '-Wl,-rpath,"$C/build" -o "$D/run" || exit 4; '
              '"$D/run" check; st=$?; ' +
              ('"$D/run" render-all "$D/png" >/dev/null; ' if png_dir else '') + 'exit $st')
    status, out, err = shell(script, 900)
    if status == 3:
        raise StoryError('library build failed:\n' + err.strip())
    if png_dir:
        os.makedirs(png_dir, exist_ok=True)
        src = os.path.join(CACHE, f'try-{tag}', 'png')
        for name in sorted(os.listdir(src)) if os.path.isdir(src) else []:
            with open(os.path.join(src, name), 'rb') as f:
                png = ppm_to_png(f.read())
            with open(os.path.join(png_dir, name[:-4] + '.png'), 'wb') as f:
                f.write(png)
    return status, (out + err).strip()


if __name__ == '__main__':
    import sys
    if len(sys.argv) >= 3 and sys.argv[1] == 'try':
        args, png = sys.argv[2:], None
        if '--png' in args:
            i = args.index('--png')
            png, args = args[i + 1], args[:i] + args[i + 2:]
        st, report = try_files(args, png)
        print(report)
        sys.exit(st)
    print('usage: mpui_stories.py try STORY.c... [--png DIR]', file=sys.stderr)
    sys.exit(2)
