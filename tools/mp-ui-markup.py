#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-only
# Copyright (C) 2026 Maikel Dorta
"""UI 2 markup compiler (2.0.0-pre.16).

Reads the screens of a theme JSON document (format 1, docs/MARKUP.md) and writes the compiled `MPSCENE1` form that
mp_ui_markup_load() reads. The compiled form is the one MinPocket themes have always used: for every document this
compiler accepts, the output is byte-identical to the OS's own theme layout compiler, so installed themes keep working
without recompiling. On top of the OS compiler's checks it rejects missing tokens (asset names the theme does not
define) and unreachable focus (a focusable node no navigation path from the screen's initial focus reaches).

Usage: mp-ui-markup.py THEME.json OUTPUT.mpl     (exit status 2 and a message on stderr when rejected)
       mp-ui-markup.py --check THEME.json        (validate only)
"""
import argparse
import json
import re
import struct
import sys
import zlib
from pathlib import Path

ROLES = ('background panel text muted accent focus_bg focus_text selected border track recess disabled success warning '
         'danger title scrim stripe surface light shadow graph_line graph_trace input_bg').split()
KINDS = ('column row overlay panel text image icon collection button component spacer slider switch field progress '
         'setting carousel shelf preload').split()
# The 48 words of a node record, in order (docs/MARKUP.md, "Compiled form").
P = ('kind id parent bind text action back visible w_mode w h_mode h x y pad_l pad_r pad_t pad_b gap align_x align_y '
     'bg fg font radius columns rows fit flags up down left right always lines focus_w focus_h focus_fg focus_bg '
     'border border_width text_align empty fade_l fade_r fade_t fade_b opacity').split()
W = {name: i for i, name in enumerate(P)}
NONE = 0xffffffff
NAV_NONE = NONE - 1
DIRECTIONS = ('up', 'down', 'left', 'right')
COLLECTIONS = ('collection', 'carousel', 'shelf')
LEAVES = ('text', 'image', 'icon', 'spacer', 'switch', 'slider', 'field', 'progress', 'setting', 'component')
FOCUSABLE_BY_DEFAULT = ('collection', 'carousel', 'shelf', 'button', 'field', 'switch', 'slider')
NAME = '[A-Za-z][A-Za-z0-9_.-]{0,62}'
FIELDS = {
    'type', 'id', 'bind', 'text', 'on', 'visible', 'unless', 'width', 'height', 'x', 'y', 'padding', 'gap', 'align_x',
    'align_y', 'background', 'color', 'font', 'radius', 'columns', 'rows', 'fit', 'focus', 'wrap', 'position', 'clip',
    'edit', 'scroll', 'navigation', 'lines', 'focus_width', 'focus_height', 'focus_color', 'focus_background',
    'border', 'border_width', 'text_align', 'empty', 'fade_left', 'fade_right', 'fade_top', 'fade_bottom', 'opacity',
    'children', 'item_width', 'item_height', 'item_spacing', 'transition_ms', 'focus_percent', 'anchor',
    'border_when', 'mask', 'opacity_from', 'layer', 'overflow', 'anchor_y', 'background_opacity', 'border_position',
    'reserve_lines', 'fit_rows', 'icon_fit', 'motion'}
# flags word
F_FOCUSABLE, F_WRAP, F_ABSOLUTE, F_CLIP, F_EDIT, F_FOLLOW, F_UNLESS, F_ITEM = 1, 2, 4, 8, 16, 32, 64, 128
F_LAST_LINE, F_FOCUS_BORDER, F_CURVED, F_OPACITY_BIND, F_SENTENCE, F_LAYER, F_TEXT_CLIP = 256, 512, 1024, 2048, 4096, 8192, 16384
F_BOTTOM, F_BG_ALPHA, F_BORDER_OUTSIDE, F_RESERVE_LINES, F_FIT_ROWS = 32768, 65536, 131072, 262144, 524288
F_ICON_FIT = 1048576
F_MOTION = 2097152


class MarkupError(ValueError):
    pass


def fail(message):
    raise MarkupError(message)


class Compiler:
    def __init__(self, identity, assets=None):
        self.identity = identity
        self.assets = assets  # names the theme defines, or None to skip the asset check
        self.nodes = []
        self.screens = []
        self.pool = bytearray(b'\0')
        self.strings = {'': 0}
        self.ids = {}
        self.edges = []
        self.actions = []
        self.bindings = []
        self.expanded = 0

    # ---- values ----
    def string(self, s, limit=1023):
        if not isinstance(s, str) or '\0' in s or len(s.encode()) > limit:
            fail('Invalid or oversized text')
        if s not in self.strings:
            self.strings[s] = len(self.pool)
            self.pool.extend(s.encode() + b'\0')
        if len(self.pool) > 16384:
            fail('String pool exceeds 16 KiB')
        return self.strings[s]

    @staticmethod
    def integer(v, lo, hi):
        if type(v) is not int or not lo <= v <= hi:
            fail(f'Expected integer {lo}..{hi}: {v!r}')
        return v

    @staticmethod
    def color(v):
        if v is None:
            return NONE
        if v in ROLES:
            return ROLES.index(v)
        if isinstance(v, str) and re.fullmatch('#[0-9a-fA-F]{6}', v):
            return 0x1000000 | int(v[1:], 16)
        fail('Invalid color role')

    def dimension(self, v):
        if v == 'grow':
            return 1, 0
        if v == 'fit':
            return 2, 0
        if isinstance(v, str) and re.fullmatch(r'(?:100|[0-9]{1,2})(?:\.[0-9]{1,2})?%', v):
            n = round(float(v[:-1]) * 100)
            if n > 10000:
                fail('Percentage exceeds 100%')
            return 3, n
        return 0, self.integer(v, 0, 8192)

    # ---- nodes ----
    def node(self, m, parent, screen, depth=0, in_item=False, multiplier=1):
        if not isinstance(m, dict) or set(m) - FIELDS:
            unknown = sorted(set(m) - FIELDS) if isinstance(m, dict) else []
            fail('Unknown node fields' + (': ' + ', '.join(unknown) if unknown else ''))
        if depth >= 24 or len(self.nodes) >= 256:
            fail('Tree depth/node limit exceeded')
        kind = m.get('type')
        identity = m.get('id')
        if kind not in KINDS or not isinstance(identity, str) or not re.fullmatch(NAME, identity):
            fail('Invalid component type or identifier')
        if identity in self.ids:
            fail('Duplicate node identifier: ' + identity)
        if kind == 'carousel':
            if set(m) & {'font', 'gap', 'focus_width', 'focus_height', 'columns', 'rows'}:
                fail('Carousel uses item size, spacing and transition fields')
            iw = self.integer(m.get('item_width', 300), 1, 1920)
            ih = self.integer(m.get('item_height', 720), 1, 1440)
            spacing = self.integer(m.get('item_spacing', 231), 1, 1920)
            duration = self.integer(m.get('transition_ms', 250), 0, 1000)
            width = self.integer(m.get('width', 960), 1, 8192)
            height = self.integer(m.get('height', 720), 1, 8192)
            if (width + iw + spacing - 1) // spacing + 1 > 16:
                fail('Carousel exceeds 16 visible items')
            m = dict(m, width=width, height=height)
        elif kind == 'shelf':
            if set(m) & {'font', 'gap', 'radius', 'columns', 'rows', 'focus_width', 'focus_height'}:
                fail('Shelf uses item sizes, spacing, scale and transition fields')
            iw = self.integer(m.get('item_width', 224), 1, 1920)
            ih = self.integer(m.get('item_height', 160), 1, 1440)
            spacing = self.integer(m.get('item_spacing', 248), 1, 1920)
            duration = self.integer(m.get('transition_ms', 220), 0, 1000)
            scale = self.integer(m.get('focus_percent', 108), 100, 128)
        elif kind == 'column' and m.get('scroll') == 'focus-start':
            duration = self.integer(m.get('transition_ms', 220), 0, 1000)
        elif set(m) & {'item_width', 'item_height', 'item_spacing', 'transition_ms'}:
            fail('Carousel fields require carousel type')
        if kind == 'preload':
            self.integer(m.get('columns', 2), 1, 8)
            m = dict(m, columns=m.get('columns', 2))
            if in_item:
                fail('Preload cannot appear inside an item template')
        index = len(self.nodes)
        self.ids[identity] = (index, screen)
        n = [0] * 48
        n[W['parent']] = parent
        n[W['bg']] = n[W['focus_fg']] = n[W['focus_bg']] = n[W['border']] = NONE
        n[W['up']:W['right'] + 1] = [NONE] * 4
        n[W['fg']] = ROLES.index('text')
        n[W['font']] = 21
        n[W['columns']] = n[W['rows']] = 1
        n[W['lines']] = 2
        n[W['opacity']] = 255

        def setp(k, v):
            n[W[k]] = v

        setp('kind', KINDS.index(kind) + 1)
        setp('id', self.string(identity, 63))
        bind = m.get('bind', '')
        setp('bind', self.string(bind, 95))
        self.bindings.append(bind)
        setp('text', self.string(m.get('text', '')))
        on = m.get('on', {})
        if not isinstance(on, dict) or set(on) - {'accept', 'back'}:
            fail('Invalid actions')
        for key, prop in (('accept', 'action'), ('back', 'back')):
            action = on.get(key, '')
            setp(prop, self.string(action, 95))
            self.actions.append((screen, action, index))
        if 'visible' in m and 'unless' in m:
            fail('Use either visible or unless')
        visible = m.get('visible', m.get('unless', ''))
        setp('visible', self.string(visible, 95))
        self.bindings.append(visible)
        default_size = 'grow' if kind in ('row', 'column', 'overlay', 'panel', 'collection', 'component', 'shelf') else 'fit'
        for k in ('width', 'height'):
            mode, value = self.dimension(m.get(k, default_size))
            setp('w_mode' if k == 'width' else 'h_mode', mode)
            setp('w' if k == 'width' else 'h', value)
        for k in ('x', 'y'):
            setp(k, self.integer(m.get(k, 0), -8192, 8192) & NONE)
        padding = m.get('padding', 0)
        if type(padding) is int:
            padding = [padding] * 4
        if not isinstance(padding, list) or len(padding) != 4:
            fail('Padding is [left,right,top,bottom]')
        for k, v in zip(('pad_l', 'pad_r', 'pad_t', 'pad_b'), padding):
            setp(k, self.integer(v, 0, 512))
        for k, default, lo, hi in (('gap', 0, 0, 512), ('font', 21, 8, 112), ('radius', 0, 0, 128), ('columns', 1, 1, 8),
                                   ('rows', 1, 1, 12), ('lines', 2, 1, 12), ('focus_width', 0, 0, 8192),
                                   ('focus_height', 0, 0, 8192), ('border_width', 0, 0, 16), ('opacity', 255, 0, 255)):
            setp({'focus_width': 'focus_w', 'focus_height': 'focus_h'}.get(k, k), self.integer(m.get(k, default), lo, hi))
        if n[W['columns']] * n[W['rows']] > 64:
            fail('Collection exceeds 64 visible items')
        for k in ('align_x', 'align_y', 'text_align'):
            v = m.get(k, 'start')
            if v not in ('start', 'center', 'end'):
                fail('Invalid alignment')
            setp(k, ('start', 'center', 'end').index(v))
        for k, prop, default in (('background', 'bg', None), ('color', 'fg', 'text'), ('focus_color', 'focus_fg', None),
                                 ('focus_background', 'focus_bg', None), ('border', 'border', None)):
            setp(prop, self.color(m.get(k, default)))
        fit = m.get('fit', 'cover')
        if fit not in ('cover', 'contain', 'stretch', 'cover-pixels'):
            fail('Invalid image fit')
        setp('fit', ('cover', 'contain', 'stretch', 'cover-pixels').index(fit))
        setp('empty', self.string(m.get('empty', '')))
        for k, prop in (('fade_left', 'fade_l'), ('fade_right', 'fade_r'), ('fade_top', 'fade_t'), ('fade_bottom', 'fade_b')):
            setp(prop, self.integer(m.get(k, 0), 0, 100))
        flags = F_ITEM if in_item else 0
        for k, bit, default in (('focus', F_FOCUSABLE, kind in FOCUSABLE_BY_DEFAULT), ('wrap', F_WRAP, False),
                                ('clip', F_CLIP, True), ('edit', F_EDIT, False)):
            v = m.get(k, default)
            if type(v) is not bool:
                fail('Expected boolean ' + k)
            if v:
                flags |= bit
        if in_item and flags & F_FOCUSABLE:
            fail('Item templates inherit collection focus; set focus:false')
        if m.get('position', 'flow') not in ('flow', 'absolute'):
            fail('Invalid position')
        if m.get('position') == 'absolute':
            flags |= F_ABSOLUTE
        if m.get('scroll', 'page') not in ('page', 'follow', 'focus-start'):
            fail('Invalid scrolling')
        if m.get('scroll') in ('follow', 'focus-start'):
            flags |= F_FOLLOW
        if 'unless' in m:
            flags |= F_UNLESS
        anchor = m.get('anchor', 'start')
        if anchor not in ('start', 'last-line') or (anchor == 'last-line' and kind != 'text'):
            fail('Invalid text anchor')
        if anchor == 'last-line':
            flags |= F_LAST_LINE
        if m.get('border_when', 'always') not in ('always', 'focused'):
            fail('Invalid border visibility')
        if m.get('border_when') == 'focused':
            flags |= F_FOCUS_BORDER
        if m.get('mask', 'edges') not in ('edges', 'curved'):
            fail('Invalid image mask')
        if m.get('mask') == 'curved':
            if kind != 'image' or n[W['fade_l']] > 90 or n[W['fade_b']] > 40:
                fail('Invalid curved mask')
            flags |= F_CURVED
        if 'opacity_from' in m:
            if 'empty' in m:
                fail('Opacity binding and empty message share one optional field')
            flags |= F_OPACITY_BIND
            setp('empty', self.string(m['opacity_from'], 95))
            self.bindings.append(m['opacity_from'])
        if m.get('scroll') == 'focus-start' and kind != 'column':
            fail('Focus-start scrolling requires a column')
        if m.get('overflow', 'ellipsis') not in ('ellipsis', 'sentence', 'clip'):
            fail('Invalid text overflow')
        if m.get('overflow') == 'sentence':
            flags |= F_SENTENCE
        if m.get('overflow') == 'clip':
            flags |= F_TEXT_CLIP
        if 'layer' in m:
            if kind in COLLECTIONS or 'columns' in m:
                fail('Layers belong on containers or leaves')
            flags |= F_LAYER
            setp('columns', self.integer(m['layer'], 0, 30000))
        if m.get('anchor_y', 'top') not in ('top', 'bottom'):
            fail('Invalid vertical anchor')
        if m.get('anchor_y') == 'bottom':
            flags |= F_BOTTOM
        if 'background_opacity' in m:
            if kind in ('image', 'icon') or 'fit' in m:
                fail('Background opacity belongs on other components')
            flags |= F_BG_ALPHA
            setp('fit', self.integer(m['background_opacity'], 0, 255))
        if m.get('border_position', 'inside') not in ('inside', 'outside'):
            fail('Invalid border position')
        if m.get('border_position') == 'outside':
            flags |= F_BORDER_OUTSIDE
        # Fit-height text keeps the height of all `lines` lines, so an empty value does not move later siblings.
        if not isinstance(m.get('reserve_lines', False), bool):
            fail('Invalid reserved lines')
        if m.get('reserve_lines'):
            if kind != 'text' or m.get('height') != 'fit' or anchor == 'last-line':
                fail('Reserved lines need fit-height start-anchored text')
            flags |= F_RESERVE_LINES
        # A `fit_rows` collection is a vertically scrolling list of fixed-height rows: it shows as many rows as fit
        # in the height its layout gives it (at most `rows`).
        # `icon_fit` (2.0.0-pre.20): an icon id fills the node's box instead of drawing at its own size.
        if not isinstance(m.get('icon_fit', False), bool) or (m.get('icon_fit') and kind != 'icon'):
            fail('icon_fit belongs on icons, as true or false')
        if m.get('icon_fit'):
            flags |= F_ICON_FIT
        # `motion` (2.20.0): an image that keeps moving (a motion picture, mp_ui_picture_props.motion).
        if m.get('motion', 'none') not in ('none', 'loop') or (m.get('motion', 'none') != 'none' and kind != 'image'):
            fail('motion belongs on images, as "none" or "loop"')
        if m.get('motion') == 'loop':
            flags |= F_MOTION
        if not isinstance(m.get('fit_rows', False), bool):
            fail('Invalid fit_rows')
        if m.get('fit_rows'):
            kids = m.get('children', [])
            if (kind != 'collection' or len(kids) != 1 or not isinstance(kids[0], dict) or
                    type(kids[0].get('height')) is not int or kids[0]['height'] < 1):
                fail('fit_rows needs a collection with one fixed-height item template')
            flags |= F_FIT_ROWS
        setp('flags', flags)
        nav = m.get('navigation', {})
        if not isinstance(nav, dict) or set(nav) - set(DIRECTIONS):
            fail('Invalid navigation')
        for direction, target in nav.items():
            always = False
            if isinstance(target, dict):
                if set(target) - {'target', 'when', 'return'} or target.get('when', 'edge') not in ('edge', 'always') \
                        or not isinstance(target.get('return', False), bool):
                    fail('Invalid navigation edge')
                always = target.get('when') == 'always'
                # `return` (2.0.0-pre.20): back to the node focus came from, else the target
                if target.get('return'):
                    n[W['always']] |= 16 << DIRECTIONS.index(direction)
                target = target.get('target')
            if not isinstance(target, str):
                fail('Invalid focus target')
            self.edges.append((index, direction, target, screen))
            n[W['always']] |= (1 << DIRECTIONS.index(direction)) if always else 0
        children = m.get('children', [])
        if not isinstance(children, list):
            fail('Children must be an array')
        if kind in LEAVES and children:
            fail('Leaf components cannot contain children')
        if kind in COLLECTIONS and in_item:
            fail('Nested collections require separate bound sources')
        if kind == 'preload' and any(
                not isinstance(c, dict) or c.get('type') not in ('text', 'image') or type(c.get('width')) is not int or
                (type(c.get('height')) is not int and not (c.get('type') == 'text' and c.get('height') == 'fit'))
                for c in children):
            fail('Preload requires fixed-width text/image children; text height can fit content')
        if kind in COLLECTIONS + ('preload',) and not children:
            fail('Collections require an item template')
        if kind == 'carousel':
            n[W['focus_w']], n[W['focus_h']], n[W['gap']], n[W['font']] = iw, ih, spacing, duration
        if kind == 'shelf':
            n[W['columns']], n[W['rows']], n[W['gap']], n[W['font']], n[W['radius']] = iw, ih, spacing, duration, scale
        if kind == 'column' and m.get('scroll') == 'focus-start':
            n[W['font']] = duration
        self.nodes.append(n)
        grid = n[W['columns']] * n[W['rows']]
        self.expanded += multiplier * (1 + (2 + n[W['rows']] + grid if kind == 'collection' else
                                            16 if kind in ('carousel', 'shelf') else 0) +
                                       (1 if flags & F_BORDER_OUTSIDE else 0) +
                                       (1 if kind == 'column' and flags & F_FOLLOW else 0))
        if self.expanded > 2048:
            fail('Expanded Clay element budget exceeded')
        repeat = 16 if kind in ('carousel', 'shelf') else grid
        for child in children:
            self.node(child, index, screen, depth + 1, in_item or kind in COLLECTIONS + ('preload',),
                      multiplier * repeat if kind in COLLECTIONS else multiplier)
        return index

    # ---- documents ----
    def focusable(self, target, screen):
        return target in self.ids and self.ids[target][1] == screen and self.nodes[self.ids[target][0]][W['flags']] & F_FOCUSABLE

    def compile(self, m):
        if (not isinstance(m, dict) or set(m) - {'format', 'id', 'name', 'colors', 'metrics', 'recommended', 'screens',
                                                  'assets', 'resources'} or m.get('format') != 1):
            fail('Invalid theme document')
        self.integer(m.get('id'), 0, 15)
        screens = m.get('screens')
        if not isinstance(screens, dict) or not 1 <= len(screens) <= 32:
            fail('Expected 1..32 named screens')
        for number, (name, screen) in enumerate(screens.items()):
            if not re.fullmatch(NAME, name) or not isinstance(screen, dict) or set(screen) - {'focus', 'background', 'root'}:
                fail('Invalid screen')
            root = self.node(screen['root'], NONE, number)
            self.screens.append([self.string(name, 63), root, screen.get('focus', ''),
                                 self.color(screen.get('background', 'background')), 0, 0])
        for index, direction, target, screen in self.edges:
            if target == 'auto':
                value = NONE
            elif target == 'none':
                value = NAV_NONE
            elif self.focusable(target, screen):
                value = self.ids[target][0]
            else:
                fail('Unknown or non-focusable target: ' + target)
            self.nodes[index][W[direction]] = value
        for screen, action, _ in self.actions:
            if action.startswith('focus:'):
                if not self.focusable(action[6:], screen):
                    fail('Invalid focus action')
            elif action.startswith('screen:') and action[7:] not in screens:
                fail('Invalid screen action')
            elif action and not re.fullmatch('[A-Za-z$][A-Za-z0-9_.$:-]{0,94}', action):
                fail('Invalid semantic action')
        for number, s in enumerate(self.screens):
            if not self.focusable(s[2], number):
                fail('Screen needs a focusable initial node')
            s[2] = self.ids[s[2]][0]
        self.check_tokens()
        self.check_reachable()
        body = (b''.join(struct.pack('<6I', *s) for s in self.screens) +
                b''.join(struct.pack('<48I', *n) for n in self.nodes) + bytes(self.pool))
        data = struct.pack('<8s6I', b'MPSCENE1', 1, self.identity, len(self.screens), len(self.nodes), len(self.pool),
                           zlib.crc32(body)) + body
        if len(data) > 128 * 1024:
            fail('Theme screen data exceeds 128 KiB')
        return data

    # ---- UI 2 rejection rules ----
    def check_tokens(self):
        """Missing tokens: every asset:<name> binding names an asset the theme defines."""
        if self.assets is None:
            return
        for binding in self.bindings:
            if binding.startswith('asset:') and binding[6:] not in self.assets:
                fail('Missing token: asset ' + binding[6:] + ' is not in the theme\'s assets')

    def check_reachable(self):
        """Unreachable focus: every focusable node can be reached from its screen's initial focus. Edges are explicit
        navigation targets and focus: actions. A direction left auto may reach any focusable node of the screen (a
        spatial move cannot be decided offline), and so may a host action (the host can move focus itself, as the
        Settings workspace does)."""
        for number, s in enumerate(self.screens):
            nodes = [i for i, n in enumerate(self.nodes) if n[W['flags']] & F_FOCUSABLE and self.owner(i) == number]
            focus_actions = {}
            for screen, action, index in self.actions:
                if screen != number:
                    continue
                if action.startswith('focus:'):
                    focus_actions.setdefault(index, []).append(self.ids[action[6:]][0])
                elif action and not action.startswith('screen:') and action != 'back':
                    focus_actions.setdefault(index, []).extend(nodes)
            seen = {s[2]}
            todo = [s[2]]
            while todo:
                i = todo.pop()
                n = self.nodes[i]
                targets = list(focus_actions.get(i, []))
                for direction in DIRECTIONS:
                    t = n[W[direction]]
                    if t == NONE:
                        targets.extend(nodes)
                    elif t != NAV_NONE:
                        targets.append(t)
                for t in targets:
                    if t not in seen:
                        seen.add(t)
                        todo.append(t)
            for i in nodes:
                if i not in seen:
                    name = self.pool[self.nodes[i][W['id']]:].split(b'\0', 1)[0].decode()
                    fail('Unreachable focus: ' + name + ' cannot be reached from the screen\'s initial focus')

    def owner(self, index):
        for identity, (i, screen) in self.ids.items():
            if i == index:
                return screen
        return -1


def compile_document(document, check_assets=True):
    assets = document.get('assets') if isinstance(document, dict) else None
    names = set(assets) if check_assets and isinstance(assets, dict) else (set() if check_assets else None)
    return Compiler(document['id'] if isinstance(document, dict) else None, names).compile(document)


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    p.add_argument('--check', action='store_true', help='validate only')
    p.add_argument('source', type=Path)
    p.add_argument('output', type=Path, nargs='?')
    a = p.parse_args(argv)
    try:
        document = json.loads(a.source.read_text())
        data = compile_document(document)
    except (MarkupError, KeyError, TypeError, OSError, json.JSONDecodeError) as e:
        print(f'{a.source}: {e}', file=sys.stderr)
        return 2
    if not a.check:
        if a.output is None:
            p.error('an output path is required without --check')
        a.output.parent.mkdir(parents=True, exist_ok=True)
        a.output.write_bytes(data)
    return 0


if __name__ == '__main__':
    sys.exit(main())
