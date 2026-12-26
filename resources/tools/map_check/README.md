# Map checker

Checks that skirmish maps are on the 4x grid: width and height must both be a multiple of 4.
Needs Python 3, nothing else.

## Use

1. Copy `check_maps.py` into the folder that holds your map `.ini` files.
2. Open a terminal in that folder and run `python check_maps.py`.
   (To look first without moving anything: `python check_maps.py --dry-run`.)

Every map in the folder is checked (sub folders and other files are ignored). A map fails when:

- the width or height is not a multiple of 4,
- Width/Height in the file do not match the real `[MAP]` rows,
- the file cannot be read as a map.

Failed maps are moved to the sub folder `work`, together with `work/README.md`, which lists each
map and what is wrong, for example "width 62, needs 64 (add 2 column(s))". Maps that pass stay where they are.
If a file with the same name is already in `work`, the script stops and moves nothing.
If `work/README.md` already exists, the new list is written to `README_2.md` (and so on).

You can also give a folder: `python check_maps.py C:\maps`.

## Padding (`--pad`)

Instead of moving maps, `--pad` makes them fit the grid: it adds columns at the right and rows at the bottom
by copying the last column and the last row (the corner cell copies the last cell), up to the next multiple of 4.

- `python check_maps.py --pad` only reports (dry run): which maps would change, and which would grow by how much.
- `python check_maps.py --pad --write --out padded` writes the changed maps into the new folder `padded`.
  The folder must not exist yet (or be empty), and it can never be the maps folder or a `skirmish` folder.
  The original maps are never touched. Maps that are already on the grid are not written.

What else depends on the size of a map: `Width` and `Height` are updated. `StartCell`, `Bloom` and `Field` hold cell
numbers, counted as `row * (Width + 2) + column` (the map has a border of 1 cell). A new width changes that
count, so these numbers are renumbered and every start cell, bloom and field stays at the same place on the map
(`-1` in `Bloom`/`Field`, "random", stays `-1`). Maps have no other sections or keys with positions
(no structures or units); anything unknown is left as is and reported as a note.

The report marks `CHECK:` when a start cell, bloom or field sits on the last row or column (its copy would
end up next to it), and notes when spice sits on the copied edge. A map whose `Width`/`Height` do not match its rows is skipped.

## Tests

`python -m unittest test_check_maps` in this folder.
