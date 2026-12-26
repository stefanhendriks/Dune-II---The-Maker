"""Run with: python -m unittest test_unit_viewer (in this folder). Needs Pillow, no display."""
import os
import tempfile
import unittest

from PIL import Image

import unit_viewer

RED = (255, 0, 0)
BLUE = (0, 0, 255, 255)


def sheet(index, width=256, height=32):
    image = Image.new("P", (width, height), index)
    image.putpalette([10, 20, 30] * 256)
    return image


class ColourTest(unittest.TestCase):
    def test_house_band_is_recoloured(self):
        image = sheet(unit_viewer.HOUSE_PALETTE_START)
        self.assertEqual(unit_viewer.to_rgba(image, [RED] * 7).getpixel((0, 0)), RED + (255,))
        self.assertEqual(unit_viewer.to_rgba(image).getpixel((0, 0)), (10, 20, 30, 255))

    def test_transparent_index(self):
        self.assertEqual(unit_viewer.to_rgba(sheet(unit_viewer.TRANSPARENT_INDEX)).getpixel((0, 0))[3], 0)

    def test_shadow_is_see_through(self):
        shadow = unit_viewer.to_shadow(Image.new("RGBA", (1, 1), (0, 0, 0, 255)))
        self.assertEqual(shadow.getpixel((0, 0))[3], unit_viewer.SHADOW_ALPHA)


class ComposeTest(unittest.TestCase):
    def test_unit_is_centred_on_the_middle_cell_and_shadow_is_offset(self):
        unit = unit_viewer.Unit("A", 48, 48, "UNIT_A", shadow="UNIT_A_SHADOW", shadow_x=2, shadow_y=16)
        tile = Image.new("RGBA", (32, 32), BLUE)
        body = Image.new("RGBA", (384, 48), (255, 0, 0, 255))
        shadow = Image.new("RGBA", (384, 48), (0, 0, 0, 255))
        view = unit_viewer.compose(unit, tile, body, None, shadow, 0, 0)
        self.assertEqual(view.getpixel((56, 56)), (255, 0, 0, 255))
        self.assertEqual(view.getpixel((55, 56)), BLUE)
        self.assertEqual(view.getpixel((58 + 47, 72 + 47)), (0, 0, 0, 255))

    def test_frame_out_of_range_falls_back_to_the_first(self):
        unit = unit_viewer.Unit("A", 32, 32, "UNIT_A")
        image = Image.new("RGBA", (256, 32), BLUE)
        self.assertEqual(unit_viewer.cut_frame(image, unit, 7, 3).getpixel((0, 0)), BLUE)


class ArtTest(unittest.TestCase):
    def test_own_graphics_override_and_add(self):
        units = {"QUAD": unit_viewer.Unit("QUAD", 32, 32, "UNIT_QUAD", shadow="UNIT_QUAD_SHADOW")}
        with tempfile.TemporaryDirectory() as folder:
            for name in ("unit_quad@40x40.png", "unit_new.png", "unit_new_shadow.png"):
                sheet(1).save(os.path.join(folder, name))
            unit_viewer.add_art(units, unit_viewer.read_art(folder))
        self.assertEqual(sorted(units), ["QUAD", "UNIT_NEW"])
        self.assertEqual((units["QUAD"].width, units["QUAD"].height), (40, 40))
        self.assertEqual((units["UNIT_NEW"].width, units["UNIT_NEW"].shadow), (32, "UNIT_NEW_SHADOW"))


class GameDataTest(unittest.TestCase):
    def test_every_unit_renders(self):
        resources = unit_viewer.RESOURCES
        units = unit_viewer.load_units(os.path.join(resources, "bin", "ini", "units.ini.org"))
        houses = unit_viewer.load_houses(os.path.join(resources, "bin", "ini", "houses.ini.org"))
        sheets = unit_viewer.Sheets(os.path.join(resources, "bin", "data", "sdl_data.dat"), {})
        self.assertIn("ORNITHOPTER", units)
        for unit in units.values():
            for terrain in unit_viewer.TERRAINS:
                view, notes = unit_viewer.render(unit, sheets, houses["ORDOS"], terrain, 7, 1)
                self.assertIsNotNone(view, f"{unit.name}: {notes}")


if __name__ == "__main__":
    unittest.main()
