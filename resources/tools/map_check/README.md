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

## Tests

`python -m unittest test_check_maps` in this folder.
