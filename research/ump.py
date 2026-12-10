#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 plugin.video.youtube
"""Decode a SABR reply (UMP: a run of parts, each a type and a size in UMP's own varint, then the payload).

Prints each part's type and size and, for parts other than media, a generic protobuf decode (field number to
values, nested messages tried where bytes parse as one), then the media bytes per header id.

Usage: python research/ump.py reply.bin [...]
"""
import sys

PART_NAMES = {
    10: 'ONESIE_HEADER', 20: 'MEDIA_HEADER', 21: 'MEDIA', 22: 'MEDIA_END', 31: 'LIVE_METADATA',
    35: 'NEXT_REQUEST_POLICY', 37: 'USTREAMER_SELECTED_MEDIA_STREAM', 42: 'FORMAT_INITIALIZATION_METADATA',
    43: 'SABR_REDIRECT', 44: 'SABR_ERROR', 45: 'SABR_SEEK', 46: 'RELOAD_PLAYER_RESPONSE',
    47: 'PLAYBACK_START_POLICY', 52: 'REQUEST_CANCELLATION_POLICY', 57: 'SABR_CONTEXT_UPDATE',
    58: 'STREAM_PROTECTION_STATUS', 59: 'SABR_CONTEXT_SENDING_POLICY', 61: 'SNACKBAR_MESSAGE',
}
MEDIA, MEDIA_END = 21, 22


def ump_varint(data, pos):
    """UMP's varint: the first byte's leading one bits say how many bytes follow. Returns (value, next pos)."""
    first = data[pos]
    if first < 0x80:
        return first, pos + 1
    if first < 0xC0:
        return (first & 0x3F) + 64 * data[pos + 1], pos + 2
    if first < 0xE0:
        return (first & 0x1F) + 32 * (data[pos + 1] + 256 * data[pos + 2]), pos + 3
    if first < 0xF0:
        return (first & 0x0F) + 16 * int.from_bytes(data[pos + 1:pos + 4], 'little'), pos + 4
    return int.from_bytes(data[pos + 1:pos + 5], 'little'), pos + 5


def parts(data):
    """(part type, payload) for each part of a UMP stream."""
    pos = 0
    while pos < len(data):
        kind, pos = ump_varint(data, pos)
        size, pos = ump_varint(data, pos)
        yield kind, data[pos:pos + size]
        pos += size


def pb_varint(data, pos):
    value = shift = 0
    while True:
        byte = data[pos]
        pos += 1
        value |= (byte & 0x7F) << shift
        shift += 7
        if byte < 0x80:
            return value, pos


def _value(raw, depth):
    """A length-delimited field: a nested message if it parses as one, else text, else hex."""
    if depth < 4 and raw:
        inner = protobuf(raw, depth + 1)
        if inner is not None:
            return inner
    try:
        text = raw.decode('utf-8')
        return text if text.isprintable() else raw[:40].hex()
    except UnicodeDecodeError:
        return raw[:40].hex() + ('...' if len(raw) > 40 else '')


def protobuf(data, depth=0):
    """A generic protobuf decode: {field number: [values]}, or None when data isn't a message."""
    fields, pos = {}, 0
    try:
        while pos < len(data):
            key, pos = pb_varint(data, pos)
            number, wire = key >> 3, key & 7
            if number == 0:
                return None
            if wire == 0:
                value, pos = pb_varint(data, pos)
            elif wire == 2:
                size, pos = pb_varint(data, pos)
                value, pos = _value(data[pos:pos + size], depth), pos + size
            elif wire == 1:
                value, pos = int.from_bytes(data[pos:pos + 8], 'little'), pos + 8
            elif wire == 5:
                value, pos = int.from_bytes(data[pos:pos + 4], 'little'), pos + 4
            else:
                return None
            fields.setdefault(number, []).append(value)
    except IndexError:
        return None
    return fields if pos == len(data) else None


def describe(data):
    """Lines describing a UMP stream."""
    media = {}
    for kind, payload in parts(data):
        if kind == MEDIA:
            media[payload[0]] = media.get(payload[0], 0) + len(payload) - 1
        elif kind != MEDIA_END:
            yield '  %s %d %s' % (PART_NAMES.get(kind, kind), len(payload), str(protobuf(payload))[:600])
    yield '  media bytes by header id: %s' % media


def main(paths):
    for path in paths:
        with open(path, 'rb') as handle:
            data = handle.read()
        print('== %s: %d bytes' % (path, len(data)))
        for line in describe(data):
            print(line)


if __name__ == '__main__':
    main(sys.argv[1:])
