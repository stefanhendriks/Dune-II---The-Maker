"""Run with: python -m unittest test_map_viewer (in this folder). Needs no display."""
import os
import unittest

import map_viewer

SAMPLE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "sample_map.txt")


class ParseMapsTest(unittest.TestCase):
    def test_sample_map(self):
        with open(SAMPLE, encoding="utf-8") as f:
            maps = map_viewer.parse_maps(f.read())
        self.assertEqual(len(maps), 1)
        m = maps[0]
        self.assertEqual(m["title"], "Sample")
        self.assertEqual((m["width"], m["height"]), (8, 5))
        self.assertEqual(m["start_cells"], [11, 38])
        self.assertEqual(m["blooms"], [14])
        self.assertEqual(m["fields"], [24, 25])
        self.assertEqual(m["rows"][1], ")--^^))R")

    def test_two_maps(self):
        text = "[SKIRMISH]\nTitle=a\n[MAP]\n))\n[SKIRMISH]\nTitle=b\n[MAP]\n^^\n^^\n"
        maps = map_viewer.parse_maps(text)
        self.assertEqual([m["title"] for m in maps], ["a", "b"])
        self.assertEqual(maps[1]["height"], 2)

    def test_cell_stride_is_the_file_width_not_the_longest_row(self):
        maps = map_viewer.parse_maps("[SKIRMISH]\nWidth=4\n[MAP]\n))))))\n))\n")
        self.assertEqual((maps[0]["cell_width"], maps[0]["width"]), (4, 6))

    def test_no_map(self):
        self.assertEqual(map_viewer.parse_maps("hello\n"), [])

    def test_missing_optional_keys_and_bad_numbers(self):
        maps = map_viewer.parse_maps("[SKIRMISH]\nStartCell=1,x,3\n[MAP]\n)\n")
        self.assertEqual(maps[0]["start_cells"], [1, 3])
        self.assertEqual(maps[0]["blooms"], [])


class PositionsTest(unittest.TestCase):
    def test_subscribe_answer(self):
        self.assertEqual(map_viewer.parse_subscribe_answer("OK SUBSCRIBE POSITIONS version=1 width=70 height=60"), (70, 60))
        self.assertIsNone(map_viewer.parse_subscribe_answer("ERROR SUBSCRIBE only works while a game is being played"))
        self.assertIsNone(map_viewer.parse_subscribe_answer("OK SUBSCRIBE POSITIONS version=1"))

    def test_pos_line_from_the_spec(self):
        tick, blocks = map_viewer.parse_pos_line("POS 12 0/2/054015/154,254/155,253/167/168,169,457,458 1/1/ff0000////300,301")
        self.assertEqual(tick, 12)
        self.assertEqual(len(blocks), 2)
        self.assertEqual(blocks[0]["colour"], "#054015")
        self.assertEqual(blocks[0]["infantry"], [154, 254])
        self.assertEqual(blocks[0]["mechanical"], [155, 253])
        self.assertEqual(blocks[0]["flying"], [167])
        self.assertEqual(blocks[0]["buildings"], [168, 169, 457, 458])
        self.assertEqual((blocks[1]["player"], blocks[1]["house"]), (1, 1))
        self.assertEqual((blocks[1]["infantry"], blocks[1]["flying"], blocks[1]["buildings"]), ([], [], [300, 301]))

    def test_notices_and_broken_lines_are_skipped(self):
        self.assertIsNone(map_viewer.parse_pos_line("# 3 lines dropped"))
        self.assertIsNone(map_viewer.parse_pos_line("POS x 0/1/ffffff////"))
        self.assertIsNone(map_viewer.parse_pos_line("POS"))

    def test_broken_block_is_skipped_but_the_frame_stays(self):
        tick, blocks = map_viewer.parse_pos_line("POS 5 0/1/ffffff//// a/b/c 1/1/ff0000////3")
        self.assertEqual(len(blocks), 2)
        self.assertEqual(blocks[1]["buildings"], [3])


class HelpersTest(unittest.TestCase):
    def test_cell_to_xy_skips_the_border(self):
        self.assertEqual(map_viewer.cell_to_xy(11, 8), (0, 0))  # (width + 2) + 1
        self.assertEqual(map_viewer.cell_to_xy(38, 8), (7, 2))

    def test_parse_address(self):
        self.assertEqual(map_viewer.parse_address(""), ("127.0.0.1", 5700))
        self.assertEqual(map_viewer.parse_address("pc"), ("pc", 5700))
        self.assertEqual(map_viewer.parse_address("pc:99"), ("pc", 99))


if __name__ == "__main__":
    unittest.main()
