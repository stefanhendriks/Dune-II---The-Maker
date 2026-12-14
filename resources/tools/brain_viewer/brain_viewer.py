"""Brain viewer for D2TM: shows what a rule based AI brain (ECA rules) is doing.

  brain_viewer.py --player 3             connect to 127.0.0.1:5700 and watch the brain of player 3
  brain_viewer.py host[:port] --player 3 the same for a game on another machine (default port 5700)
  brain_viewer.py --replay brain.txt     play a saved stream (see sample_brain.txt), no network
  brain_viewer.py --file brain.txt       the same as --replay

The game only listens when it is started with -network (or useNetwork = True in settings.ini).
The viewer sends the line
  SUBSCRIBE BRAIN <player>
and the game answers with
  OK SUBSCRIBE BRAIN version=1
and then about every 100 ms one JSON line (one object, no line breaks inside):
  {"v":1,"tick":812,"player":3,"brain":"Sandworm Classic","paused":0,"vars":{"eat_count":2},
   "rules":[{"name":"Hunt","prio":5,"action":"attack_unit","game_rule":false,"weight":1,"cooldown":10,
             "cooldown_max":10,"left":4,"when":true,"fired":false,"blocked":""}]}
  (shown here on several lines)
Every line is the complete state: the viewer replaces what it showed. Lines starting with # are notices and
ignored, so are lines that are not JSON objects and keys the viewer does not know. A line starting with ERROR is
shown as it is and the viewer stops (it does not reconnect); a dropped connection is retried.

Keys of a frame
  v, tick, player, brain, paused (0/1)   the header
  vars     object name -> value          the state variables (defined by the modder, global per brain)
  rules    list of objects               one table row each; the columns are the keys of the objects, so new
                                         rule fields need no change here. For worm rules "when" means "true for at
                                         least one worm"; "blocked" is "", "channel" or "commander"
  Optional, shown when present and "not sent by the game yet" otherwise:
  reads    object function -> value      the blackboard: the game values (read only functions such as money())
  squads   list of objects               one row each, the columns are the keys (only rule brains have squads)
  events   list of {"tick","rule","text"} the "Rules in action" log, newest first; the list replaces the log
                                         (without it the viewer derives an entry for every rule that fired and
                                         keeps the newest 50)
Local variables are not in the feed (the language only has global variables); the panel says so.

The row colours: fired is green, blocked is amber, a rule whose "when" is false is dim.
"""
import argparse
import json
import queue
import socket
import threading
import tkinter as tk
from tkinter import ttk

DEFAULT_HOST = "127.0.0.1"
DEFAULT_PORT = 5700
POLL_INTERVAL_MS = 250  # a table refresh a few times a second is enough
FRAME_INTERVAL_S = 0.5  # replay speed
RECONNECT_DELAY_S = 2
MAX_DERIVED_EVENTS = 50
RULE_COLUMN_ORDER = ["prio", "name", "action", "weight", "cooldown", "cooldown_max", "left", "when", "fired", "blocked"]
NOT_SENT = "(not sent by the game yet)"

BACKGROUND = "#1e2128"
PANEL = "#272b34"
TITLE_BACKGROUND = "#343a46"
TEXT = "#e6e6e6"
DIM = "#8a909c"
ACCENT = "#5aa9e6"
GOOD = "#9ccc65"
BAD = "#e57373"
WARN = "#ffcc66"


def parse_address(text):
    """'host', 'host:port' or '' to (host, port)."""
    if not text:
        return DEFAULT_HOST, DEFAULT_PORT
    host, separator, port = text.rpartition(":")
    if not separator:
        return text, DEFAULT_PORT
    return host or DEFAULT_HOST, int(port)


def parse_line(line):
    """One line of the stream to ('ok', version), ('error', text), ('frame', dict) or None (notice, noise)."""
    line = line.strip()
    if not line or line.startswith("#"):
        return None
    if line.startswith("ERROR"):
        return "error", line
    if line.startswith("OK "):
        parts = line.split()
        if parts[1:3] != ["SUBSCRIBE", "BRAIN"]:
            return None
        versions = [p.partition("=")[2] for p in parts[3:] if p.startswith("version=")]
        return "ok", versions[0] if versions else None
    try:
        frame = json.loads(line)
    except ValueError:
        return None
    return ("frame", frame) if isinstance(frame, dict) else None


def show_value(value):
    """true/false for booleans (not Python's True), nothing for null, the text of anything else."""
    if isinstance(value, bool):
        return "true" if value else "false"
    if value is None:
        return ""
    if isinstance(value, (dict, list)):
        return json.dumps(value, separators=(",", ":"))
    return str(value)


def rule_columns(rules):
    """The keys of the rule objects: the known ones in their usual order, then the others as they appear."""
    keys = []
    for rule in rules:
        for key in rule:
            if key not in keys:
                keys.append(key)
    known = [key for key in RULE_COLUMN_ORDER if key in keys]
    return known + [key for key in keys if key not in known]


def list_columns(rows):
    """The keys of a list of objects in order of first appearance."""
    keys = []
    for row in rows:
        for key in row:
            if key not in keys:
                keys.append(key)
    return keys


def is_fired(rule):
    return rule.get("fired") is True


def rule_tag(rule):
    """Row colour of a rule: fired green, blocked amber, 'when' false dim, else none."""
    if is_fired(rule):
        return "good"
    if rule.get("blocked"):
        return "warn"
    if rule.get("when") is False:
        return "dim"
    return ""


class BrainState:
    """What the window shows. Feed it the lines of the stream; read the fields to draw."""

    def __init__(self):
        self.reset()

    def reset(self):
        self.version = None
        self.player = None
        self.brain = ""
        self.tick = None
        self.paused = False
        self.variables = {}
        self.rules = []
        self.reads = None    # None: the game did not send it
        self.squads = None
        self.events = None   # the events the game sent, newest first; None: derive them
        self.derived = []    # derived events, newest first
        self.last_fired = set()

    def feed(self, line):
        """Handles one line. Returns (changed, error): changed when the window has something new to show,
        error the text of an ERROR answer (else None)."""
        parsed = parse_line(line)
        if parsed is None:
            return False, None
        kind, value = parsed
        if kind == "error":
            return False, value
        if kind == "ok":
            self.reset()
            self.version = value
            return True, None
        self.apply(value)
        return True, None

    def apply(self, frame):
        self.player = frame.get("player", self.player)
        self.brain = frame.get("brain", self.brain)
        self.tick = frame.get("tick", self.tick)
        self.paused = bool(frame.get("paused", 0))
        variables = frame.get("vars")
        self.variables = variables if isinstance(variables, dict) else {}
        rules = frame.get("rules")
        self.rules = [rule for rule in rules if isinstance(rule, dict)] if isinstance(rules, list) else []
        reads = frame.get("reads")
        self.reads = reads if isinstance(reads, dict) else None
        squads = frame.get("squads")
        self.squads = [s for s in squads if isinstance(s, dict)] if isinstance(squads, list) else None
        events = frame.get("events")
        self.events = [e for e in events if isinstance(e, dict)] if isinstance(events, list) else None
        self.derive_events()

    def derive_events(self):
        """An entry for every rule that fired in this frame (once per tick, a repeated frame adds nothing)."""
        fired = {(rule.get("name"), self.tick) for rule in self.rules if is_fired(rule)}
        for rule in self.rules:
            key = (rule.get("name"), self.tick)
            if is_fired(rule) and key not in self.last_fired:
                self.derived.insert(0, {"tick": self.tick, "rule": rule.get("name", "?"),
                                        "text": f"fired: {rule.get('action', '?')}"})
        self.last_fired = fired
        del self.derived[MAX_DERIVED_EVENTS:]

    def log(self):
        """The 'Rules in action' entries, newest first, and whether the game sent them."""
        if self.events is not None:
            return self.events, True
        return self.derived, False


def read_lines(connection, stop):
    """Yields the lines the game sends until the connection closes or stop is set."""
    buffer = b""
    while not stop.is_set():
        try:
            chunk = connection.recv(65536)
        except socket.timeout:
            continue
        if not chunk:
            return
        buffer += chunk
        *complete, buffer = buffer.split(b"\n")
        for line in complete:
            yield line.decode("utf-8", errors="replace").strip()


def stream_worker(host, port, player, lines, stop):
    """Thread: SUBSCRIBE BRAIN <player> and put every line on the queue as ('line', text); trouble as ('status', text).
    An ERROR answer is final: ('error', message) and the thread ends. Other trouble reconnects until stop is set."""
    while not stop.is_set():
        try:
            with socket.create_connection((host, port), timeout=5) as connection:
                connection.sendall(f"SUBSCRIBE BRAIN {player}\n".encode())
                connection.settimeout(1)
                lines.put(("status", f"Connected to {host}:{port}, waiting for the brain of player {player}"))
                for line in read_lines(connection, stop):
                    if line.startswith("ERROR"):
                        lines.put(("error", f"The game at {host}:{port} answered: {line}"))
                        return
                    lines.put(("line", line))
            lines.put(("status", f"Connection to {host}:{port} closed, reconnecting"))
        except OSError as error:
            lines.put(("status", f"{host}:{port}: {error}, retrying (is the game running with -network?)"))
        stop.wait(RECONNECT_DELAY_S)


def replay_worker(path, lines, stop):
    """Thread: play a saved stream over and over, one frame per frame interval."""
    try:
        with open(path, encoding="utf-8", errors="replace") as f:
            saved = [line.strip() for line in f if line.strip()]
    except OSError as error:
        lines.put(("error", f"Could not read {path}: {error}"))
        return
    lines.put(("status", f"Replay of {path}"))
    while not stop.is_set():
        for line in saved:
            lines.put(("line", line))
            if line.startswith("{"):
                stop.wait(FRAME_INTERVAL_S)
        stop.wait(FRAME_INTERVAL_S)  # a file without frames must not spin


class BrainViewer:
    def __init__(self, root, address, player=None, replay_file=None):
        self.root = root
        self.host, self.port = parse_address(address)
        self.state = BrainState()
        self.stream = queue.Queue()
        self.stop = threading.Event()
        self.rule_keys = None
        self.squad_keys = None
        root.title("D2TM brain viewer")
        root.geometry("1280x760")
        root.configure(bg=BACKGROUND)
        self.setup_style()

        header = tk.Frame(root, bg=TITLE_BACKGROUND)
        header.pack(fill=tk.X)
        self.header_text = tk.Label(header, anchor="w", bg=TITLE_BACKGROUND, fg=TEXT, padx=10, pady=8,
                                    font=("Courier", 12, "bold"))
        self.header_text.pack(side=tk.LEFT)
        self.connection_label = tk.Label(header, anchor="e", bg=TITLE_BACKGROUND, fg=DIM, padx=10)
        self.connection_label.pack(side=tk.RIGHT)

        body = tk.Frame(root, bg=BACKGROUND)
        body.pack(fill=tk.BOTH, expand=True, padx=8, pady=8)
        body.columnconfigure(0, weight=2, uniform="side")
        body.columnconfigure(1, weight=5, uniform="side")
        body.rowconfigure(0, weight=1)
        left = tk.Frame(body, bg=BACKGROUND)
        left.grid(row=0, column=0, sticky="nsew", padx=(0, 8))
        right = tk.Frame(body, bg=BACKGROUND)
        right.grid(row=0, column=1, sticky="nsew")

        self.vars_table, self.vars_note = self.panel(left, "Global variables", ("name", "value"), (150, 100))
        self.local_table, self.local_note = self.panel(left, "Local variables", ("name",), (250,))
        self.reads_table, self.reads_note = self.panel(left, "Brain reads", ("function", "value"), (190, 80))
        self.squads_table, self.squads_note = self.panel(left, "Squads", ("id",), (60,))
        self.rules_table, self.rules_note = self.panel(right, "Rules", ("name",), (190,), weight=3)
        self.log_table, self.log_note = self.panel(right, "Rules in action", ("tick", "rule", "text"), (60, 170, 400),
                                                   weight=2)
        self.vars_note.config(text="state variables, global per brain")
        self.reads_note.config(text="game values, read only")
        self.local_note.config(text="none exist today")
        self.fill(self.local_table, [], "(the language has only global variables)")

        root.protocol("WM_DELETE_WINDOW", self.close)
        if replay_file:
            self.start(replay_worker, (replay_file,))
        else:
            self.start(stream_worker, (self.host, self.port, player))
        self.refresh()
        root.after(POLL_INTERVAL_MS, self.poll)

    def setup_style(self):
        style = ttk.Style(self.root)
        style.theme_use("clam")
        style.configure("Brain.Treeview", background=PANEL, fieldbackground=PANEL, foreground=TEXT, borderwidth=0,
                        rowheight=20)
        style.configure("Brain.Treeview.Heading", background=PANEL, foreground=DIM, borderwidth=0, relief="flat")
        style.map("Brain.Treeview", background=[("selected", TITLE_BACKGROUND)])
        style.map("Brain.Treeview.Heading", background=[("active", PANEL)])

    def panel(self, parent, title, columns, widths, weight=1):
        """A titled table; returns (treeview, the label on the right of the title for notes)."""
        frame = tk.Frame(parent, bg=PANEL, highlightbackground=TITLE_BACKGROUND, highlightthickness=1)
        frame.pack(fill=tk.BOTH, expand=True, pady=(0, 8))
        frame.pack_propagate(False)
        frame.configure(height=100 * weight)
        bar = tk.Frame(frame, bg=TITLE_BACKGROUND)
        bar.pack(fill=tk.X)
        tk.Label(bar, text=title, bg=TITLE_BACKGROUND, fg=ACCENT, font=("Courier", 10, "bold"), padx=6).pack(side=tk.LEFT)
        note = tk.Label(bar, bg=TITLE_BACKGROUND, fg=DIM, font=("TkDefaultFont", 8), padx=6)
        note.pack(side=tk.RIGHT)
        table = ttk.Treeview(frame, style="Brain.Treeview", show="headings", selectmode="none")
        scroll = ttk.Scrollbar(frame, orient=tk.VERTICAL, command=table.yview)
        table.configure(yscrollcommand=scroll.set)
        scroll.pack(side=tk.RIGHT, fill=tk.Y)
        table.pack(fill=tk.BOTH, expand=True)
        self.set_columns(table, columns, widths)
        for tag, colour in (("good", GOOD), ("bad", BAD), ("warn", WARN), ("dim", DIM)):
            table.tag_configure(tag, foreground=colour)
        return table, note

    @staticmethod
    def set_columns(table, columns, widths=()):
        table.configure(columns=columns)
        for index, column in enumerate(columns):
            table.heading(column, text=column, anchor="w")
            width = widths[index] if index < len(widths) else 90
            table.column(column, width=width, minwidth=30, anchor="w", stretch=index == len(columns) - 1)

    @staticmethod
    def fill(table, rows, empty_text, tags=None):
        """Replaces all rows; tags is a tag name per row (or None). No rows shows empty_text."""
        table.delete(*table.get_children())
        if not rows:
            table.insert("", tk.END, values=[empty_text], tags=("dim",))
            return
        for index, row in enumerate(rows):
            tag = tags[index] if tags else ""
            table.insert("", tk.END, values=list(row), tags=(tag,) if tag else ())

    def start(self, worker, args):
        threading.Thread(target=worker, args=(*args, self.stream, self.stop), daemon=True).start()

    def close(self):
        self.stop.set()
        self.root.destroy()

    def set_connection(self, text, colour):
        self.connection_label.config(text=text, fg=colour)

    def poll(self):
        """Handles everything that arrived and redraws once."""
        changed = False
        try:
            while True:
                kind, text = self.stream.get_nowait()
                if kind == "status":
                    self.set_connection(text, DIM)
                elif kind == "error":
                    self.set_connection(text, BAD)
                else:
                    line_changed, error = self.state.feed(text)
                    changed = changed or line_changed
                    if error:
                        self.set_connection(error, BAD)
                    elif line_changed:
                        self.set_connection("connected", GOOD)
        except queue.Empty:
            pass
        if changed:
            self.refresh()
        self.root.after(POLL_INTERVAL_MS, self.poll)

    def refresh(self):
        state = self.state
        if state.tick is None:
            self.header_text.config(text="D2TM brain viewer   (no brain yet)")
        else:
            self.header_text.config(text=f"D2TM brain viewer   player {state.player}   brain: {state.brain}   "
                                         f"tick {state.tick}   paused: {'yes' if state.paused else 'no'}")
        rows = [(name, show_value(value)) for name, value in state.variables.items()]
        self.fill(self.vars_table, rows, "(none in this brain)", [self.value_tag(r[1]) for r in rows])
        self.refresh_reads()
        self.refresh_squads()
        self.refresh_rules()
        self.refresh_log()

    @staticmethod
    def value_tag(text):
        return {"true": "good", "false": "bad"}.get(text, "")

    def refresh_reads(self):
        reads = self.state.reads
        if reads is None:
            self.fill(self.reads_table, [], NOT_SENT)
            return
        rows = [(name, show_value(value)) for name, value in reads.items()]
        self.fill(self.reads_table, rows, "(none)", [self.value_tag(r[1]) for r in rows])

    def refresh_squads(self):
        squads = self.state.squads
        if squads is None:
            self.fill(self.squads_table, [], NOT_SENT)
            return
        keys = tuple(list_columns(squads)) or ("id",)
        if keys != self.squad_keys:
            self.squad_keys = keys
            self.set_columns(self.squads_table, keys, (50, 90, 110, 120))
        self.fill(self.squads_table, [[show_value(s.get(k)) for k in keys] for s in squads], "(no squads now)")

    def refresh_rules(self):
        rules = self.state.rules
        keys = tuple(rule_columns(rules)) or ("name",)
        if keys != self.rule_keys:
            self.rule_keys = keys
            self.set_columns(self.rules_table, keys, [{"prio": 50, "name": 190, "action": 160}.get(k, 80) for k in keys])
        self.rules_note.config(text=f"{len(rules)} rules, as the game sends them")
        self.fill(self.rules_table, [[show_value(rule.get(k)) for k in keys] for rule in rules], "(no rules yet)",
                  [rule_tag(rule) for rule in rules])

    def refresh_log(self):
        events, from_game = self.state.log()
        self.log_note.config(text="newest first" if from_game else "newest first, derived from fired rules")
        rows = [(show_value(e.get("tick")), show_value(e.get("rule")), show_value(e.get("text"))) for e in events]
        self.fill(self.log_table, rows, "(nothing happened yet)")


def main():
    parser = argparse.ArgumentParser(description="Show what a D2TM rule based AI brain is doing.")
    parser.add_argument("address", nargs="?", default="", help="host or host:port (default 127.0.0.1:5700)")
    parser.add_argument("--player", type=int, help="the player whose brain to watch (needed without --replay)")
    parser.add_argument("--replay", "--file", dest="replay", help="play a saved brain stream instead of asking the game")
    args = parser.parse_args()
    try:
        parse_address(args.address)
    except ValueError:
        parser.error(f"not a host[:port]: {args.address}")
    if args.replay is None and args.player is None:
        parser.error("--player is needed to watch a game (or use --replay)")
    root = tk.Tk()
    BrainViewer(root, args.address, args.player, args.replay)
    root.mainloop()


if __name__ == "__main__":
    main()
