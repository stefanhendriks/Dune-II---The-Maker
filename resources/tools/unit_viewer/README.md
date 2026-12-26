# unit_viewer

Shows each unit on a terrain tile, in house colours, drawn like the game draws it: shadow, then body, then turret.
It is read only and not part of the release package.

## Start it

Needs Python 3 with tkinter and Pillow (`pip install pillow`).

    python unit_viewer.py
    python unit_viewer.py --art path/to/my_pngs

Units come from `resources/bin/ini/units.ini.org`, colours from `resources/bin/ini/houses.ini.org`, sprites from
`resources/bin/data/sdl_data.dat`. Pick a unit on the left, then the house, terrain, facing (sheet column), frame
(sheet row) and zoom. A facing or frame the sheet does not have shows the first one.

## Your own graphics

`--art` takes a folder of PNGs, read at start. The file name says what the sheet is:

| File | What happens |
| --- | --- |
| `UNIT_QUAD.png` | replaces that sheet of the game (also `_SHADOW` sheets and `UNIT_TANKTOP.png`) |
| `UNIT_TANKBASE@40x40.png` | same, with another frame size |
| `MYUNIT.png` | a name no unit uses: added to the list as a new unit |
| `MYUNIT_SHADOW.png`, `MYUNIT_TOP.png` | shadow and turret of that new unit |

A sheet has 8 facings as columns and animation frames as rows, like the game's sheets (for example
`UNIT_CIVILIAN`: 256x128, 32x32 frames). A new unit has square frames, an eighth of the sheet width, unless the
name ends in `@WIDTHxHEIGHT`. A new unit's shadow has no offset.

House colours need an indexed (palette) PNG: indices 144 to 150 are recoloured, index 223 is transparent.
Shadow sheets are the exception: as in the game, they need real PNG transparency, index 223 alone is not enough.

## Test it

    python -m unittest test_unit_viewer

By hand:

1. Select ORNITHOPTER: the shadow lies below and a little right of it.
2. Change House: the coloured parts change. Change Terrain: the ground changes.
3. Select SIEGETANK: base and turret are both drawn.
4. Start with `--art` and a folder holding a copy of a unit sheet named `MYUNIT.png`: MYUNIT is last in the list.
