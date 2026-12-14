"""Log viewer for the nlog.txt of D2TM.

  log_viewer.py                    watch the running game: connect to localhost:5700, send GET_LOG, show the lines as they arrive
  log_viewer.py host[:port]        the same for a game on another machine (default port 5700)
  log_viewer.py path/to/nlog.txt   read a log file, no network

The game only listens when it is started with -network (or useNetwork = True in settings.ini).
The network connection is receive-only: after GET_LOG this tool sends nothing.
"""
import os
import queue
import socket
import sys
import threading
import tkinter as tk
from tkinter import ttk, filedialog, messagebox

DEFAULT_HOST = "localhost"
DEFAULT_PORT = 5700
POLL_INTERVAL_MS = 100
MAX_ROWS = 100000  # a long live session drops the oldest rows past this

BACKGROUND = "#1e2128"
PANEL = "#272b34"
TITLE_BACKGROUND = "#343a46"
TEXT = "#e6e6e6"
DIM = "#8a909c"
ACCENT = "#5aa9e6"
BAD = "#e57373"
WARN = "#ffcc66"


def parse_line(line):
    """One log line (timestamp|level|component|event|message|player|house|x) as a table row, or None to skip it."""
    line = line.strip()
    if not line or line.startswith("\\\\"):
        return None
    if line.startswith("#"):
        # a notice of the game itself, e.g. that lines were dropped because this viewer was too slow
        return ["", "WARN", "NETWORK", "", line.lstrip("# "), "", "", ""]
    parts = line.split('|')
    return (parts + [""] * 8)[:8]


def looks_like_path(text):
    """A mistyped file name should be reported as a missing file, not tried as a host name."""
    return any(c in text for c in "/\\") or text.lower().endswith((".txt", ".log"))


def parse_address(text):
    """'host', 'host:port' or '' to (host, port)."""
    if not text:
        return DEFAULT_HOST, DEFAULT_PORT
    host, separator, port = text.rpartition(":")
    if not separator:
        return text, DEFAULT_PORT
    return host or DEFAULT_HOST, int(port)


def read_log_stream(host, port, lines, status):
    """Thread: connect, send GET_LOG, and put every received line on the queue. Sends nothing else."""
    try:
        with socket.create_connection((host, port), timeout=5) as connection:
            connection.sendall(b"GET_LOG\n")
            connection.settimeout(None)
            status.put(f"Connected to {host}:{port}")
            for line in connection.makefile("r", encoding="utf-8", errors="replace", newline="\n"):
                lines.put(line)
        status.put(f"Disconnected from {host}:{port}")
    except OSError as error:
        status.put(f"Could not read the log from {host}:{port}: {error}")


class LogViewer:
    def __init__(self, root, source=None):
        self.root = root
        self.root.title("D2TM log viewer")
        self.root.geometry("1400x800")
        self.root.configure(bg=BACKGROUND)

        self.all_logs = []  
        self.components_list = ["ALL"]
        self.levels_list = ["ALL", "FATAL", "ERROR", "WARN", "INFO", "DEBUG", "TRACE"]
        
        self.setup_styles()
        self.setup_ui()

        self.stream_lines = queue.Queue()
        self.stream_status = queue.Queue()
        if source is not None and os.path.isfile(source):
            self.load_file(source)
        elif source is not None and looks_like_path(source):
            self.root.title(f"Log viewer - file not found: {source}")
        else:
            self.watch_game(source or "")

    def setup_ui(self):
        header = tk.Frame(self.root, bg=TITLE_BACKGROUND)
        header.pack(fill=tk.X)
        tk.Label(header, text="D2TM log viewer", anchor="w", bg=TITLE_BACKGROUND, fg=TEXT,
                 padx=10, pady=8, font=("Courier", 12, "bold")).pack(side=tk.LEFT)

        # Top Toolbar for Filters
        top_frame = ttk.Frame(self.root, padding="10", style="Log.TFrame")
        top_frame.pack(fill=tk.X, side=tk.TOP)

        # 1. File Loading
        ttk.Button(top_frame, text="Open Log File", command=self.open_file).grid(row=0, column=0, padx=5)

        # 2. Level Filter
        ttk.Label(top_frame, text="Level:").grid(row=0, column=1, padx=5)
        self.level_var = tk.StringVar(value="ALL")
        self.level_combo = ttk.Combobox(top_frame, textvariable=self.level_var, values=self.levels_list, state="readonly", width=10)
        self.level_combo.grid(row=0, column=2, padx=5)
        self.level_combo.bind("<<ComboboxSelected>>", lambda e: self.apply_filter())

        # 3. Component Filter
        ttk.Label(top_frame, text="Component:").grid(row=0, column=3, padx=5)
        self.comp_var = tk.StringVar(value="ALL")
        self.comp_combo = ttk.Combobox(top_frame, textvariable=self.comp_var, values=self.components_list, state="readonly", width=18)
        self.comp_combo.grid(row=0, column=4, padx=5)
        self.comp_combo.bind("<<ComboboxSelected>>", lambda e: self.apply_filter())

        # 4. Event Search
        ttk.Label(top_frame, text="Event Filter:").grid(row=0, column=5, padx=5)
        self.event_search_var = tk.StringVar()
        self.event_search_var.trace_add("write", lambda *args: self.apply_filter())
        ttk.Entry(top_frame, textvariable=self.event_search_var, width=20).grid(row=0, column=6, padx=5)

        # 5. Message Search
        ttk.Label(top_frame, text="Message Filter:").grid(row=0, column=7, padx=5)
        self.msg_search_var = tk.StringVar()
        self.msg_search_var.trace_add("write", lambda *args: self.apply_filter())
        ttk.Entry(top_frame, textvariable=self.msg_search_var, width=20).grid(row=0, column=8, padx=5)

        # Main Table (Treeview)
        self.columns = ("timestamp", "level", "component", "event", "message", "player", "house", "x X")
        table_frame = tk.Frame(self.root, bg=PANEL, highlightbackground=TITLE_BACKGROUND, highlightthickness=1)
        table_frame.pack(fill=tk.BOTH, expand=True, padx=8, pady=(0, 8))
        tk.Label(table_frame, text="Logs", anchor="w", bg=TITLE_BACKGROUND, fg=ACCENT,
             padx=6, font=("Courier", 10, "bold")).pack(fill=tk.X)
        self.tree = ttk.Treeview(table_frame, columns=self.columns, show='headings', style="Log.Treeview")
        self.tree.tag_configure("FATAL", background="#4a2d34", foreground=BAD)
        self.tree.tag_configure("ERROR", foreground=BAD)
        self.tree.tag_configure("WARN", foreground=WARN)
        self.tree.tag_configure("INFO", foreground=TEXT)
        self.tree.tag_configure("DEBUG", foreground=DIM)
        self.tree.tag_configure("TRACE", foreground=DIM)
        
        headers = ["Timestamp", "Level", "Component", "Event", "Message", "Player ID", "House", "x X"]
        widths = [80, 80, 120, 150, 500, 80, 80, 40] 
        
        for col, head, w in zip(self.columns, headers, widths):
            self.tree.heading(col, text=head, command=lambda c=col: self.sort_by(c, False))
            # Align Event and Message to Left (West), others Center
            anchor_point = tk.W if col in ["event", "message"] else tk.CENTER
            self.tree.column(col, width=w, anchor=anchor_point)
        
        # Scrollbars
        v_scroll = ttk.Scrollbar(table_frame, orient=tk.VERTICAL, command=self.tree.yview)
        h_scroll = ttk.Scrollbar(table_frame, orient=tk.HORIZONTAL, command=self.tree.xview)
        self.tree.configure(yscrollcommand=v_scroll.set, xscrollcommand=h_scroll.set)
        
        v_scroll.pack(side=tk.RIGHT, fill=tk.Y)
        h_scroll.pack(side=tk.BOTTOM, fill=tk.X)
        self.tree.pack(fill=tk.BOTH, expand=True)

    def setup_styles(self):
        style = ttk.Style(self.root)
        style.theme_use("clam")
        style.configure("Log.TFrame", background=BACKGROUND)
        style.configure("TLabel", background=BACKGROUND, foreground=DIM)
        style.configure("TButton", background=TITLE_BACKGROUND, foreground=TEXT, borderwidth=0, padding=5)
        style.map("TButton", background=[("active", PANEL)])
        style.configure("TEntry", fieldbackground=PANEL, foreground=TEXT, insertcolor=TEXT)
        style.configure("TCombobox", fieldbackground=PANEL, background=TITLE_BACKGROUND, foreground=TEXT,
                        arrowcolor=TEXT)
        style.map("TCombobox", fieldbackground=[("readonly", PANEL)], foreground=[("readonly", TEXT)])
        self.root.option_add("*TCombobox*Listbox.background", PANEL)
        self.root.option_add("*TCombobox*Listbox.foreground", TEXT)
        self.root.option_add("*TCombobox*Listbox.selectBackground", TITLE_BACKGROUND)
        self.root.option_add("*TCombobox*Listbox.selectForeground", TEXT)
        style.configure("Log.Treeview", background=PANEL, fieldbackground=PANEL, foreground=TEXT, borderwidth=0,
                        rowheight=20)
        style.configure("Log.Treeview.Heading", background=PANEL, foreground=DIM, borderwidth=0, relief="flat")
        style.map("Log.Treeview", background=[("selected", TITLE_BACKGROUND)])
        style.map("Log.Treeview.Heading", background=[("active", PANEL)])

    def open_file(self):
        file_path = filedialog.askopenfilename(filetypes=[("Log files", "*.txt *.log"), ("All files", "*.*")])
        if not file_path: return
        self.load_file(file_path)

    def watch_game(self, address):
        try:
            host, port = parse_address(address)
        except ValueError:
            self.root.title(f"Log viewer - not a host[:port] or an existing file: {address}")
            return
        self.root.title(f"Log viewer - {host}:{port}")
        threading.Thread(target=read_log_stream, args=(host, port, self.stream_lines, self.stream_status), daemon=True).start()
        self.poll_stream()

    def load_file(self, file_path):
        try:
            with open(file_path, "r", encoding="utf-8") as f:
                lines = f.readlines()

            self.all_logs = []
            self.add_rows([row for row in map(parse_line, lines) if row])
            self.root.title(f"Log viewer - {file_path}")
        except Exception as e:
            messagebox.showerror("Error", f"Could not read file: {e}")

    def poll_stream(self):
        """Moves what the network thread received into the table (the table is only touched from this thread)."""
        rows = []
        while True:
            try:
                row = parse_line(self.stream_lines.get_nowait())
            except queue.Empty:
                break
            if row:
                rows.append(row)
        if rows:
            self.add_rows(rows, scroll_to_end=True)
        while True:
            try:
                self.root.title(f"Log viewer - {self.stream_status.get_nowait()}")
            except queue.Empty:
                break
        self.root.after(POLL_INTERVAL_MS, self.poll_stream)

    def add_rows(self, rows, scroll_to_end=False):
        """Adds rows to the log, and to the table when they pass the filters."""
        new_components = {row[2] for row in rows} - set(self.components_list)
        self.all_logs.extend(rows)
        if new_components:
            self.components_list = ["ALL"] + sorted(set(self.components_list[1:]) | new_components)
            self.comp_combo['values'] = self.components_list
        shown = [row for row in rows if self.row_matches(row)]
        for row in shown:
            self.tree.insert("", tk.END, values=row, tags=(row[1],))
        if scroll_to_end and len(self.all_logs) > MAX_ROWS:
            del self.all_logs[:len(self.all_logs) - MAX_ROWS]
            children = self.tree.get_children()
            if len(children) > MAX_ROWS:
                self.tree.delete(*children[:len(children) - MAX_ROWS])
        if scroll_to_end and shown:
            self.tree.yview_moveto(1.0)

    def row_matches(self, row):
        event_q = self.event_search_var.get().lower()
        msg_q = self.msg_search_var.get().lower()
        level_match = (self.level_var.get() == "ALL" or row[1] == self.level_var.get())
        comp_match = (self.comp_var.get() == "ALL" or row[2] == self.comp_var.get())

        # Focused search on Event (index 3) AND Message (index 4)
        event_match = (event_q == "" or event_q in str(row[3]).lower())
        msg_match = (msg_q == "" or msg_q in str(row[4]).lower())
        return level_match and comp_match and event_match and msg_match

    def apply_filter(self):
        self.tree.delete(*self.tree.get_children())

        for row in self.all_logs:
            if self.row_matches(row):
                self.tree.insert("", tk.END, values=row, tags=(row[1],))

    def sort_by(self, col, reverse):
        data = [(self.tree.set(k, col).lower(), k) for k in self.tree.get_children('')]
        data.sort(reverse=reverse)
        for index, (val, k) in enumerate(data):
            self.tree.move(k, '', index)
        self.tree.heading(col, command=lambda: self.sort_by(col, not reverse))

if __name__ == "__main__":
    root = tk.Tk()
    app = LogViewer(root, sys.argv[1] if len(sys.argv) > 1 else None)
    root.mainloop()