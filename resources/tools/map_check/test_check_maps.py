"""Run with: python -m unittest test_check_maps (in this folder). Needs no display."""
import os
import tempfile
import unittest

import check_maps


def make_map(width, height, rows=None, row_width=None):
    rows = height if rows is None else rows
    row_width = width if row_width is None else row_width
    body = "\n".join([")" * row_width] * rows)
    return "[SKIRMISH]\nWidth = %d\nHeight = %d\n[MAP]\n%s\n" % (width, height, body)


class CheckTextTest(unittest.TestCase):
    def test_good_map(self):
        self.assertEqual(check_maps.check_text(make_map(8, 4)), [])

    def test_width_and_height_not_on_grid(self):
        problems = check_maps.check_text(make_map(62, 63))
        self.assertIn("width 62, needs 64 (add 2 column(s))", problems)
        self.assertIn("height 63, needs 64 (add 1 row(s))", problems)

    def test_rows_do_not_match(self):
        problems = check_maps.check_text(make_map(8, 8, rows=4, row_width=6))
        self.assertEqual(len(problems), 2)

    def test_not_a_map(self):
        self.assertTrue(check_maps.check_text("hello")[0].startswith("cannot be read"))
        self.assertTrue(check_maps.check_text("[SKIRMISH]\nWidth=x\n[MAP]\n))\n")[0].startswith("cannot be read"))


class RunTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.folder = self.tmp.name
        for name, text in (("good.ini", make_map(8, 4)), ("bad.ini", make_map(6, 4)), ("broken.ini", "nope"),
                           ("notes.txt", "ignored")):
            with open(os.path.join(self.folder, name), "w") as f:
                f.write(text)

    def tearDown(self):
        self.tmp.cleanup()

    def test_dry_run_moves_nothing(self):
        self.assertEqual(check_maps.run(self.folder, True), 0)
        self.assertFalse(os.path.exists(os.path.join(self.folder, "work")))

    def test_moves_failed_maps_and_writes_readme(self):
        self.assertEqual(check_maps.run(self.folder, False), 0)
        self.assertEqual(sorted(os.listdir(self.folder)), ["good.ini", "notes.txt", "work"])
        work = os.path.join(self.folder, "work")
        self.assertEqual(sorted(os.listdir(work)), ["README.md", "bad.ini", "broken.ini"])
        with open(os.path.join(work, "README.md")) as f:
            readme = f.read()
        self.assertIn("2 map(s)", readme)
        self.assertIn("width 6, needs 8 (add 2 column(s))", readme)

    def test_second_run_writes_next_readme(self):
        check_maps.run(self.folder, False)
        with open(os.path.join(self.folder, "bad2.ini"), "w") as f:
            f.write(make_map(5, 4))
        check_maps.run(self.folder, False)
        self.assertIn("README_2.md", os.listdir(os.path.join(self.folder, "work")))

    def test_unreadable_file(self):
        self.assertTrue(check_maps.check_file(os.path.join(self.folder, "missing.ini"))[0].startswith("cannot be read"))

    def test_stops_when_file_exists_in_work(self):
        os.mkdir(os.path.join(self.folder, "work"))
        with open(os.path.join(self.folder, "work", "bad.ini"), "w") as f:
            f.write("old")
        self.assertEqual(check_maps.run(self.folder, False), 1)
        self.assertTrue(os.path.exists(os.path.join(self.folder, "bad.ini")))
        self.assertTrue(os.path.exists(os.path.join(self.folder, "broken.ini")))


def sample_63(start_cells="66, 3600", bloom="130, -1", field="200"):
    """A 63x63 map: sand with a rock column at the right edge and a spice row at the bottom edge."""
    rows = [")" * 62 + "^"] * 62 + ["-" * 63]
    return ("[SKIRMISH]\nTitle=t\nWidth = 63\nHeight = 63\nStartCell=%s\nBloom=%s\nField=%s\n\n[MAP]\n%s\n"
            % (start_cells, bloom, field, "\n".join(rows)))


class PadTest(unittest.TestCase):
    def test_pads_to_64x64_copying_last_column_row_and_corner(self):
        new_text, report = check_maps.pad_text(sample_63())
        width, height, rows = check_maps.read_map(new_text)
        self.assertEqual((width, height, len(rows)), (64, 64, 64))
        self.assertEqual(rows[0], ")" * 62 + "^^")
        self.assertEqual(rows[63], "-" * 64)
        self.assertEqual(check_maps.check_text(new_text), [])
        self.assertEqual((report["width"], report["new_width"]), (63, 64))

    def test_cells_keep_their_place(self):
        # old stride 65: cell 66 is (1, 1) and 3600 is (25, 55); new stride 66
        new_text, _ = check_maps.pad_text(sample_63())
        self.assertIn("StartCell=67, 3655\n", new_text)  # 1*66+1, 55*66+25
        self.assertIn("Bloom=132, -1\n", new_text)  # 130 is (0, 2); -1 stays random
        self.assertIn("Width = 64\n", new_text)
        self.assertIn("Height = 64\n", new_text)

    def test_map_on_the_grid_is_unchanged(self):
        new_text, report = check_maps.pad_text(make_map(8, 4))
        self.assertEqual((report["new_width"], report["new_height"]), (8, 4))
        self.assertEqual(check_maps.read_map(new_text), (8, 4, [")" * 8] * 4))

    def test_flags_things_on_the_copied_edge(self):
        _, report = check_maps.pad_text(sample_63(start_cells="63, 3600"))  # 63 is (63, 0): last column
        self.assertEqual(len(report["flags"]), 1)
        self.assertIn("last column", report["flags"][0])
        _, report = check_maps.pad_text(sample_63(field="3250"))  # (65*50 = 3250): column 0, row 50: fine
        self.assertEqual(report["flags"], [])

    def test_map_that_does_not_match_is_refused(self):
        with self.assertRaises(ValueError):
            check_maps.pad_text(make_map(8, 8, rows=4))


class PadRunTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.folder = os.path.join(self.tmp.name, "maps")
        os.mkdir(self.folder)
        with open(os.path.join(self.folder, "a.ini"), "w") as f:
            f.write(sample_63())
        with open(os.path.join(self.folder, "ok.ini"), "w") as f:
            f.write(make_map(8, 4))

    def tearDown(self):
        self.tmp.cleanup()

    def test_dry_run_writes_nothing(self):
        self.assertEqual(check_maps.run_pad(self.folder, False, None), 0)
        self.assertEqual(sorted(os.listdir(self.tmp.name)), ["maps"])

    def test_write_goes_to_the_new_folder_only(self):
        out = os.path.join(self.tmp.name, "padded")
        self.assertEqual(check_maps.run_pad(self.folder, True, out), 0)
        self.assertEqual(os.listdir(out), ["a.ini"])
        with open(os.path.join(self.folder, "a.ini")) as f:
            self.assertIn("Width = 63", f.read())

    def test_map_that_is_not_utf8_is_skipped_not_rewritten(self):
        with open(os.path.join(self.folder, "latin.ini"), "wb") as f:
            f.write(sample_63().replace("Title=t", "Title=caf\xe9").encode("latin-1"))
        out = os.path.join(self.tmp.name, "padded")
        self.assertEqual(check_maps.run_pad(self.folder, True, out), 0)
        self.assertEqual(os.listdir(out), ["a.ini"])

    def test_write_refuses_bad_folders(self):
        full = os.path.join(self.tmp.name, "full")
        os.mkdir(full)
        open(os.path.join(full, "x"), "w").close()
        skirmish = os.path.join(self.tmp.name, "bin", "skirmish")
        for out in (None, self.folder, full, skirmish):
            self.assertEqual(check_maps.run_pad(self.folder, True, out), 1, out)
        self.assertEqual(os.listdir(self.folder), ["a.ini", "ok.ini"])


if __name__ == "__main__":
    unittest.main()
