#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-only
# Copyright (C) 2026 Maikel Dorta
"""Checks tools/mp-ui-markup.py: the fixture compiles to a valid MPSCENE1 document, and each rejection rule fires
(unknown props, missing tokens, unreachable focus) while the accepted forms of the same documents still compile."""
import copy
import importlib.util
import json
import struct
import sys
import zlib
from pathlib import Path

root = Path(__file__).resolve().parent.parent
spec = importlib.util.spec_from_file_location('markup', root / 'tools' / 'mp-ui-markup.py')
markup = importlib.util.module_from_spec(spec)
spec.loader.exec_module(markup)
fixture = json.loads((root / 'tests' / 'markup' / 'fixture.json').read_text())
failures = []


def expect(name, condition):
    if not condition:
        failures.append(name)


def rejected(document, fragment):
    try:
        markup.compile_document(document)
    except markup.MarkupError as e:
        return fragment in str(e)
    return False


def node(document, screen, identity):
    stack = [document['screens'][screen]['root']]
    while stack:
        n = stack.pop()
        if n.get('id') == identity:
            return n
        stack.extend(n.get('children', []))
    raise KeyError(identity)


# The fixture: header, counts and checksum.
data = markup.compile_document(fixture)
magic, version, identity, screens, nodes, pool, crc = struct.unpack_from('<8s6I', data)
expect('magic', magic == b'MPSCENE1' and version == 1 and identity == 9)
expect('counts', screens == 4 and len(data) == 32 + screens * 24 + nodes * 192 + pool)
expect('checksum', zlib.crc32(data[32:]) == crc)

# Unknown props and types.
d = copy.deepcopy(fixture)
node(d, 'home', 'title')['colour'] = 'title'
expect('unknown prop', rejected(d, 'Unknown node fields: colour'))
d = copy.deepcopy(fixture)
node(d, 'home', 'title')['type'] = 'label'
expect('unknown type', rejected(d, 'Invalid component type'))

# Missing tokens: colour roles, assets, focus and screen targets.
d = copy.deepcopy(fixture)
node(d, 'home', 'title')['color'] = 'headline'
expect('missing colour role', rejected(d, 'Invalid color role'))
d = copy.deepcopy(fixture)
node(d, 'home', 'brand')['bind'] = 'asset:wordmark'
expect('missing asset', rejected(d, 'Missing token: asset wordmark'))
d = copy.deepcopy(fixture)
node(d, 'home', 'rail')['on'] = {'accept': 'screen:settings'}
expect('missing screen', rejected(d, 'Invalid screen action'))
d = copy.deepcopy(fixture)
node(d, 'home', 'games')['navigation']['left'] = 'drawer'
expect('missing focus target', rejected(d, 'Unknown or non-focusable target: drawer'))

# icon_fit (2.0.0-pre.20): a flag on icons only.
d = copy.deepcopy(fixture)
node(d, 'home', 'title')['icon_fit'] = True
expect('icon_fit on text', rejected(d, 'icon_fit belongs on icons'))
d = copy.deepcopy(fixture)
node(d, 'home', 'brand')['type'] = 'icon'
node(d, 'home', 'brand')['icon_fit'] = True
expect('icon_fit on icon', not rejected(d, 'icon_fit'))

# motion (2.20.0): "loop" on images only.
d = copy.deepcopy(fixture)
node(d, 'home', 'title')['motion'] = 'loop'
expect('motion on text', rejected(d, 'motion belongs on images'))
d = copy.deepcopy(fixture)
node(d, 'home', 'brand')['motion'] = 'spin'
expect('unknown motion', rejected(d, 'motion belongs on images'))
d = copy.deepcopy(fixture)
node(d, 'home', 'brand')['motion'] = 'loop'
expect('motion on image', not rejected(d, 'motion'))

# Unreachable focus: the rail is reached only by the shelf's explicit Left. Without it (and with every other way
# shut), it cannot be reached; a host action on the shelf, or an auto direction, may reach it again.
d = copy.deepcopy(fixture)
games, consoles = node(d, 'home', 'games'), node(d, 'home', 'consoles')
games['navigation'] = {'left': 'none', 'right': 'none', 'up': 'none', 'down': 'consoles'}
games['on'] = {}
consoles['navigation'] = {'left': 'none', 'right': 'none', 'up': 'games', 'down': 'none'}
expect('unreachable focus', rejected(d, 'Unreachable focus: rail'))
d2 = copy.deepcopy(d)
node(d2, 'home', 'games')['on'] = {'accept': 'item.action'}
expect('host action reaches', not rejected(d2, 'Unreachable'))
d2 = copy.deepcopy(d)
del node(d2, 'home', 'consoles')['navigation']['down']
expect('auto reaches', not rejected(d2, 'Unreachable'))

# The command line: status 2 and a message for a rejected document.
bad = Path(sys.argv[1]) if len(sys.argv) > 1 else None
if bad:
    d = copy.deepcopy(fixture)
    node(d, 'home', 'title')['colour'] = 'title'
    bad.write_text(json.dumps(d))
    expect('cli status', markup.main(['--check', str(bad)]) == 2)
    bad.write_text(json.dumps(fixture))
    expect('cli check', markup.main(['--check', str(bad)]) == 0)

if failures:
    print('failed: ' + ', '.join(failures))
    sys.exit(1)
print('ok')
