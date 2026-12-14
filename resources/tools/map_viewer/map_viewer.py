"""Map viewer for D2TM: draws the map of the running game on screen.

  map_viewer.py                    window with a GET_MAP button; it asks 127.0.0.1:5700 for the map
  map_viewer.py host[:port]        the same for a game on another machine (default port 5700)
  map_viewer.py --file map.txt     draw a saved sample (a skirmish map .ini or a saved GET_MAPS answer), no network

The game only listens when it is started with -network (or useNetwork = True in settings.ini).
After GET_MAP the viewer sends the line GET_MAPS and reads until the game closes the connection.

The LIVE button keeps a connection open: it sends SUBSCRIBE POSITIONS and the game answers with
  OK SUBSCRIBE POSITIONS version=1 width=<w> height=<h>   (the engine map with border: x = cell % w, y = cell / w)
and then about 10 times a second
  POS <tick> <block> <block> ...     block = player/house/rrggbb/infantry/mechanical/flying/buildings
(four comma separated cell lists). Lines starting with # are notices and ignored. Units and buildings are
drawn on top of the map in the colour of their house. When the connection drops the viewer reconnects.
  map_viewer.py --replay positions.txt   plays a saved stream (OK line + POS lines) at 10 frames a second

The text is the format cPreviewMaps::saveSkirmishMap writes: a [SKIRMISH] section with
Width, Height, StartCell=, Bloom=, Field= (cell numbers, comma separated, in a grid that has a
one cell border around the map, so cell = y * (Width + 2) + x) and a [MAP] section with one
row of terrain characters per line. Several such blocks after each other are drawn below each other.
"""
import argparse
import queue
import socket
import threading
import time
import tkinter as tk

DEFAULT_HOST = "127.0.0.1"
DEFAULT_PORT = 5700
POLL_INTERVAL_MS = 50
FRAME_INTERVAL_S = 0.1  # replay speed, the same as the game's stream
RECONNECT_DELAY_S = 2
ZOOM_REDRAW_DEBOUNCE_MS = 120
MAX_CELL_SIZE = 8

BACKGROUND = "#1e2128"
PANEL = "#272b34"
TITLE_BACKGROUND = "#343a46"
TEXT = "#e6e6e6"
DIM = "#8a909c"
ACCENT = "#5aa9e6"

# characters written by cPreviewMaps::terrainToMapChar, colours as in seedgen/seed_to_png.py
COLOURS = {
    ')': (216, 172, 104),  # sand
    'h': (184, 136, 72),   # hill (dunes)
    '^': (112, 96, 80),    # rock
    'R': (64, 52, 44),     # mountains
    '-': (224, 112, 32),   # spice
    '+': (168, 56, 16),    # spice hill (thick spice)
}
UNKNOWN_COLOUR = (255, 0, 255)
START_COLOUR = "#ffffff"
BLOOM_COLOUR = "#00c8ff"
FIELD_COLOUR = "#ffe000"


def parse_cells(text):
    """'1,2,x,3' to [1, 2, 3]: values that are not a number are skipped."""
    cells = []
    for part in text.split(","):
        try:
            cells.append(int(part))
        except ValueError:
            continue
    return cells


def parse_maps(text):
    """Text in the saveSkirmishMap format to a list of maps.

    A map is a dict: title, width, height, start_cells, blooms, fields (cell numbers, see the module
    docstring) and rows (the [MAP] lines). A new [SKIRMISH] section starts a new map. Text without a
    map gives an empty list."""
    maps = []
    section = None
    for line in text.splitlines():
        stripped = line.strip()
        if stripped.upper() == "[SKIRMISH]":
            section = "SKIRMISH"
            maps.append({"title": "", "width": 0, "height": 0, "start_cells": [], "blooms": [], "fields": [], "rows": []})
        elif stripped.upper() == "[MAP]":
            section = "MAP"
            if not maps:  # a map section without a header: still drawable
                maps.append({"title": "", "width": 0, "height": 0, "start_cells": [], "blooms": [], "fields": [], "rows": []})
        elif stripped.startswith("["):
            section = None
        elif section == "MAP":
            if stripped:
                maps[-1]["rows"].append(stripped)
        elif section == "SKIRMISH" and "=" in stripped:
            key, _, value = stripped.partition("=")
            key, value = key.strip().lower(), value.strip()
            current = maps[-1]
            if key == "title":
                current["title"] = value
            elif key in ("width", "height"):
                current[key] = int(value) if value.lstrip("-").isdigit() else 0
            elif key == "startcell":
                current["start_cells"] = parse_cells(value)
            elif key == "bloom":
                current["blooms"] = parse_cells(value)
            elif key == "field":
                current["fields"] = parse_cells(value)
    for current in maps:
        # the rows are what is drawn; the file's Width only locates the cell numbers
        current["cell_width"] = current["width"]  # the stride of the cell numbers, as the file says
        current["width"] = max([len(row) for row in current["rows"]] or [current["width"]])
        current["height"] = len(current["rows"])
    return maps


def cell_to_xy(cell, cell_width):
    """Cell number to (x, y) in the drawn map: the cell numbers include a one cell border."""
    return cell % (cell_width + 2) - 1, cell // (cell_width + 2) - 1


def rgb_hex(rgb):
    return "#%02x%02x%02x" % rgb


def parse_subscribe_answer(line):
    """'OK SUBSCRIBE POSITIONS version=1 width=70 height=70' to (70, 70); None for anything else."""
    parts = line.split()
    if parts[:3] != ["OK", "SUBSCRIBE", "POSITIONS"]:
        return None
    values = dict(part.partition("=")[::2] for part in parts[3:])
    try:
        return int(values["width"]), int(values["height"])
    except (KeyError, ValueError):
        return None


def parse_pos_line(line):
    """'POS <tick> <block> ...' to (tick, blocks); None for notices (#), other lines and broken frames.

    A block is a dict: player, house, colour ('#rrggbb') and infantry, mechanical, flying, buildings
    (lists of cell numbers). A broken block is skipped, the rest of the frame is kept."""
    parts = line.split()
    if len(parts) < 2 or parts[0] != "POS":
        return None
    try:
        tick = int(parts[1])
    except ValueError:
        return None
    blocks = []
    for text in parts[2:]:
        fields = text.split("/")
        if len(fields) != 7:
            continue
        try:
            blocks.append({"player": int(fields[0]), "house": int(fields[1]), "colour": "#" + fields[2],
                           "infantry": parse_cells(fields[3]), "mechanical": parse_cells(fields[4]),
                           "flying": parse_cells(fields[5]), "buildings": parse_cells(fields[6])})
        except ValueError:
            continue
    return tick, blocks


def fetch_maps_text(host, port):
    """Connect, send GET_MAPS and return everything the game sends until it closes the connection."""
    with socket.create_connection((host, port), timeout=5) as connection:
        connection.sendall(b"GET_MAPS\n")
        connection.settimeout(30)
        chunks = []
        while True:
            chunk = connection.recv(65536)
            if not chunk:
                break
            chunks.append(chunk)
    return b"".join(chunks).decode("utf-8", errors="replace")


def parse_address(text):
    """'host', 'host:port' or '' to (host, port)."""
    if not text:
        return DEFAULT_HOST, DEFAULT_PORT
    host, separator, port = text.rpartition(":")
    if not separator:
        return text, DEFAULT_PORT
    return host or DEFAULT_HOST, int(port)


def network_worker(host, port, results):
    """Thread: put ('ok', text) or ('error', message) on the queue."""
    try:
        results.put(("ok", fetch_maps_text(host, port)))
    except (OSError, ValueError) as error:
        results.put(("error", f"Could not read the map from {host}:{port}: {error}"))


def stream_worker(host, port, lines, stop):
    """Thread: SUBSCRIBE POSITIONS and put every line on the queue as ('line', text); errors as ('status', text).
    Reconnects until stop is set."""
    while not stop.is_set():
        try:
            with socket.create_connection((host, port), timeout=5) as connection:
                connection.sendall(b"SUBSCRIBE POSITIONS\n")
                connection.settimeout(1)
                lines.put(("status", f"Live from {host}:{port}"))
                buffer = b""
                while not stop.is_set():
                    try:
                        chunk = connection.recv(65536)
                    except socket.timeout:
                        continue
                    if not chunk:
                        break
                    buffer += chunk
                    *complete, buffer = buffer.split(b"\n")
                    for line in complete:
                        lines.put(("line", line.decode("utf-8", errors="replace").strip()))
            lines.put(("status", f"Connection to {host}:{port} closed, reconnecting"))
        except OSError as error:
            lines.put(("status", f"Live: {host}:{port}: {error}, retrying"))
        stop.wait(RECONNECT_DELAY_S)


def replay_worker(path, lines, stop):
    """Thread: play a saved stream over and over, one POS line per frame interval."""
    try:
        with open(path, encoding="utf-8", errors="replace") as f:
            saved = [line.strip() for line in f if line.strip()]
    except OSError as error:
        lines.put(("status", f"Could not read {path}: {error}"))
        return
    lines.put(("status", f"Replay of {path}"))
    while not stop.is_set():
        for line in saved:
            lines.put(("line", line))
            if line.startswith("POS "):
                stop.wait(FRAME_INTERVAL_S)


class MapViewer:
    def __init__(self, root, address, source_file=None, replay_file=None):
        self.root = root
        self.host, self.port = parse_address(address)
        self.results = queue.Queue()
        self.stream = queue.Queue()
        self.stream_stop = None
        self.engine_size = None  # (width, height) of the engine map, from the subscribe answer
        self.maps = []
        self.latest_blocks = None
        self.max_cell_size = tk.IntVar(value=MAX_CELL_SIZE)
        self.host_var = tk.StringVar(value=self.host)
        self.port_var = tk.StringVar(value=str(self.port))
        self.size = MAX_CELL_SIZE  # canvas pixels per cell of the drawn map
        self.map_image_cache = {}
        self.zoom_redraw_after_id = None
        root.title("D2TM map viewer")
        root.geometry("1280x800")
        root.configure(bg=BACKGROUND)

        header = tk.Frame(root, bg=TITLE_BACKGROUND)
        header.pack(fill=tk.X)
        tk.Label(header, text="D2TM map viewer", anchor="w", bg=TITLE_BACKGROUND, fg=TEXT,
             padx=10, pady=8, font=("Courier", 12, "bold")).pack(side=tk.LEFT)

        layout = tk.Frame(root, bg=BACKGROUND)
        layout.pack(fill=tk.BOTH, expand=True, padx=8, pady=8)

        left = tk.Frame(layout, bg=BACKGROUND)
        left.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)

        bar = tk.Frame(left, bg=BACKGROUND)
        bar.pack(fill=tk.X)
        self.button = tk.Button(bar, text="GET_MAP", command=self.get_map, bg=TITLE_BACKGROUND, fg=TEXT,
                    activebackground=PANEL, activeforeground=TEXT, disabledforeground=DIM)
        self.button.pack(side=tk.LEFT, padx=4, pady=4)
        self.live_button = tk.Button(bar, text="LIVE", command=self.toggle_live, bg=TITLE_BACKGROUND, fg=TEXT,
                         activebackground=PANEL, activeforeground=TEXT)
        self.live_button.pack(side=tk.LEFT, padx=4, pady=4)
        self.status = tk.Label(bar, anchor="w", text=f"{self.host}:{self.port}", bg=BACKGROUND, fg=DIM)
        self.status.pack(side=tk.LEFT, fill=tk.X, expand=True)

        menu = tk.Frame(layout, width=220, padx=8, pady=8, bg=PANEL,
                highlightbackground=TITLE_BACKGROUND, highlightthickness=1)
        menu.pack(side=tk.RIGHT, fill=tk.Y, padx=(8, 0))
        menu.pack_propagate(False)

        menu_title = tk.Label(menu, text="Menu", fg=ACCENT, bg=TITLE_BACKGROUND, anchor="w",
                      padx=6, font=("Courier", 10, "bold"))
        menu_title.pack(fill=tk.X)
        host_label = tk.Label(menu, text="IPv4", fg=DIM, bg=PANEL, anchor="w")
        host_label.pack(fill=tk.X, pady=(8, 0))
        host_entry = tk.Entry(menu, textvariable=self.host_var, bg=BACKGROUND, fg=TEXT, insertbackground=TEXT)
        host_entry.pack(fill=tk.X)
        port_label = tk.Label(menu, text="Port", fg=DIM, bg=PANEL, anchor="w")
        port_label.pack(fill=tk.X, pady=(8, 0))
        port_entry = tk.Entry(menu, textvariable=self.port_var, bg=BACKGROUND, fg=TEXT, insertbackground=TEXT)
        port_entry.pack(fill=tk.X)
        self.zoom = tk.Scale(menu, from_=8, to=32, resolution=4, orient=tk.HORIZONTAL,
                     variable=self.max_cell_size, label="Cell size", command=self.on_cell_size_change,
                 bg=PANEL, fg=TEXT, troughcolor=BACKGROUND, activebackground=ACCENT, highlightthickness=0)
        self.zoom.pack(fill=tk.X, pady=(10, 0))
        self.zoom.bind("<ButtonRelease-1>", self.on_zoom_release)

        players_box = tk.Frame(menu, bg=PANEL, highlightbackground=TITLE_BACKGROUND, highlightthickness=1)
        players_box.pack(fill=tk.X, pady=(14, 0))
        players_title = tk.Label(players_box, text="Players", fg=ACCENT, bg=TITLE_BACKGROUND,
                 anchor="w", padx=6, font=("Courier", 10, "bold"))
        players_title.pack(fill=tk.X)
        players_legend = tk.Label(players_box, text="inf units flying buildings",
                  fg=DIM, bg=PANEL, anchor="w", padx=6, font=("TkDefaultFont", 9))
        players_legend.pack(fill=tk.X, pady=(4, 2))
        self.players_table = tk.Label(players_box, text="P   i   u   f   b\n-----------------", fg=TEXT, bg=PANEL,
                  anchor="nw", justify=tk.LEFT, padx=6, pady=6,
                  font=("Courier", 11, "bold"))
        self.players_table.pack(fill=tk.X)

        frame = tk.Frame(left, bg=PANEL, highlightbackground=TITLE_BACKGROUND, highlightthickness=1)
        frame.pack(fill=tk.BOTH, expand=True)
        self.canvas = tk.Canvas(frame, width=640, height=480, bg=BACKGROUND, highlightthickness=0)
        scroll_y = tk.Scrollbar(frame, orient=tk.VERTICAL, command=self.canvas.yview,
                    bg=TITLE_BACKGROUND, troughcolor=BACKGROUND, activebackground=PANEL)
        scroll_x = tk.Scrollbar(frame, orient=tk.HORIZONTAL, command=self.canvas.xview,
                    bg=TITLE_BACKGROUND, troughcolor=BACKGROUND, activebackground=PANEL)
        self.canvas.configure(yscrollcommand=scroll_y.set, xscrollcommand=scroll_x.set)
        scroll_y.pack(side=tk.RIGHT, fill=tk.Y)
        scroll_x.pack(side=tk.BOTTOM, fill=tk.X)
        self.canvas.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)
        self.canvas.bind("<Button-1>", self.focus_canvas)
        self.canvas.bind("<Left>", self.scroll_left)
        self.canvas.bind("<Right>", self.scroll_right)
        self.canvas.bind("<Up>", self.scroll_up)
        self.canvas.bind("<Down>", self.scroll_down)
        self.canvas.focus_set()

        self.images = []  # tkinter drops an image that nothing references
        root.after(POLL_INTERVAL_MS, self.poll)
        root.after(POLL_INTERVAL_MS, self.poll_stream)
        if source_file:
            self.show_text_from_file(source_file)
        if replay_file:
            self.start_stream(replay_worker, (replay_file,))

    def focus_canvas(self, _event):
        self.canvas.focus_set()

    def scroll_left(self, _event):
        self.canvas.xview_scroll(-2, "units")
        return "break"

    def scroll_right(self, _event):
        self.canvas.xview_scroll(2, "units")
        return "break"

    def scroll_up(self, _event):
        self.canvas.yview_scroll(-2, "units")
        return "break"

    def scroll_down(self, _event):
        self.canvas.yview_scroll(2, "units")
        return "break"

    def get_map(self):
        if not self.update_host_port_from_inputs():
            return
        self.maps = []
        self.map_image_cache.clear()
        self.images = []
        self.button.config(state=tk.DISABLED)
        self.status.config(text=f"Connecting to {self.host}:{self.port} ...")
        threading.Thread(target=network_worker, args=(self.host, self.port, self.results), daemon=True).start()

    def toggle_live(self):
        if self.stream_stop is not None:
            self.stream_stop.set()
            self.stream_stop = None
            self.live_button.config(relief=tk.RAISED)
            self.canvas.delete("units")
            self.latest_blocks = None
            self.update_players_table([])
            self.status.config(text="Live stopped")
        else:
            if not self.update_host_port_from_inputs():
                return
            self.start_stream(stream_worker, (self.host, self.port))

    def update_host_port_from_inputs(self):
        host = self.host_var.get().strip() or DEFAULT_HOST
        try:
            port = int(self.port_var.get().strip())
        except ValueError:
            self.status.config(text="Invalid port")
            return False
        if port < 1 or port > 65535:
            self.status.config(text="Invalid port (1-65535)")
            return False
        self.host, self.port = host, port
        return True

    def start_stream(self, worker, args):
        self.stream_stop = threading.Event()
        self.live_button.config(relief=tk.SUNKEN)
        threading.Thread(target=worker, args=(*args, self.stream, self.stream_stop), daemon=True).start()

    def poll_stream(self):
        """Handles everything that arrived; only the newest frame is drawn."""
        newest = None
        try:
            while True:
                kind, text = self.stream.get_nowait()
                if kind == "status":
                    self.status.config(text=text)
                elif text.startswith("OK "):
                    self.engine_size = parse_subscribe_answer(text)
                    self.prepare_canvas_without_map()
                elif text.startswith("ERROR"):
                    self.status.config(text=text)
                else:
                    frame = parse_pos_line(text)
                    if frame is not None:
                        newest = frame
        except queue.Empty:
            pass
        if newest is not None and self.engine_size is not None:
            self.latest_blocks = newest[1]
            self.draw_units(newest[1])
            self.update_players_table(newest[1])
        self.root.after(POLL_INTERVAL_MS, self.poll_stream)

    def update_players_table(self, blocks):
        per_player = {}
        for block in blocks:
            player = block["player"]
            current = per_player.setdefault(player, {"i": 0, "u": 0, "f": 0, "b": 0})
            current["i"] += len(block["infantry"])
            current["u"] += len(block["mechanical"])
            current["f"] += len(block["flying"])
            current["b"] += len(block["buildings"])

        row_format = "{player:>2} {i:>3} {u:>3} {f:>3} {b:>3}"
        header = row_format.format(player="P", i="i", u="u", f="f", b="b")
        lines = [header, "-" * len(header)]
        for player in sorted(per_player):
            counts = per_player[player]
            lines.append(row_format.format(player=player, i=counts["i"], u=counts["u"], f=counts["f"], b=counts["b"]))
        self.players_table.config(text="\n".join(lines))

    def on_cell_size_change(self, _value):
        if self.zoom_redraw_after_id is not None:
            self.root.after_cancel(self.zoom_redraw_after_id)
        self.zoom_redraw_after_id = self.root.after(ZOOM_REDRAW_DEBOUNCE_MS, self.redraw_for_zoom_change)

    def on_zoom_release(self, _event):
        if self.zoom_redraw_after_id is not None:
            self.root.after_cancel(self.zoom_redraw_after_id)
            self.zoom_redraw_after_id = None
        self.redraw_for_zoom_change()

    def redraw_for_zoom_change(self):
        self.zoom_redraw_after_id = None
        if self.maps:
            self.draw(self.maps)
            if self.latest_blocks is not None and self.engine_size is not None:
                self.draw_units(self.latest_blocks)
        elif self.engine_size is not None:
            self.prepare_canvas_without_map(force=True)
            if self.latest_blocks is not None:
                self.draw_units(self.latest_blocks)

    def prepare_canvas_without_map(self, force=False):
        """Live without GET_MAP first: size the canvas for the engine map (the map drawing is optional)."""
        if self.engine_size is None or (self.images and not force):
            return
        width, height = self.engine_size
        self.size = max(1, self.max_cell_size.get())
        self.canvas.configure(scrollregion=(0, 0, width * self.size, height * self.size))

    def draw_units(self, blocks):
        """Redraws all units and buildings; a cell of the engine map is one cell of the drawn map plus the border."""
        self.canvas.delete("units")
        width = self.engine_size[0]
        size = self.size
        infantry_radius = max(1, size // 4 - 1)
        unit_half = max(1, infantry_radius + 1)

        def centre(cell):
            return (cell % width - 0.5) * size, (cell // width - 0.5) * size

        def square(cell, half, fill, outline):
            cx, cy = centre(cell)
            self.canvas.create_rectangle(cx - half, cy - half, cx + half, cy + half, fill=fill, outline=outline, tags="units")

        def disk(cell, radius, fill, outline):
            cx, cy = centre(cell)
            self.canvas.create_oval(cx - radius, cy - radius, cx + radius, cy + radius,
                                    fill=fill, outline=outline, tags="units")

        def triangle(cell, half, fill, outline):
            cx, cy = centre(cell)
            top = half + 1
            bottom = half - 1
            points = (cx, cy - top, cx - half, cy + bottom, cx + half, cy + bottom)
            self.canvas.create_polygon(points, fill=fill, outline=outline, tags="units")

        for block in blocks:
            colour = block["colour"]
            building_half = max(1, size // 2)
            for cell in block["buildings"]:
                square(cell, building_half, colour, colour)
                cx, cy = centre(cell)
                self.canvas.create_line(cx - building_half, cy + building_half, cx + building_half, cy - building_half, fill="black", tags="units")
            for cell in block["infantry"]:
                disk(cell, infantry_radius, colour, colour)
            for cell in block["mechanical"]:
                square(cell, unit_half, colour, "black")
            for cell in block["flying"]:
                triangle(cell, unit_half, colour, colour)

    def poll(self):
        try:
            kind, payload = self.results.get_nowait()
        except queue.Empty:
            self.root.after(POLL_INTERVAL_MS, self.poll)
            return
        self.button.config(state=tk.NORMAL)
        if kind == "ok":
            self.show_text(payload, f"{self.host}:{self.port}")
        else:
            self.status.config(text=payload)
        self.root.after(POLL_INTERVAL_MS, self.poll)

    def show_text_from_file(self, path):
        try:
            with open(path, encoding="utf-8", errors="replace") as f:
                self.show_text(f.read(), path)
        except OSError as error:
            self.status.config(text=f"Could not read {path}: {error}")

    def show_text(self, text, source=None):
        maps = parse_maps(text)
        if not maps or not any(m["rows"] for m in maps):
            self.maps = []
            self.map_image_cache.clear()
            self.status.config(text="The answer holds no map")
            return
        self.map_image_cache.clear()
        self.maps = maps
        self.draw(maps)
        self.status.config(text=f"{len(maps)} map(s) from {source}" if len(maps) > 1
                           else f"{maps[0]['title'] or 'Map'}: {maps[0]['width']}x{maps[0]['height']}")

    def draw(self, maps):
        self.canvas.delete("all")
        self.images = []
        widest = max(m["width"] for m in maps)
        size = max(1, self.max_cell_size.get())
        self.size = size
        top = 0
        for current in maps:
            top = self.draw_map(current, size, top) + 10
        self.canvas.configure(scrollregion=(0, 0, widest * size, top))

    def draw_map(self, current, size, top):
        """Draws one map with its top edge at y=top; returns the y of its bottom edge."""
        width, height = current["width"], current["height"]
        cache_key = (size, width, height, tuple(current["rows"]))
        image = self.map_image_cache.get(cache_key)
        if image is None:
            image = tk.PhotoImage(width=width, height=height)
            for y, row in enumerate(current["rows"]):
                image.put("{" + " ".join(rgb_hex(COLOURS.get(c, UNKNOWN_COLOUR)) for c in row.ljust(width, ")")) + "}", to=(0, y))
            image = image.zoom(size, size)
            self.map_image_cache[cache_key] = image
        self.images.append(image)
        self.canvas.create_image(0, top, anchor="nw", image=image)

        def mark(cells, colour, shape):
            for cell in cells:
                x, y = cell_to_xy(cell, current["cell_width"] or width)
                if not (0 <= x < width and 0 <= y < height):
                    continue  # also skips the random cell (-1)
                box = (x * size, top + y * size, (x + 1) * size, top + (y + 1) * size)
                if shape == "oval":
                    self.canvas.create_oval(*box, outline=colour, width=2)
                else:
                    self.canvas.create_rectangle(*box, outline=colour, width=1)

        mark(current["fields"], FIELD_COLOUR, "rect")
        mark(current["blooms"], BLOOM_COLOUR, "oval")
        mark(current["start_cells"], START_COLOUR, "oval")
        return top + height * size


def main():
    parser = argparse.ArgumentParser(description="Draw the D2TM map from the game's TCP server.")
    parser.add_argument("address", nargs="?", default="", help="host or host:port (default 127.0.0.1:5700)")
    parser.add_argument("--file", help="draw a saved sample instead of asking the game")
    parser.add_argument("--replay", help="play a saved SUBSCRIBE POSITIONS stream instead of asking the game")
    args = parser.parse_args()
    try:
        parse_address(args.address)
    except ValueError:
        parser.error(f"not a host[:port]: {args.address}")
    root = tk.Tk()
    MapViewer(root, args.address, args.file, args.replay)
    root.mainloop()


if __name__ == "__main__":
    main()
