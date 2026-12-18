#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-only
# Copyright (C) 2026 Maikel Dorta
"""mpui-gallery: renders every component story (stories/) and writes a browsable gallery.

Usage: mpui-gallery.py [--single] [OUTDIR]     (default .cache/gallery; open OUTDIR/index.html)

--single also writes OUTDIR/gallery.html with every picture inside it, one file to send or open anywhere.

One page, no outside assets: the components in the order of docs/COMPONENTS.md, each with its purpose, its
declaration and its docs, then its stories at their real pixel size with the layout check result and the C source.
Rendering is as in tools/mpui_stories.py (natively on Linux with meson, otherwise Docker).
"""
import base64
import html
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mpui_stories as ms  # noqa: E402

CSS = '''
:root { --bg:#161929; --surface:#1f2335; --surface2:#292e42; --fg:#c0caf5; --muted:#7a83a8; --accent:#7aa2f7;
  --ok:#9ece6a; --bad:#f7768e; --border:#3b4261; }
* { box-sizing: border-box; }
body { margin:0; background:var(--bg); color:var(--fg); font:15px/1.5 ui-monospace, Menlo, Consolas, monospace; }
nav { position:fixed; top:0; bottom:0; left:0; width:270px; overflow:auto; padding:16px; background:var(--surface);
  border-right:1px solid var(--border); }
nav h1 { font-size:16px; margin:0 0 4px; } nav p { color:var(--muted); margin:0 0 12px; font-size:12px; }
nav input { width:100%; padding:6px 8px; margin-bottom:12px; background:var(--bg); color:var(--fg);
  border:1px solid var(--border); font:inherit; }
nav a { display:block; color:var(--fg); text-decoration:none; padding:2px 0; font-size:13px; }
nav a:hover { color:var(--accent); } nav .section { color:var(--muted); margin-top:10px; font-size:12px; }
nav .none { color:var(--bad); }
main { margin-left:270px; padding:24px 32px 80px; max-width:1500px; }
section.component { border-top:1px solid var(--border); padding-top:20px; margin-top:28px; }
h2 { font-size:20px; margin:0; color:var(--accent); } h2 small { color:var(--muted); font-size:13px; }
.summary { margin:4px 0 12px; }
pre { background:var(--surface); padding:10px 12px; overflow:auto; font-size:13px; border:1px solid var(--border); }
details { margin:6px 0; } summary { cursor:pointer; color:var(--muted); }
.stories { display:flex; flex-wrap:wrap; gap:20px; margin-top:12px; }
figure { margin:0; background:var(--surface); border:1px solid var(--border); padding:10px; max-width:100%; }
figure img { display:block; image-rendering:pixelated; max-width:100%; height:auto; border:1px solid var(--border); }
figcaption { margin-top:6px; font-size:13px; max-width:960px; }
.badge { display:inline-block; padding:0 6px; font-size:12px; margin-right:6px; }
.ok { background:#2b3b2a; color:var(--ok); } .bad { background:#4a2530; color:var(--bad); }
.missing { color:var(--bad); }
'''

SCRIPT = '''
const box = document.getElementById('filter');
box.addEventListener('input', () => {
  const q = box.value.toLowerCase();
  document.querySelectorAll('section.component').forEach(s => {
    s.style.display = s.dataset.name.includes(q) || s.textContent.toLowerCase().includes(q) ? '' : 'none'; });
  document.querySelectorAll('nav a').forEach(a => {
    a.style.display = a.textContent.toLowerCase().includes(q) ? '' : 'none'; });
});
'''


def esc(s):
    return html.escape(s, quote=True)


def markdown(text):
    """The small part of Markdown docs/COMPONENTS.md uses: code fences, paragraphs, lists, `code`."""
    out, para, code = [], [], None

    def inline(s):
        return re.sub(r'`([^`]+)`', lambda m: '<code>' + m.group(1) + '</code>', esc(s))

    def flush():
        if para:
            out.append('<p>' + inline(' '.join(para)) + '</p>')
            para.clear()
    for line in text.split('\n'):
        if line.startswith('```'):
            if code is None:
                flush()
                code = []
            else:
                out.append('<pre>' + esc('\n'.join(code)) + '</pre>')
                code = None
        elif code is not None:
            code.append(line)
        elif not line.strip():
            flush()
        elif line.lstrip().startswith(('- ', '* ')) and not para:
            out.append('<p>&bull; ' + inline(line.lstrip()[2:]) + '</p>')
        else:
            para.append(line.strip())
    flush()
    return '\n'.join(out)


def summary_of(comment):
    s = ' '.join(re.sub(r'/\*|\*/|^\s*\*', ' ', comment, flags=re.M).split())
    m = re.match(r'(.+?\.)(\s|$)', s)
    return m.group(1) if m else s


def main(argv):
    single = '--single' in argv
    argv = [a for a in argv if a != '--single']
    out = os.path.abspath(argv[1] if len(argv) > 1 else os.path.join(ms.ROOT, '.cache', 'gallery'))
    img = os.path.join(out, 'img')
    stories = ms.stories()
    results = {r['id']: r for r in ms.render_all(img)}
    by = {}
    for s in stories:
        by.setdefault(s['component'], []).append(s)
    functions = ms.public_functions()
    extra = [c for c in by if c not in functions]
    order = {t: i for i, (t, _) in enumerate(ms.doc_sections())}
    entries = []
    for f in functions + extra:
        doc = ms.doc_for(f)
        entries.append((order.get(doc[0], 999) if doc else 999, f, doc))
    entries.sort(key=lambda e: (e[0], (functions + extra).index(e[1])))

    nav, body, current = [], [], None
    shown = failed = 0
    for _, f, doc in entries:
        if f in ms.COVERED_BY or f in ms.NO_PICTURE:
            continue
        title = doc[0] if doc else 'Other'
        if title != current:
            nav.append(f'<div class="section">{esc(title)}</div>')
            current = title
        own = by.get(f, [])
        nav.append(f'<a href="#{f}"{"" if own else " class=none"}>{esc(f)} ({len(own)})</a>')
        d = ms.declaration(f)
        part = [f'<section class="component" id="{f}" data-name="{f}">',
                f'<h2>{esc(f)} <small>{esc(title)}</small></h2>',
                f'<p class="summary">{esc(summary_of(d["comment"])) if d else ""}</p>',
                ''.join(f'<p>Its stories also show <code>{esc(p)}</code>.</p>' for p, q in ms.COVERED_BY.items()
                        if q == f)]
        if d:
            part.append('<details><summary>Declaration</summary><pre>' +
                        esc((d['comment'] + '\n' if d['comment'] else '') + d['declaration'] +
                            ('\n\n' + '\n\n'.join(d['types']) if d['types'] else '')) + '</pre></details>')
        if doc:
            part.append(f'<details><summary>Docs: {esc(doc[0])}</summary>{markdown(doc[1])}</details>')
        if not own:
            part.append('<p class="missing">No story yet.</p>')
        part.append('<div class="stories">')
        for s in own:
            r = results.get(s['id'], {})
            ok = r.get('ok')
            shown += 1
            failed += not ok
            badge = ('<span class="badge ok">0 layout issues</span>' if ok else
                     f'<span class="badge bad">{r.get("issue_count", "?")} layout issue(s), engine error '
                     f'{r.get("engine_error", "?")}</span>')
            issues = ''.join(f'<br>{esc(i["kind"])} {esc(i["path"])} box {i["box"]} room {i["room"]}'
                             for i in r.get('issues', []))
            part.append(
                f'<figure id="{esc(s["id"])}"><img src="img/{s["component"]}--{s["name"]}.png" width="{s["width"]}" '
                f'height="{s["height"]}" alt="{esc(s["id"])}" loading="lazy"><figcaption><b>{esc(s["name"])}</b> '
                f'{s["width"]}&times;{s["height"]} &mdash; {esc(s["summary"])}<br>{badge}{issues}'
                f'<details><summary>{esc(s["file"])}:{s["line"]}</summary><pre>{esc(ms.story_source(s))}</pre>'
                '</details></figcaption></figure>')
        part.append('</div></section>')
        body.append('\n'.join(part))
    covered = sum(1 for f in functions if f in by or ms.COVERED_BY.get(f) in by or f in ms.NO_PICTURE)
    page = f'''<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><title>minpocketui {ms_version()} components</title>
<meta name="viewport" content="width=device-width, initial-scale=1"><style>{CSS}</style></head><body>
<nav><h1>minpocketui {ms_version()}</h1><p>{len(stories)} stories, {covered}/{len(functions)} components,
{failed} with layout issues</p><input id="filter" placeholder="Filter" aria-label="Filter components">
{"".join(nav)}</nav>
<main><h1>Components</h1><p>Every public component of UI 2 with its stories: named examples rendered by
<code>mp-ui-stories</code> with the default theme at their real size, each checked for layout issues. Source:
<code>stories/</code>; the same reference is served to coding agents by <code>tools/mpui-mcp.py</code>.</p>
{"".join(body)}</main><script>{SCRIPT}</script></body></html>
'''
    with open(os.path.join(out, 'index.html'), 'w', encoding='utf-8') as f:
        f.write(page)
    if single:
        def inline(m):
            with open(os.path.join(out, 'img', m.group(1)), 'rb') as f:
                return 'src="data:image/png;base64,' + base64.b64encode(f.read()).decode() + '"'
        with open(os.path.join(out, 'gallery.html'), 'w', encoding='utf-8') as f:
            f.write(re.sub(r'src="img/([^"]+)"', inline, page))
    print(f'gallery: {os.path.join(out, "index.html")} ({len(stories)} stories, {covered}/{len(functions)} '
          f'components, {failed} with layout issues)')
    return 1 if failed else 0


def ms_version():
    m = re.search(r"version:\s*'([^']+)'", open(os.path.join(ms.ROOT, 'meson.build'), encoding='utf-8').read())
    return m.group(1) if m else ''


if __name__ == '__main__':
    sys.exit(main(sys.argv))
