#!/usr/bin/env python3
"""Writes a PNG preview of the Dune II map for one seed or a range of seeds.

Runs seed2map (build it with `make` in this folder) per seed and draws its text output,
one character per cell, as 5x5 pixels per cell. Needs only the Python standard library.

Usage:
    python seed_to_png.py <seed> [<last-seed>] [-o <output-folder>] [--seed2map <path>]

Examples:
    python seed_to_png.py 353              -> png/seed_353.png
    python seed_to_png.py 1 500 -o seeds   -> seeds/seed_1.png .. seeds/seed_500.png
"""
import argparse
import os
import struct
import subprocess
import sys
import zlib

CELL_SIZE = 5

# characters written by printMap (mapio.c)
COLOURS = {
    '.': (216, 172, 104),  # sand
    ':': (184, 136, 72),   # dunes
    '@': (112, 96, 80),    # rock
    '*': (64, 52, 44),     # mountains
    '-': (224, 112, 32),   # spice
    '+': (168, 56, 16),    # thick spice
}


def default_seed2map():
    name = 'seed2map.exe' if os.name == 'nt' else 'seed2map'
    return os.path.join(os.path.dirname(os.path.abspath(__file__)), name)


def generate_map(seed2map, seed):
    # seed2map prints the map and also writes it to the file named by its second argument
    result = subprocess.run([seed2map, str(seed), os.devnull], capture_output=True, text=True)
    rows = [line for line in result.stdout.splitlines() if line]
    if result.returncode != 0 or not rows or any(cell not in COLOURS for row in rows for cell in row):
        sys.exit(f'seed2map failed for seed {seed} (exit code {result.returncode}):\n{result.stdout}{result.stderr}')
    return rows


def png_chunk(kind, data):
    return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data) & 0xffffffff)


def write_png(path, rows):
    width = len(rows[0]) * CELL_SIZE
    height = len(rows) * CELL_SIZE
    raw = bytearray()
    for row in rows:
        line = bytearray(b'\x00')  # filter type: none
        for cell in row:
            line += bytes(COLOURS[cell]) * CELL_SIZE
        raw += line * CELL_SIZE
    header = struct.pack('>IIBBBBB', width, height, 8, 2, 0, 0, 0)  # 8 bit RGB
    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n')
        f.write(png_chunk(b'IHDR', header))
        f.write(png_chunk(b'IDAT', zlib.compress(bytes(raw), 9)))
        f.write(png_chunk(b'IEND', b''))


def main():
    parser = argparse.ArgumentParser(description='Write PNG previews of Dune II seed maps.')
    parser.add_argument('first', type=int, help='seed, or first seed of the range')
    parser.add_argument('last', type=int, nargs='?', help='last seed of the range (inclusive)')
    parser.add_argument('-o', '--output', default='png', help='output folder (default: png)')
    parser.add_argument('--seed2map', default=default_seed2map(), help='path to the seed2map program')
    args = parser.parse_args()

    if not os.path.isfile(args.seed2map):
        sys.exit(f'{args.seed2map} not found: run make in {os.path.dirname(default_seed2map())} first')
    last = args.first if args.last is None else args.last
    if last < args.first:
        parser.error('last seed is lower than the first seed')
    os.makedirs(args.output, exist_ok=True)

    for seed in range(args.first, last + 1):
        path = os.path.join(args.output, f'seed_{seed}.png')
        write_png(path, generate_map(args.seed2map, seed))
        print(path)


if __name__ == '__main__':
    main()
