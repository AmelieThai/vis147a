#!/usr/bin/env python3
"""Décode uniquement un journal local FRAME_BEGIN/END; aucun accès série."""
import argparse
import base64
import re
import struct
import zlib
from pathlib import Path


def png_rgb(width, height, pixels):
    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))

    rows = b''.join(b'\x00' + pixels[y * width * 3:(y + 1) * width * 3] for y in range(height))
    return (b'\x89PNG\r\n\x1a\n' +
            chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 2, 0, 0, 0)) +
            chunk(b'IDAT', zlib.compress(rows, 9)) + chunk(b'IEND', b''))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('log', type=Path)
    parser.add_argument('output_dir', type=Path)
    args = parser.parse_args()
    lines = args.log.read_text(errors='replace').splitlines()
    begin = re.compile(r'^FRAME_BEGIN (BE|LE) width=(\d+) height=(\d+) bytes=(\d+) base64=(\d+) .*captured_us=(\d+)$')
    completed = {}
    for index, line in enumerate(lines):
        match = begin.fullmatch(line.strip())
        if not match:
            continue
        name, width, height, expected_bytes, expected_chars, captured = match.groups()
        width, height, expected_bytes, expected_chars = map(int, (width, height, expected_bytes, expected_chars))
        payload = []
        for encoded_line in lines[index + 1:]:
            encoded_line = encoded_line.strip()
            if encoded_line == f'FRAME_END {name}':
                break
            if not re.fullmatch(r'[A-Za-z0-9+/]{64}', encoded_line):
                raise ValueError(f'{name}: ligne base64 invalide ou journal intercalé')
            payload.append(encoded_line)
        else:
            raise ValueError(f'{name}: FRAME_END manquant')
        encoded = ''.join(payload)
        if len(encoded) != expected_chars:
            raise ValueError(f'{name}: {len(encoded)} caractères, attendu {expected_chars}')
        pixels = base64.b64decode(encoded, validate=True)
        if len(pixels) != expected_bytes or expected_bytes != width * height * 3:
            raise ValueError(f'{name}: longueur RGB invalide')
        completed[name] = (captured, width, height, pixels)
    if set(completed) != {'BE', 'LE'}:
        raise ValueError('Les deux blocs complets BE et LE sont requis')
    if completed['BE'][0] != completed['LE'][0]:
        raise ValueError('BE et LE ne correspondent pas à la même capture')
    args.output_dir.mkdir(parents=True, exist_ok=True)
    for name, (captured, width, height, pixels) in completed.items():
        output = args.output_dir / f'camera-{name}.png'
        output.write_bytes(png_rgb(width, height, pixels))
        print(f'{name}: {width}x{height} RGB888, capture {captured} µs → {output.resolve()}')


if __name__ == '__main__':
    main()
