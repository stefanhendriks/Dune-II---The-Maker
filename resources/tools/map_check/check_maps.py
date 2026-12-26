"""Map checker for D2TM skirmish maps: finds maps that are not on the 4x grid.

  python check_maps.py                run in the folder where this script sits
  python check_maps.py some\\folder    check another folder
  python check_maps.py --dry-run      only show what would happen, move nothing
  python check_maps.py --pad          show how maps would be padded to the 4x grid (changes nothing)
  python check_maps.py --pad --write --out padded    write the padded maps into the NEW folder "padded"

Every .ini file in the folder (not the sub folders) is read as a skirmish map: a [SKIRMISH] section with
Width and Height and a [MAP] section with one row of terrain characters per line.
A map fails when its width or height is not a multiple of 4, when Width/Height do not match the real
[MAP] rows, or when it cannot be read. Failed maps are moved into the sub folder "work", together with a
README.md that explains in plain English what is wrong with each map. Maps that pass stay where they are.

--pad does not move anything. It adds columns at the right and rows at the bottom, copying the last column and
the last row (the corner copies the last cell), until width and height are a multiple of 4. Width and Height are
updated. StartCell, Bloom and Field hold cell numbers (row * (Width + 2) + column, the map has a 1 cell border),
so they are renumbered: every cell stays at the same place on the map. Without --write it only reports.
With --write the changed maps are written into --out, a new (or empty) folder; the original maps are never touched.
"""
import argparse
import os
import re
import shutil
import sys

GRID = 4
WORK_FOLDER = "work"
CELL_KEYS = ("startcell", "bloom", "field")
KNOWN_KEYS = ("title", "author", "description", "width", "height") + CELL_KEYS
RANDOM_CELL = -1  # value in Bloom= / Field= meaning: a random cell
SPICE_CHARS = "+-"


def read_map(text):
    """Text of a map .ini to (width, height, rows). Raises ValueError when it is not a map."""
    section = None
    values = {}
    rows = []
    for line in text.splitlines():
        stripped = line.strip()
        if stripped.startswith("["):
            section = stripped.upper()
        elif section == "[MAP]":
            if stripped:
                rows.append(stripped)
        elif section == "[SKIRMISH]" and "=" in stripped:
            key, _, value = stripped.partition("=")
            values[key.strip().lower()] = value.strip()
    if "[MAP]" not in text.upper() or not rows:
        raise ValueError("there is no [MAP] section with rows")
    try:
        return int(values["width"]), int(values["height"]), rows
    except (KeyError, ValueError):
        raise ValueError("Width or Height is missing or is not a number")


def grid_problem(name, size, noun):
    """'' when size is on the grid, else a sentence like 'width 62, needs 64 (add 2 columns)'."""
    if size % GRID == 0:
        return ""
    needs = (size // GRID + 1) * GRID
    return "%s %d, needs %d (add %d %s)" % (name, size, needs, needs - size, noun)


def check_text(text):
    """Text of a map .ini to a list of problems in plain English. Empty list: the map is fine."""
    try:
        width, height, rows = read_map(text)
    except ValueError as error:
        return ["cannot be read: %s" % error]
    problems = []
    for problem in (grid_problem("width", width, "column(s)"), grid_problem("height", height, "row(s)")):
        if problem:
            problems.append(problem)
    if len(rows) != height:
        problems.append("Height says %d but the map has %d rows" % (height, len(rows)))
    wrong = sorted({len(row) for row in rows if len(row) != width})
    if wrong:
        problems.append("Width says %d but some rows are %s wide" % (width, ", ".join(str(n) for n in wrong)))
    return problems


def padded_size(size):
    return -(-size // GRID) * GRID


def renumber_cells(value, width, height, new_width, key, notes, flags):
    """'1, 2,3' (cell numbers on a map of width x height) to the same text with numbers for new_width."""
    stride, new_stride = width + 2, new_width + 2
    parts = []
    for piece in value.split(","):
        try:
            cell = int(piece)
        except ValueError:
            parts.append(piece)
            notes.append("%s has '%s', which is not a number: left as is" % (key, piece.strip()))
            continue
        if cell == RANDOM_CELL and key.lower() != "startcell":
            parts.append(piece)
            continue
        if cell < 0 or cell >= stride * (height + 2):
            parts.append(piece)
            notes.append("%s %d is outside the map: left as is" % (key, cell))
            continue
        x, y = cell % stride, cell // stride
        if x == width or y == height:
            flags.append("%s %d is on the %s: its neighbour cell is a copy of it" % (
                key, cell, " and ".join(w for w, on in (("last column", x == width), ("last row", y == height)) if on)))
        elif x > width or y > height:
            flags.append("%s %d is in the map border" % (key, cell))
        new_cell = y * new_stride + x
        parts.append(re.sub(r"-?\d+", str(new_cell), piece, count=1))
    return ",".join(parts)


def pad_text(text):
    """Text of a map .ini to (new text, report). report: width, height, new_width, new_height, flags, notes.
    Raises ValueError when the map cannot be padded safely (cannot be read or Width/Height do not match the rows)."""
    width, height, rows = read_map(text)
    if len(rows) != height or any(len(row) != width for row in rows):
        raise ValueError("Width/Height do not match the [MAP] rows: fix that first")
    new_width, new_height = padded_size(width), padded_size(height)
    flags, notes = [], []
    if any(row[-1] in SPICE_CHARS for row in rows) and new_width != width:
        notes.append("spice on the last column is copied")
    if any(c in SPICE_CHARS for c in rows[-1]) and new_height != height:
        notes.append("spice on the last row is copied")
    sections = set()
    out = []
    section = None
    last_row_seen = 0
    lines = text.splitlines(keepends=True)
    for line in lines:
        stripped = line.strip()
        eol = line[len(line.rstrip("\r\n")):] or "\n"
        if stripped.startswith("["):
            section = stripped.upper()
            sections.add(section)
            out.append(line)
        elif section == "[MAP]" and stripped:
            row = pad_row(rows[last_row_seen], new_width)
            last_row_seen += 1
            out.append(row + eol)
            if last_row_seen == len(rows):  # the copies of the last row come right after it
                out.extend(extra_rows(rows, new_width, new_height, eol))
        elif section == "[SKIRMISH]" and "=" in stripped:
            key, sep, value = line.partition("=")
            name = key.strip().lower()
            if name == "width":
                line = key + sep + re.sub(r"\d+", str(new_width), value, count=1)
            elif name == "height":
                line = key + sep + re.sub(r"\d+", str(new_height), value, count=1)
            elif name in CELL_KEYS:
                body = value.rstrip("\r\n")
                line = key + sep + renumber_cells(body, width, height, new_width, key.strip(), notes, flags) + value[len(body):]
            elif name not in KNOWN_KEYS:
                notes.append("unknown key '%s' in [SKIRMISH]: left as is" % key.strip())
            out.append(line)
        else:
            out.append(line)
    for other in sorted(sections - {"[SKIRMISH]", "[MAP]"}):
        notes.append("section %s is left as is" % other)
    return "".join(out), {"width": width, "height": height, "new_width": new_width, "new_height": new_height,
                          "flags": flags, "notes": notes}


def pad_row(row, new_width):
    return row + row[-1] * (new_width - len(row))


def extra_rows(rows, new_width, new_height, eol):
    last = pad_row(rows[-1], new_width)
    return [last + eol] * (new_height - len(rows))


def check_file(path):
    try:
        with open(path, encoding="utf-8-sig", errors="replace") as f:
            return check_text(f.read())
    except OSError as error:
        return ["cannot be read: %s" % error.strerror]


def check_folder(folder):
    """Returns {file name: problems} for every failing .ini in the folder (not recursive), sorted by name."""
    failed = {}
    for name in sorted(os.listdir(folder), key=str.lower):
        path = os.path.join(folder, name)
        if name.lower().endswith(".ini") and os.path.isfile(path):
            problems = check_file(path)
            if problems:
                failed[name] = problems
    return failed


def readme_text(failed):
    lines = ["# Maps to fix", "", "%d map(s) need work:" % len(failed), ""]
    for name, problems in failed.items():
        lines.append("- **%s**" % name)
        lines.extend("  - %s" % problem for problem in problems)
    lines.append("")
    return "\n".join(lines)


def free_readme_name(work):
    name, number = "README.md", 1
    while os.path.exists(os.path.join(work, name)):
        number += 1
        name = "README_%d.md" % number
    return name


def run(folder, dry_run):
    """Returns the exit code: 0 all fine or done, 1 the work folder is in the way."""
    all_maps = [n for n in os.listdir(folder) if n.lower().endswith(".ini") and os.path.isfile(os.path.join(folder, n))]
    failed = check_folder(folder)
    work = os.path.join(folder, WORK_FOLDER)
    clashes = [n for n in failed if os.path.exists(os.path.join(work, n))]
    if clashes:
        print("STOPPED, nothing was moved. These files already exist in '%s': %s" % (WORK_FOLDER, ", ".join(clashes)))
        print("Rename or remove them there and run again.")
        return 1
    if dry_run:
        for name, problems in failed.items():
            print("Would move %s to %s/ : %s" % (name, WORK_FOLDER, "; ".join(problems)))
    elif failed:
        os.makedirs(work, exist_ok=True)
        moved = {}
        try:
            for name, problems in failed.items():
                shutil.move(os.path.join(folder, name), os.path.join(work, name))
                moved[name] = problems
                print("Moved %s to %s/ : %s" % (name, WORK_FOLDER, "; ".join(problems)))
        finally:
            if moved:  # also after a failed move, so the maps that did move are listed
                readme = free_readme_name(work)
                with open(os.path.join(work, readme), "w", encoding="utf-8") as f:
                    f.write(readme_text(moved))
                print("Wrote %s/%s" % (WORK_FOLDER, readme))
    print("%d map(s) checked, %d fine, %d %s%s" % (
        len(all_maps), len(all_maps) - len(failed), len(failed),
        "would be moved" if dry_run else "moved", " (dry run)" if dry_run else ""))
    return 0


def out_folder_problem(folder, out):
    """'' when out is a fine place to write padded maps, else why not."""
    real_out, real_in = os.path.realpath(out), os.path.realpath(folder)
    parts = [p.lower() for p in real_out.replace("\\", "/").split("/") if p]
    if real_out == real_in or parts[-2:] == ["bin", "skirmish"] or "skirmish" in parts[-1:]:
        return "'%s' is the maps folder itself or a skirmish folder: pick a new folder" % out
    if os.path.exists(out) and (not os.path.isdir(out) or os.listdir(out)):
        return "'%s' already exists and is not empty: pick a new folder" % out
    return ""


def run_pad(folder, write, out):
    """Pads every map that is not on the grid. Returns the exit code."""
    if write:
        problem = out_folder_problem(folder, out) if out else "--write needs --out <new folder>"
        if problem:
            print("STOPPED, nothing was written: %s" % problem)
            return 1
    names = sorted((n for n in os.listdir(folder) if n.lower().endswith(".ini") and os.path.isfile(os.path.join(folder, n))), key=str.lower)
    changed = skipped = flagged = 0
    for name in names:
        try:
            with open(os.path.join(folder, name), encoding="utf-8-sig") as f:  # strict: never write back replaced characters
                text = f.read()
            new_text, report = pad_text(text)
        except (ValueError, OSError) as error:
            skipped += 1
            print("Skipped %s: %s" % (name, "is not valid UTF-8, left alone" if isinstance(error, UnicodeDecodeError)
                                              else error if isinstance(error, ValueError) else error.strerror))
            continue
        if (report["new_width"], report["new_height"]) == (report["width"], report["height"]):
            continue
        changed += 1
        print("%s %s: %dx%d -> %dx%d (+%d column(s), +%d row(s))" % (
            "Padded" if write else "Would pad", name, report["width"], report["height"], report["new_width"],
            report["new_height"], report["new_width"] - report["width"], report["new_height"] - report["height"]))
        for flag in report["flags"]:
            print("  CHECK: %s" % flag)
        for note in report["notes"]:
            print("  note: %s" % note)
        flagged += bool(report["flags"])
        if write:
            os.makedirs(out, exist_ok=True)
            with open(os.path.join(out, name), "w", encoding="utf-8", newline="") as f:
                f.write(new_text)
    print("%d map(s) checked, %d %s changed, %d with something to look at, %d skipped%s" % (
        len(names), changed, "were" if write else "would be", flagged, skipped, "" if write else " (dry run, nothing written)"))
    return 0


def main():
    parser = argparse.ArgumentParser(description="Checks that skirmish maps are on the 4x grid.")
    parser.add_argument("folder", nargs="?", default=os.path.dirname(os.path.abspath(__file__)),
                        help="folder with the maps (default: the folder of this script)")
    parser.add_argument("--dry-run", action="store_true", help="only print what would happen")
    parser.add_argument("--pad", action="store_true",
                        help="pad maps to the 4x grid by copying the last column and row (reports only, unless --write)")
    parser.add_argument("--write", action="store_true", help="with --pad: write the padded maps into --out")
    parser.add_argument("--out", help="with --pad --write: a new folder for the padded maps")
    args = parser.parse_args()
    if (args.write or args.out) and not args.pad:
        parser.error("--write and --out only work together with --pad")
    if not os.path.isdir(args.folder):
        print("Folder not found: %s" % args.folder)
        return 1
    if args.pad:
        return run_pad(args.folder, args.write, args.out)
    return run(args.folder, args.dry_run)


if __name__ == "__main__":
    sys.exit(main())
