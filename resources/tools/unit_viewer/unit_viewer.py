#!/usr/bin/env python3
"""Shows the game's units on terrain, in house colours, drawn the way the game draws them.

Read only. Needs Pillow. See README.md.
"""
import argparse
import configparser
import io
import os
import re
import sys
from dataclasses import dataclass

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
RESOURCES = os.path.dirname(os.path.dirname(HERE))
sys.path.append(os.path.join(RESOURCES, "tools", "datapack"))
from readerpack_extract_data_from_pack_v2 import ReaderPack  # noqa: E402

# same values as the game
TILE = 32
HOUSE_PALETTE_START = 144    # HouseColorPaletteStart
TRANSPARENT_INDEX = 223      # TransparentColorIndex
SHADOW_ALPHA = 160           # ShadowTrans

FACINGS = 8
VIEW_TILES = 5
TERRAINS = ("SAND", "ROCK", "SPICE", "HILL", "SPICEHILL", "MOUNTAIN")


@dataclass
class Unit:
    name: str
    width: int
    height: int
    bitmap: str
    top: str = ""
    shadow: str = ""
    shadow_x: int = 0
    shadow_y: int = 0
    house_colors: bool = True
    airborne: bool = False


def read_ini(path):
    ini = configparser.ConfigParser(inline_comment_prefixes=(";",), strict=False, interpolation=None)
    with open(path, encoding="utf-8", errors="replace") as handle:
        ini.read_file(handle)
    return ini


def load_houses(path):
    """House name -> the seven team colours."""
    ini = read_ini(path)
    return {
        name: [tuple(int(v) for v in ini[name][f"TEAMCOLOR_{i}"].split(",")) for i in range(7)]
        for name in ini.sections() if "TEAMCOLOR_0" in ini[name]
    }


def load_units(path):
    ini = read_ini(path)
    units = {}
    for name in ini.sections():
        section = ini[name]
        if "Bitmap" not in section:
            continue
        units[name] = Unit(
            name, section.getint("Width"), section.getint("Height"), section["Bitmap"].upper(),
            section.get("Top", "").upper(), section.get("Shadow", "").upper(),
            section.getint("ShadowOffsetX", 0), section.getint("ShadowOffsetY", 0),
            section.getboolean("HouseColors", True), section.getboolean("IsAirborn", False))
    return units


def read_art(folder):
    """PNGs in the folder: sheet name -> (path, frame size or None). A name can end in @WIDTHxHEIGHT."""
    art = {}
    for file_name in sorted(os.listdir(folder)):
        match = re.fullmatch(r"(.+?)(?:@(\d+)x(\d+))?\.png", file_name, re.IGNORECASE)
        if match:
            size = (int(match[2]), int(match[3])) if match[2] else None
            art[match[1].upper()] = (os.path.join(folder, file_name), size)
    return art


def add_art(units, art):
    """Apply own graphics to the unit list: change frame sizes, add sheets no unit uses as new units."""
    used = set()
    for unit in units.values():
        used.update((unit.bitmap, unit.top, unit.shadow))
        if unit.bitmap in art and art[unit.bitmap][1]:
            unit.width, unit.height = art[unit.bitmap][1]
    for name, (path, size) in art.items():
        base = re.sub(r"_(SHADOW|TOP)$", "", name)
        if name in used or (base != name and (base in art or "UNIT_" + base in used)):
            continue
        if not size:
            with Image.open(path) as image:
                size = (image.width // FACINGS,) * 2
        units[name] = Unit(name, size[0], size[1], name,
                           name + "_TOP" if name + "_TOP" in art else "",
                           name + "_SHADOW" if name + "_SHADOW" in art else "")


def to_rgba(image, colors=None):
    """A unit sheet as the game shows it. colors: house colours, None keeps the sheet's own.
    Only indexed images can be recoloured."""
    if image.mode != "P":
        return image.convert("RGBA")
    if colors:
        image = image.copy()
        palette = image.getpalette()
        palette += [0] * (768 - len(palette))
        for i, color in enumerate(colors):
            start = (HOUSE_PALETTE_START + i) * 3
            palette[start:start + 3] = color
        image.putpalette(palette)
    rgba = image.convert("RGBA")
    keyed = image.point([0 if i == TRANSPARENT_INDEX else 255 for i in range(256)], "L")
    rgba.putalpha(Image.composite(rgba.getchannel("A"), keyed, keyed))
    return rgba


def to_shadow(image):
    rgba = image.convert("RGBA")
    rgba.putalpha(rgba.getchannel("A").point(lambda a: a * SHADOW_ALPHA // 255))
    return rgba


def cut_frame(sheet, unit, facing, frame):
    """One frame: columns are facings, rows are animation frames. Out of range falls back to 0."""
    x = facing * unit.width if (facing + 1) * unit.width <= sheet.width else 0
    y = frame * unit.height if (frame + 1) * unit.height <= sheet.height else 0
    return sheet.crop((x, y, x + unit.width, y + unit.height))


def compose(unit, tile, body, top, shadow, facing, frame):
    """The unit on the middle cell of a square of terrain. Shadow first, then body, then turret."""
    view = Image.new("RGBA", (TILE * VIEW_TILES,) * 2)
    for y in range(VIEW_TILES):
        for x in range(VIEW_TILES):
            view.paste(tile, (x * TILE, y * TILE))
    middle = TILE * (VIEW_TILES // 2)
    # truncate towards zero, like the integer division in cUnit::draw_x
    ux = middle + int((TILE - unit.width) / 2)
    uy = middle + int((TILE - unit.height) / 2)

    def draw(sheet, x, y):
        layer = Image.new("RGBA", view.size)
        layer.paste(cut_frame(sheet, unit, facing, frame), (x, y))
        view.alpha_composite(layer)

    if shadow:
        draw(shadow, ux + unit.shadow_x, uy + unit.shadow_y)
    draw(body, ux, uy)
    if top:
        draw(top, ux, uy)
    return view


class Sheets:
    """Sheets from the art folder first, then from the game's data file."""

    def __init__(self, pack_path, art):
        self.pack = ReaderPack(pack_path)
        self.art = art

    def get(self, name):
        if not name:
            return None
        if name in self.art:
            with Image.open(self.art[name][0]) as image:
                image.load()
                return image
        index = self.pack.get_index_from_name(name)
        return Image.open(io.BytesIO(self.pack.get_data(index))) if index >= 0 else None


def render(unit, sheets, colors, terrain, facing, frame):
    """The composed view, and the notes to show with it."""
    notes = []
    colors = colors if unit.house_colors else None
    body, top, shadow = (sheets.get(n) for n in (unit.bitmap, unit.top, unit.shadow))
    if body is None:
        return None, [f"sheet {unit.bitmap} not found"]
    for name, image in ((unit.bitmap, body), (unit.top, top)):
        if image and image.mode != "P":
            notes.append(f"{name} is not indexed: no house colours, and the game needs indexed sheets")
    for name in (unit.bitmap, unit.top, unit.shadow):
        if name in sheets.art:
            notes.append(f"{name}: own graphics")
    if unit.name == "SANDWORM":
        notes.append("the game does not draw the sandworm from this sheet")
    if unit.airborne:
        notes.append(f"flying unit, shadow offset {unit.shadow_x},{unit.shadow_y}")
    if not unit.shadow:
        notes.append("no shadow")
    tile = sheets.get("TERRAIN_" + terrain).convert("RGBA").crop((0, 0, TILE, TILE))
    view = compose(unit, tile, to_rgba(body, colors), top and to_rgba(top, colors),
                   shadow and to_shadow(shadow), facing, frame)
    return view, notes


def run_window(units, houses, sheets):
    import tkinter as tk
    from tkinter import ttk

    from PIL import ImageTk

    root = tk.Tk()
    root.title("D2TM unit viewer")

    names = tk.Listbox(root, height=24, width=26, exportselection=False)
    names.insert("end", *units)
    names.selection_set(0)
    names.pack(side="left", fill="y")
    side = ttk.Frame(root, padding=8)
    side.pack(side="left", fill="both", expand=True)

    def choice(label, variable, values):
        row = ttk.Frame(side)
        row.pack(fill="x")
        ttk.Label(row, text=label, width=8).pack(side="left")
        box = ttk.Combobox(row, textvariable=variable, values=values, state="readonly", width=16)
        box.pack(side="left")
        box.bind("<<ComboboxSelected>>", lambda _: show())

    house = tk.StringVar(value="ATREIDES" if "ATREIDES" in houses else next(iter(houses)))
    terrain = tk.StringVar(value=TERRAINS[0])
    facing = tk.StringVar(value="0")
    frame = tk.StringVar(value="0")
    zoom = tk.StringVar(value="4")
    choice("House", house, list(houses))
    choice("Terrain", terrain, TERRAINS)
    choice("Facing", facing, list(range(FACINGS)))
    choice("Frame", frame, list(range(8)))
    choice("Zoom", zoom, list(range(1, 7)))
    picture = ttk.Label(side)
    picture.pack(pady=8)
    status = ttk.Label(side, wraplength=640, justify="left")
    status.pack(anchor="w")

    def show():
        selection = names.curselection()
        if not selection:
            return
        unit = units[names.get(selection[0])]
        view, notes = render(unit, sheets, houses[house.get()], terrain.get(), int(facing.get()), int(frame.get()))
        if view:
            size = view.width * int(zoom.get())
            picture.image = ImageTk.PhotoImage(view.resize((size, size), Image.NEAREST))
        else:
            picture.image = ""
        picture.configure(image=picture.image)
        status.configure(text="\n".join([f"{unit.bitmap} {unit.width}x{unit.height}"] + notes))

    names.bind("<<ListboxSelect>>", lambda _: show())
    show()
    root.mainloop()


def main():
    parser = argparse.ArgumentParser(description="View the game's units on terrain in house colours.")
    parser.add_argument("--art", help="folder with your own PNG sheets")
    args = parser.parse_args()

    units = load_units(os.path.join(RESOURCES, "bin", "ini", "units.ini.org"))
    houses = load_houses(os.path.join(RESOURCES, "bin", "ini", "houses.ini.org"))
    art = read_art(args.art) if args.art else {}
    add_art(units, art)
    run_window(units, houses, Sheets(os.path.join(RESOURCES, "bin", "data", "sdl_data.dat"), art))


if __name__ == "__main__":
    main()
