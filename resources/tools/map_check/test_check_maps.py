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


if __name__ == "__main__":
    unittest.main()
