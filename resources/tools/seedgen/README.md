# seedgen

The Dune II map generator (reverse engineered, in C): turns a seed into a map, one character per cell.
`tests/seedgen` checks it against the golden files in `expected/` and `expected_large/`.

| Character | Terrain     |
|-----------|-------------|
| `.`       | sand        |
| `:`       | dunes       |
| `@`       | rock        |
| `*`       | mountains   |
| `-`       | spice       |
| `+`       | thick spice |

## Build seed2map

- Windows, in an MSYS2 MINGW64 shell: `mingw32-make` (builds `seed2map.exe`)
- macOS / Linux: `make`

Run it with `seed2map <seed> <file>`: it prints the map and writes the same text to `<file>`.

## PNG previews

`seed_to_png.py` runs `seed2map` per seed and writes a PNG of 5x5 pixels per cell (320x320 for a
64x64 map) to `seed_<seed>.png`. It needs only Python 3, no extra packages. Build `seed2map` first.

```sh
python seed_to_png.py 353                # one seed, to png/seed_353.png
python seed_to_png.py 1 500 -o seeds     # seeds 1 to 500, to seeds/
```

On Windows run it from any shell with Python (Git Bash, PowerShell or MSYS2); on macOS use `python3`.
Use `--seed2map <path>` when the program is somewhere else.
