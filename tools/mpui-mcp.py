#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-only
# Copyright (C) 2026 Maikel Dorta
"""mpui-mcp: the minpocketui (UI 2) reference as an MCP server on stdio, for coding agents and design tools.

It answers from this checkout: the public components and their declarations, docs/COMPONENTS.md, the design
tokens, the component stories (stories/) rendered to PNG with their layout check, draft layouts compiled against
the library, and mpui-lint on a piece of screen code. Rendering builds mp-ui-stories in .cache/stories, natively on
Linux with meson, otherwise in Docker (MPUI_DOCKER_IMAGE, see tools/mpui_stories.py).

Register it, for example in a project's .mcp.json:
    {"mcpServers": {"minpocket-ui": {"command": "python3", "args": ["/path/to/minpocket-ui/tools/mpui-mcp.py"]}}}
"""
import base64
import json
import os
import re
import subprocess
import sys
import traceback

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mpui_stories as ms  # noqa: E402

PROTOCOLS = ('2025-06-18', '2025-03-26', '2024-11-05')
DOCS = ('COMPONENTS', 'DESIGN', 'LINT', 'MARKUP', 'APP-TEMPLATE')


def version():
    m = re.search(r"version:\s*'([^']+)'", open(os.path.join(ms.ROOT, 'meson.build'), encoding='utf-8').read())
    return m.group(1) if m else '0'


INSTRUCTIONS = (
    'minpocketui (UI 2) is the only UI toolkit of MinPocket screens: Clay layout and UI 2 components, no hand-made '
    'widgets or pixel positions. Before writing screen code: list_components, then get_component for each one you '
    'use (declaration, props, docs, stories with code). Look at a component with render_story; try a layout with '
    'render_draft (C, the body of a story) and keep it at 0 layout issues; run lint on the code. When no component '
    'does what a design needs, say so and ask for a new component instead of drawing one by hand.')

TOOLS = [
    {'name': 'list_components',
     'description': 'Every public UI 2 component (functions of minpocket/ui/components.h): its one-line purpose, '
                    'its docs section and how many stories show it.',
     'inputSchema': {'type': 'object', 'properties': {}}},
    {'name': 'get_component',
     'description': 'One component: header declaration and comment, the props structs it takes, its section of '
                    'docs/COMPONENTS.md, and its stories (id, summary, C source).',
     'inputSchema': {'type': 'object', 'properties': {'name': {'type': 'string', 'description':
                     'Public function, e.g. mp_ui_button (also any other mp_ui_* function for its declaration)'}},
                     'required': ['name']}},
    {'name': 'list_stories',
     'description': 'The component stories: id (component/name), summary, size in pixels, source file and line.',
     'inputSchema': {'type': 'object', 'properties': {'component': {'type': 'string', 'description':
                     'Only this component (optional)'}}}},
    {'name': 'render_story',
     'description': 'Renders a story at its size with the default theme and returns the PNG and its layout check '
                    '(issues: outside-parent, outside-screen, overlap, icon-text, text-cut, with paths and boxes).',
     'inputSchema': {'type': 'object', 'properties': {'id': {'type': 'string', 'description':
                     'component/name, e.g. mp_ui_button/disabled'}}, 'required': ['id']}},
    {'name': 'render_draft',
     'description': 'Compiles C code as the body of a story (stories/story.h: `ui` is the mp_ui *, MP_STORY_FRAME(ui) '
                    '{ ... } gives a padded column, static variables keep state) against the library, renders it '
                    'and returns the PNG and its layout check, or the compiler messages. For trying a layout '
                    'before it goes into a screen.',
     'inputSchema': {'type': 'object', 'properties': {
         'code': {'type': 'string', 'description': 'C statements declaring one frame with UI 2 calls'},
         'width': {'type': 'integer', 'description': 'Pixels, default 960 (the MP1 screen)'},
         'height': {'type': 'integer', 'description': 'Pixels, default 720'}}, 'required': ['code']}},
    {'name': 'check_stories',
     'description': 'Renders stories (all by default) and reports any layout issue or engine error.',
     'inputSchema': {'type': 'object', 'properties': {'ids': {'type': 'array', 'items': {'type': 'string'}}}}},
    {'name': 'lint',
     'description': 'Runs mpui-lint (docs/LINT.md: UI 2 rules for screen code) on C source and returns its '
                    'findings, each with a fix hint.',
     'inputSchema': {'type': 'object', 'properties': {'code': {'type': 'string', 'description':
                     'A C file or fragment'}}, 'required': ['code']}},
    {'name': 'read_doc',
     'description': 'A UI 2 document: ' + ', '.join(DOCS) + '. With section, only that "## " section.',
     'inputSchema': {'type': 'object', 'properties': {
         'name': {'type': 'string', 'enum': list(DOCS)},
         'section': {'type': 'string', 'description': 'Words of a section title (optional)'}},
         'required': ['name']}},
    {'name': 'list_tokens',
     'description': 'The default theme tokens (themes/default/tokens.json): colour roles, space scale, type sizes, '
                    'borders, sizes. Use their names (MP_UI_C_*, MP_UI_SP_*, MP_UI_T_*, MP_UI_SZ_*), never values.',
     'inputSchema': {'type': 'object', 'properties': {}}},
]


def text(s, error=False):
    return {'content': [{'type': 'text', 'text': s}], 'isError': error}


def summary_of(comment):
    s = re.sub(r'/\*|\*/|^\s*\*', ' ', comment, flags=re.M)
    s = ' '.join(s.split())
    m = re.match(r'(.+?\.)(\s|$)', s)
    s = m.group(1) if m else s
    return s if len(s) <= 180 else s[:177].rsplit(' ', 1)[0] + '...'


def stories_by_component():
    out = {}
    for s in ms.stories():
        out.setdefault(s['component'], []).append(s)
    return out


def issues_text(result):
    if result['ok']:
        return 'layout check: 0 issues'
    lines = [f"layout check: {result['issue_count']} issue(s), engine error {result['engine_error']}"]
    for i in result['issues']:
        lines.append(f"  {i['kind']} {i['path']} box {i['box']} room {i['room']}")
    return '\n'.join(lines)


def image(png, caption):
    return {'content': [{'type': 'image', 'data': base64.b64encode(png).decode(), 'mimeType': 'image/png'},
                        {'type': 'text', 'text': caption}], 'isError': False}


def call(name, args):
    if name == 'list_components':
        by = stories_by_component()
        rows = []
        for f in ms.public_functions():
            d = ms.declaration(f)
            doc = ms.doc_for(f)
            rows.append(f"- {f} — {summary_of(d['comment']) if d else ''} [docs: {doc[0] if doc else '-'}; "
                        f"stories: {len(by.get(f, []))}]")
        return text('\n'.join(rows))
    if name == 'get_component':
        f = args.get('name', '')
        d = ms.declaration(f)
        if not d:
            return text(f'no public function {f}', True)
        parts = [f"# {f} ({d['header']})", '```c', d['comment'], d['declaration'], '```']
        if d['types']:
            parts += ['## Types', '```c', '\n\n'.join(d['types']), '```']
        doc = ms.doc_for(f)
        if doc:
            parts += [f'## Docs: {doc[0]}', doc[1]]
        for s in stories_by_component().get(f, []):
            parts += [f"## Story {s['id']} ({s['width']}x{s['height']})", s['summary'], '```c', ms.story_source(s),
                      '```']
        return text('\n'.join(parts))
    if name == 'list_stories':
        c = args.get('component')
        return text(json.dumps([s for s in ms.stories() if not c or s['component'] == c], indent=1))
    if name == 'render_story':
        png, result = ms.render(args.get('id', ''))
        return image(png, f"{result['id']}: {issues_text(result)}")
    if name == 'render_draft':
        png, result, messages = ms.render_draft(args.get('code', ''), int(args.get('width') or 960),
                                                int(args.get('height') or 720))
        if not png:
            return text('compile failed:\n' + messages, True)
        return image(png, issues_text(result) + ('\ncompiler:\n' + messages if messages else ''))
    if name == 'check_stories':
        status, out = ms.check(args.get('ids') or [])
        return text(out, status != 0)
    if name == 'lint':
        d = os.path.join(ms.CACHE, 'lint')
        os.makedirs(d, exist_ok=True)
        path = os.path.join(d, 'code.c')
        with open(path, 'w', encoding='utf-8') as f:
            f.write(args.get('code', ''))
        p = subprocess.run([sys.executable, os.path.join(ms.ROOT, 'tools', 'mpui-lint.py'), 'code.c'],
                           capture_output=True, text=True, cwd=d)
        return text((p.stdout + p.stderr).strip() or 'no findings')
    if name == 'read_doc':
        doc = args.get('name', '')
        if doc not in DOCS:
            return text('documents: ' + ', '.join(DOCS), True)
        body = open(os.path.join(ms.ROOT, 'docs', doc + '.md'), encoding='utf-8').read()
        want = (args.get('section') or '').lower()
        if want:
            parts = re.split(r'(?m)^(?=## )', body)
            hits = [p for p in parts if p.startswith('## ') and want in p.split('\n', 1)[0].lower()]
            if not hits:
                return text('sections: ' + '; '.join(p.split('\n', 1)[0][3:] for p in parts if p.startswith('## ')),
                            True)
            body = '\n'.join(hits)
        return text(body)
    if name == 'list_tokens':
        return text(json.dumps(ms.tokens(), indent=1))
    return text(f'unknown tool {name}', True)


def handle(msg):
    method, mid = msg.get('method'), msg.get('id')
    if mid is None:
        return None  # a notification
    if method == 'initialize':
        asked = (msg.get('params') or {}).get('protocolVersion')
        return {'protocolVersion': asked if asked in PROTOCOLS else PROTOCOLS[0],
                'capabilities': {'tools': {}},
                'serverInfo': {'name': 'minpocket-ui', 'version': version()},
                'instructions': INSTRUCTIONS}
    if method == 'ping':
        return {}
    if method == 'tools/list':
        return {'tools': TOOLS}
    if method == 'tools/call':
        p = msg.get('params') or {}
        try:
            return call(p.get('name'), p.get('arguments') or {})
        except ms.StoryError as e:
            return text(str(e), True)
        except Exception:  # report, keep serving
            return text(traceback.format_exc(limit=3), True)
    raise LookupError(method)


def main():
    for line in sys.stdin:
        if not line.strip():
            continue
        try:
            msg = json.loads(line)
        except ValueError:
            reply = {'jsonrpc': '2.0', 'id': None, 'error': {'code': -32700, 'message': 'parse error'}}
        else:
            try:
                result = handle(msg)
                if result is None:
                    continue
                reply = {'jsonrpc': '2.0', 'id': msg.get('id'), 'result': result}
            except LookupError as e:
                reply = {'jsonrpc': '2.0', 'id': msg.get('id'),
                         'error': {'code': -32601, 'message': f'method not found: {e}'}}
        sys.stdout.write(json.dumps(reply) + '\n')
        sys.stdout.flush()


if __name__ == '__main__':
    main()
