#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 inputstream.sabr
"""Parse a TV player script with esprima-python and look for its n transform: time the parse, resolve
string-table lookups (var T="...".split(";"); T[3]), list calls that pass the string "n", and list
n-transform shaped functions (one parameter, an array literal of 30+ elements mixing nested functions with
other values). Writes nothing.

Needs esprima-python (pip download esprima, unpacked; BSD licence) and a saved player script, e.g.
https://www.youtube.com/s/player/<id>/tv-player-ias.vflset/tv-player-ias.js (the id is on https://www.youtube.com/tv).

Usage: python research/player_n_search.py ESPRIMA_SOURCE_DIR PLAYER_SCRIPT
"""
import sys
import time

FUNCTIONS = ('FunctionExpression', 'FunctionDeclaration')


def children(node):
    for key, value in vars(node).items():
        if key in ('range', 'loc', 'type'):
            continue
        if isinstance(value, list):
            yield from (v for v in value if hasattr(v, 'type'))
        elif hasattr(value, 'type'):
            yield value


def walk(root):
    """(node, parent) for every node under root."""
    stack = [(root, None)]
    while stack:
        node, parent = stack.pop()
        yield node, parent
        stack.extend((child, node) for child in children(node))


def string_tables(nodes):
    """{name: strings} for each var name = "...".split(separator)."""
    tables = {}
    for node, _ in nodes:
        if node.type != 'VariableDeclarator' or node.init is None or node.init.type != 'CallExpression':
            continue
        callee, args = node.init.callee, node.init.arguments
        if (callee.type == 'MemberExpression' and not callee.computed and callee.property.name == 'split'
                and callee.object.type == 'Literal' and isinstance(callee.object.value, str)
                and args and args[0].type == 'Literal'):
            separator, text = args[0].value, callee.object.value
            tables[node.id.name] = text.split(separator) if separator else list(text)
    return tables


def resolved(node, tables):
    """A string literal's value or a string-table lookup's string, else None."""
    if node.type == 'Literal' and isinstance(node.value, str):
        return node.value
    if (node.type == 'MemberExpression' and node.computed and node.object.type == 'Identifier'
            and node.object.name in tables and node.property.type == 'Literal'
            and isinstance(node.property.value, (int, float))):
        values, index = tables[node.object.name], int(node.property.value)
        return values[index] if 0 <= index < len(values) else None
    return None


def n_calls(nodes, tables):
    """Calls that pass the string "n" as an argument."""
    return [parent for node, parent in nodes if parent is not None and parent.type == 'CallExpression'
            and node.type in ('Literal', 'MemberExpression') and resolved(node, tables) == 'n']


def n_shaped(nodes):
    """(function, array) for one-parameter functions holding a 30+ element array that mixes functions in."""
    found = []
    for node, _ in nodes:
        if node.type not in FUNCTIONS or len(node.params) != 1:
            continue
        for inner, _ in walk(node.body):
            if inner.type == 'ArrayExpression' and len(inner.elements) >= 30:
                elements = [e for e in inner.elements if e is not None]
                if sum(1 for e in elements if e.type in FUNCTIONS) >= 3 and len({e.type for e in elements}) >= 3:
                    found.append((node, inner))
                    break
    return found


def main(esprima_dir, script_path):
    sys.path.insert(0, esprima_dir)
    import esprima
    with open(script_path, encoding='utf-8') as handle:
        code = handle.read()
    started = time.time()
    tree = esprima.parseScript(code, {'range': True})
    print('parsed %d KB in %.1fs' % (len(code) // 1024, time.time() - started))
    nodes = list(walk(tree))
    tables = string_tables(nodes)
    print('%d nodes; string tables %s' % (len(nodes), {k: len(v) for k, v in tables.items() if len(v) > 20}))
    for call in n_calls(nodes, tables):
        start, end = call.range
        print('  "n" passed @%d: %s' % (start, code[start:min(end, start + 160)]))
    for function, array in n_shaped(nodes):
        start, end = function.range
        print('  n-shaped @%d, %d chars, array of %d: %s' % (start, end - start, len(array.elements),
                                                            code[start:start + 120]))


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
