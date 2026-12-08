import sys
import os
from datetime import datetime
from collections import deque
from functools import lru_cache
import tkinter as tk
from tkinter import messagebox, filedialog, simpledialog
from PIL import Image

class SpriteEditor:
    # Constants for clarity and maintenance
    PROTECTED_RANGES = [
        (144, 150), (160, 166), (176, 182), (192, 198),
        (208, 214), (224, 230), (240, 246)
    ]
    ZOOM_DEFAULT = 20
    ZOOM_MAX = 25
    ZOOM_MIN = 10
    PALETTE_CELL_SIZE = 20
    SCREEN_SIZE = "1920x1080"
    LAYER_COUNT = 5
    DEFAULT_DRAW_LAYER = 2
    TRANSPARENT_INDEX = 223
    DEFAULT_EMPTY_WIDTH = 64
    DEFAULT_EMPTY_HEIGHT = 64
    TEAM_COLOR_RANGE = range(144, 151)
    # The game palette as RRGGBB, 8 colours per row like the palette panel
    GAME_PALETTE = [tuple(bytes.fromhex(color)) for color in """
        000000 aa00aa 00aaaa 00aa00 55ff55 ffff55 ff5555 aa5500
        aa0000 55ffff 5050ff 0000aa 000000 555555 aaaaaa ffffff
        faffca eaeeba dadeae cacea1 babe95 aeae89 9d9d79 8d8d6d
        7d7d61 717155 65654c 595944 50503c 444434 38382c 303024
        ffd689 f2ca79 eac26d deb661 d6ae59 caa54c c29940 b69138
        ae8930 a18128 997920 8d7118 856910 7d610c 715908 695004
        e60050 d60034 c60020 b6000c a50000 950000 850000 750000
        650000 550000 440000 200c08 614c04 554404 4c3c04 443404
        ffda91 f6ee8d e6f28d c2ea89 a5e289 89de89 85d69d 85ceb2
        81c6c2 81b6c2 7daabe 7d9dba 7d91b6 7985b2 797dae 7d79ae
        d2aa75 de9d18 ff4c91 ff4400 c27d3c ffbe81 eeae71 dea161
        d29555 c28544 b67938 a56d30 956124 89591c 794c14 6d400c
        5d3808 4c3004 402400 301c00 241400 c27d3c ba7538 b67138
        ae6d34 ffd27d ffca6d ffc65d ffbe4c ffba3c ffb62c f2ae24
        eaa520 de9d18 d69514 ca8d10 b67d0c ff9165 e67548 ce5d30
        b64820 9d3810 1c1c14 ffff00 d26500 000065 d6d6ee eaeaf6
        c2c2da 9d9dba 7d7d99 5d5d79 404059 28283c 141428 ffcaa5
        e2b695 caa185 b28d75 997965 816555 695044 503c34 382c24
        d60000 b60000 990000 7d0000 590000 3c0000 200000 55ffff
        50eaff 50d6ff 50c2ff 71ceff 95daff b6e6ff daf2ff ffffff
        5079d6 3455b6 283c99 18207d 080c59 04043c 000020 343448
        5050ff 4848ee 3c3cde 3434d2 2c2cc2 2828b6 202034 080814
        4cd64c 38b638 249924 187d18 0c590c 043c04 002000 241c14
        208d20 50ee50 146d14 001000 5099ea 505d95 5079d6 ffffff
        d67910 b66108 994c04 793c04 5d2800 3c1800 200c00 b24c38
        8d2c0c 751804 5d0800 893c1c 7171a1 696d99 61658d 5d5d85
        f269f2 ce48ce aa30aa 891889 650c65 400040 200020 d27930
        c66d28 ba5d20 aa4818 993810 8d2c0c ffffff ffffff 000000
        d69500 b67d00 996900 7d5000 593800 3c2400 201000 fa0000
        ffffff b2b2c6 7d7d99 555579 303050 141428 ffd689 ff00ff
        d68561 c27555 ae6948 99593c 854c30 714028 5d3420 4c2818
        381c10 241008 140804 d27965 e69175 c69179 ae6948 ffffff
    """.split()]

    def __init__(self, root, image_path=None):
        self.root = root
        self.root.geometry(self.SCREEN_SIZE)

        self.image_path = image_path or "untitled.png"
        self.image_abs_path = self._resolve_absolute_path(self.image_path)
        self.image = None
        self.width = 0
        self.height = 0
        self.zoom = self.ZOOM_DEFAULT
        self.zoom_var = tk.IntVar(value=self.ZOOM_DEFAULT) # Variable pour le slider de zoom
        self.current_color_index = 1
        self.selected_cells = set()
        self.undo_stack = []
        self.redo_stack = []
        self.current_undo_data = None
        self.has_unsaved_changes = False
        self.layers = []
        self.layer_name_buttons = []
        self.layer_display_vars = []
        self.active_layer_index = self.DEFAULT_DRAW_LAYER - 1
        self.layer_undo_stacks = []
        self.layer_redo_stacks = []
        self.copied_layer_index = None

        if image_path:
            if not self.load_image(image_path):
                sys.exit(1)
        else:
            self._initialize_empty_document()
        
        self.setup_ui()
        self.root.protocol("WM_DELETE_WINDOW", self.on_exit)
        self.draw_sprite()
        self.draw_palette()
        self._update_rgb_entries()

    def _initialize_empty_document(self):
        """Initialize an empty document with transparent layers and the game palette."""
        empty_image = Image.new('P', (self.DEFAULT_EMPTY_WIDTH, self.DEFAULT_EMPTY_HEIGHT), color=self.TRANSPARENT_INDEX)
        empty_image.putpalette(self._flat_game_palette())

        self.width, self.height = empty_image.size
        self._initialize_layers(empty_image)
        self.root.title("D2TM Sprite Editor - empty")
        self.selected_cells.clear()
        self.current_undo_data = None
        self.has_unsaved_changes = False

    def load_image(self, image_path):
        """Load an image and renumber it to the game palette."""
        try:
            if not image_path.lower().endswith('.png'):
                messagebox.showerror("Error", "This program only supports PNG files.")
                return False

            image = self._read_png(image_path)
        except Exception as e:
            messagebox.showerror("Error", f"Unable to open image: {e}")
            return False

        self.image_path = image_path
        self.image_abs_path = self._resolve_absolute_path(image_path)
        self.width, self.height = image.size
        self._initialize_layers(image)
        self.root.title(f"D2TM Sprite Editor - {self.image_path}")
        self.selected_cells.clear()
        self.current_undo_data = None
        self.has_unsaved_changes = False
        return True

    def _flat_game_palette(self):
        """Game palette as the [R,G,B, R,G,B, ...] list PIL expects."""
        return [value for color in self.GAME_PALETTE for value in color]

    def _game_palette_index(self, index, rgb, approximated):
        """Game palette index for one opaque pixel. index is its index in the file, or None."""
        if index is not None and self.GAME_PALETTE[index] == rgb:
            return index

        match, is_exact = self._match_color(rgb)
        if not is_exact:
            approximated[rgb] = match
        return match

    @lru_cache(maxsize=None)
    def _match_color(self, rgb):
        """Return (game palette index, is exact) for a colour, searched once per colour."""
        usable = [i for i in range(256) if i not in (0, self.TRANSPARENT_INDEX)]
        exact = [i for i in usable if self.GAME_PALETTE[i] == rgb]
        if exact:
            return min(exact, key=lambda i: (i not in self.TEAM_COLOR_RANGE, self._is_index_protected(i))), True

        nearest = min(
            (i for i in usable if not self._is_index_protected(i)),
            key=lambda i: sum((a - b) ** 2 for a, b in zip(self.GAME_PALETTE[i], rgb))
        )
        return nearest, False

    def _report_approximated(self, approximated):
        """Tell the user which colours are not in the game palette."""
        if not approximated:
            return

        lines = [f"RGB {rgb} -> index {i} {self.GAME_PALETTE[i]}" for rgb, i in approximated.items()]
        if len(lines) > 20:
            lines = lines[:20] + [f"... and {len(lines) - 20} more"]
        messagebox.showinfo(
            "Colours approximated",
            "Not in the game palette, nearest colour used:\n\n" + "\n".join(lines)
        )

    def _read_png(self, path):
        """Read a PNG as an image using the game palette."""
        source = Image.open(path)
        rgba = source.convert('RGBA')
        image = Image.new('P', source.size, color=self.TRANSPARENT_INDEX)
        image.putpalette(self._flat_game_palette())
        approximated = {}

        for y in range(source.height):
            for x in range(source.width):
                red, green, blue, alpha = rgba.getpixel((x, y))
                if alpha < 128:
                    continue

                index = source.getpixel((x, y)) if source.mode == 'P' else None
                # An opaque pixel must not become transparent when the file uses another index for that
                if index == self.TRANSPARENT_INDEX and "transparency" in source.info:
                    index = None
                image.putpixel((x, y), self._game_palette_index(index, (red, green, blue), approximated))

        self._report_approximated(approximated)
        return image

    def _initialize_layers(self, loaded_image):
        """Set up LAYER_COUNT layers with the default draw layer initialized from the loaded image."""
        self.layers = [self._create_blank_layer(loaded_image) for _ in range(self.LAYER_COUNT)]
        self.layers[self.DEFAULT_DRAW_LAYER - 1] = loaded_image
        self.layer_undo_stacks = [[] for _ in range(self.LAYER_COUNT)]
        self.layer_redo_stacks = [[] for _ in range(self.LAYER_COUNT)]
        self._set_active_layer(self.DEFAULT_DRAW_LAYER - 1, refresh_ui=False)

    def _create_blank_layer(self, source_image):
        """Create a blank palette layer matching source dimensions/palette."""
        blank = Image.new('P', source_image.size, color=self.TRANSPARENT_INDEX)
        blank.putpalette(source_image.getpalette())
        return blank

    def _set_active_layer(self, layer_index, refresh_ui=True):
        """Switch active drawing layer and bind layer-local undo/redo stacks."""
        if not (0 <= layer_index < self.LAYER_COUNT):
            return

        # Close a running stroke on its own layer, and continue it on the new one
        if self.current_undo_data is not None:
            self.on_sprite_release(None)
            self.current_undo_data = {}

        self.active_layer_index = layer_index
        self.image = self.layers[layer_index]
        self.undo_stack = self.layer_undo_stacks[layer_index]
        self.redo_stack = self.layer_redo_stacks[layer_index]

        if refresh_ui:
            self._refresh_layer_buttons()
            self.draw_sprite()

    def _refresh_layer_buttons(self):
        """Highlight active layer name button."""
        for index, button in enumerate(self.layer_name_buttons):
            if index == self.active_layer_index:
                button.config(relief=tk.SUNKEN)
            else:
                button.config(relief=tk.RAISED)

    def _is_layer_visible(self, layer_index):
        """Return whether the given layer is currently visible."""
        if not self.layer_display_vars:
            return True
        return bool(self.layer_display_vars[layer_index].get())

    def _composited_pixel_index(self, x, y):
        """Return final visible pixel index from top-most visible non-transparent layer."""
        for layer_index in range(self.LAYER_COUNT - 1, -1, -1):
            if not self._is_layer_visible(layer_index):
                continue

            color_index = self.layers[layer_index].getpixel((x, y))
            if color_index != self.TRANSPARENT_INDEX:
                return color_index

        return self.TRANSPARENT_INDEX

    def _on_layer_display_toggle(self):
        """Refresh sprite preview when layer visibility changes."""
        self.draw_sprite()

    def _copy_layer_to_memory(self, layer_index):
        """Store one layer index as source for layer paste operation."""
        if 0 <= layer_index < self.LAYER_COUNT:
            self.copied_layer_index = layer_index

    def _paste_memory_to_layer(self, target_layer_index):
        """Paste remembered layer into target layer by full overwrite."""
        if self.copied_layer_index is None:
            return
        if not (0 <= target_layer_index < self.LAYER_COUNT):
            return

        self._overwrite_layer(self.layers[self.copied_layer_index], target_layer_index)

    def _overwrite_layer(self, source_layer, target_layer_index):
        """Replace all pixels of one layer, as one undo step."""
        target_layer = self.layers[target_layer_index]
        changes = {}

        for y in range(self.height):
            for x in range(self.width):
                source_index = source_layer.getpixel((x, y))
                target_index = target_layer.getpixel((x, y))
                if source_index != target_index:
                    changes[(x, y)] = target_index
                    target_layer.putpixel((x, y), source_index)

        if changes:
            self.layer_undo_stacks[target_layer_index].append(changes)
            self.layer_redo_stacks[target_layer_index].clear()
            self._mark_dirty()
            self.draw_sprite()

    def _reset_layer_to_transparent(self, target_layer_index):
        """Reset all pixels of one layer to the transparent index."""
        if not (0 <= target_layer_index < self.LAYER_COUNT):
            return

        target_layer = self.layers[target_layer_index]
        changes = {}

        for y in range(self.height):
            for x in range(self.width):
                previous_index = target_layer.getpixel((x, y))
                if previous_index != self.TRANSPARENT_INDEX:
                    changes[(x, y)] = previous_index
                    target_layer.putpixel((x, y), self.TRANSPARENT_INDEX)

        if changes:
            self.layer_undo_stacks[target_layer_index].append(changes)
            self.layer_redo_stacks[target_layer_index].clear()
            self._mark_dirty()
            self.draw_sprite()

    def _swap_layers(self, before_layer_index, after_layer_index):
        """Swap two full layers, including their undo/redo history and visibility."""
        if before_layer_index == after_layer_index:
            return
        if not (0 <= before_layer_index < self.LAYER_COUNT):
            return
        if not (0 <= after_layer_index < self.LAYER_COUNT):
            return

        self.layers[before_layer_index], self.layers[after_layer_index] = self.layers[after_layer_index], self.layers[before_layer_index]
        self.layer_undo_stacks[before_layer_index], self.layer_undo_stacks[after_layer_index] = self.layer_undo_stacks[after_layer_index], self.layer_undo_stacks[before_layer_index]
        self.layer_redo_stacks[before_layer_index], self.layer_redo_stacks[after_layer_index] = self.layer_redo_stacks[after_layer_index], self.layer_redo_stacks[before_layer_index]

        before_visible = self.layer_display_vars[before_layer_index].get()
        after_visible = self.layer_display_vars[after_layer_index].get()
        self.layer_display_vars[before_layer_index].set(after_visible)
        self.layer_display_vars[after_layer_index].set(before_visible)

        self._set_active_layer(self.active_layer_index)
        self.draw_sprite()

    def _open_single_layer_dialog(self, title, action_text, on_select):
        """Open a dialog with buttons 1..N and call on_select(layer_index)."""
        dialog = tk.Toplevel(self.root)
        dialog.title(title)
        dialog.resizable(False, False)
        dialog.transient(self.root)

        dialog.update_idletasks()
        try:
            dialog.wait_visibility()
            dialog.grab_set()
        except tk.TclError:
            pass

        frame = tk.Frame(dialog, padx=12, pady=12)
        frame.pack(fill=tk.BOTH, expand=True)

        tk.Label(frame, text=action_text).pack(anchor="w", pady=(0, 8))

        buttons_row = tk.Frame(frame)
        buttons_row.pack(anchor="w")

        for layer_number in range(1, self.LAYER_COUNT + 1):
            layer_index = layer_number - 1

            def choose_layer(idx=layer_index):
                on_select(idx)
                dialog.destroy()

            tk.Button(buttons_row, text=str(layer_number), width=4, command=choose_layer).pack(side=tk.LEFT, padx=(0, 6))

        tk.Button(frame, text="Cancel", command=dialog.destroy).pack(anchor="e", pady=(12, 0))

    def _open_copy_layer_dialog(self):
        """Choose source layer to store in copy memory."""
        self._open_single_layer_dialog("Layer Copy", "Choose source layer:", self._copy_layer_to_memory)

    def _open_paste_layer_dialog(self):
        """Choose target layer to overwrite with the copied layer."""
        self._open_single_layer_dialog("Layer Paste", "Choose target layer:", self._paste_memory_to_layer)

    def _open_reset_layer_dialog(self):
        """Choose target layer to reset to transparent."""
        self._open_single_layer_dialog("Layer Reset", "Choose layer to reset:", self._reset_layer_to_transparent)

    def _open_import_layer_dialog(self):
        """Choose a PNG, or one layer of a layer file, to put into one layer."""
        self._ensure_valid_working_directory()

        path = filedialog.askopenfilename(
            title="Import into layer",
            initialdir=self._get_dialog_initial_dir(),
            filetypes=[("PNG or DSP", "*.png *.dsp")]
        )
        if not path:
            return

        is_layer_file = path.lower().endswith('.dsp')
        if is_layer_file:
            file_layers = self.load_layers(import_path=path)
            if not file_layers:
                return
        else:
            try:
                file_layers = [self._read_png(path)]
            except Exception as e:
                messagebox.showerror("Error", f"Unable to open image: {e}")
                return

        width, height = file_layers[0].size
        if (width, height) != (self.width, self.height):
            messagebox.showerror(
                "Error",
                f"Size differs: the file is {width}x{height}, this sprite is {self.width}x{self.height}."
            )
            return

        def choose_target(source_layer):
            def import_into(target_layer_index):
                self._overwrite_layer(source_layer, target_layer_index)
                # Undo works on the active layer
                self._set_active_layer(target_layer_index)

            self._open_single_layer_dialog("Layer Import", "Choose target layer:", import_into)

        if is_layer_file:
            # after() lets the first dialog close before the next one opens
            self._open_single_layer_dialog(
                "Layer Import",
                "Choose layer of the file:",
                lambda idx: self.root.after(0, choose_target, file_layers[idx])
            )
        else:
            choose_target(file_layers[0])

    def _open_change_layers_dialog(self):
        """Choose Before/After layers and swap them."""
        dialog = tk.Toplevel(self.root)
        dialog.title("Layer Change")
        dialog.resizable(False, False)
        dialog.transient(self.root)

        dialog.update_idletasks()
        try:
            dialog.wait_visibility()
            dialog.grab_set()
        except tk.TclError:
            pass

        before_var = tk.IntVar(value=1)
        after_var = tk.IntVar(value=1)
        before_buttons = []
        after_buttons = []

        def refresh_choice_buttons():
            for button, layer_number in before_buttons:
                button.config(relief=tk.SUNKEN if before_var.get() == layer_number else tk.RAISED)
            for button, layer_number in after_buttons:
                button.config(relief=tk.SUNKEN if after_var.get() == layer_number else tk.RAISED)

        def set_before(layer_number):
            before_var.set(layer_number)
            refresh_choice_buttons()

        def set_after(layer_number):
            after_var.set(layer_number)
            refresh_choice_buttons()

        frame = tk.Frame(dialog, padx=12, pady=12)
        frame.pack(fill=tk.BOTH, expand=True)

        before_row = tk.Frame(frame)
        before_row.pack(anchor="w", pady=(0, 8))
        tk.Label(before_row, text="Before").pack(side=tk.LEFT, padx=(0, 8))
        for layer_number in range(1, self.LAYER_COUNT + 1):
            button = tk.Button(before_row, text=str(layer_number), width=4, command=lambda n=layer_number: set_before(n))
            button.pack(side=tk.LEFT, padx=(0, 6))
            before_buttons.append((button, layer_number))

        after_row = tk.Frame(frame)
        after_row.pack(anchor="w")
        tk.Label(after_row, text="After ").pack(side=tk.LEFT, padx=(0, 8))
        for layer_number in range(1, self.LAYER_COUNT + 1):
            button = tk.Button(after_row, text=str(layer_number), width=4, command=lambda n=layer_number: set_after(n))
            button.pack(side=tk.LEFT, padx=(0, 6))
            after_buttons.append((button, layer_number))

        refresh_choice_buttons()

        actions = tk.Frame(frame)
        actions.pack(fill=tk.X, pady=(12, 0))

        def apply_change():
            before_idx = before_var.get() - 1
            after_idx = after_var.get() - 1
            self._swap_layers(before_idx, after_idx)
            dialog.destroy()

        tk.Button(actions, text="Apply", command=apply_change).pack(side=tk.LEFT)
        tk.Button(actions, text="Cancel", command=dialog.destroy).pack(side=tk.LEFT, padx=(8, 0))

    def _on_layer_shortcut(self, event):
        """Copy selection to target layer or switch layer when no selection."""
        layer_number = None
        if event.char and event.char.isdigit():
            layer_number = int(event.char)
        elif event.keysym.startswith("KP_"):
            numpad_digit = event.keysym.replace("KP_", "")
            if numpad_digit.isdigit():
                layer_number = int(numpad_digit)

        if layer_number is None:
            return

        layer_index = layer_number - 1
        if 0 <= layer_index < self.LAYER_COUNT:
            if self.selected_cells:
                self._copy_selection_to_layer(layer_index)
            else:
                self._set_active_layer(layer_index)

    def _copy_selection_to_layer(self, target_layer_index):
        """Copy selected pixels from active layer to target layer."""
        if target_layer_index == self.active_layer_index:
            return

        source_layer = self.layers[self.active_layer_index]
        target_layer = self.layers[target_layer_index]
        changes = {}

        for x, y in self.selected_cells:
            if not (0 <= x < self.width and 0 <= y < self.height):
                continue

            source_index = source_layer.getpixel((x, y))
            target_index = target_layer.getpixel((x, y))
            if source_index != target_index:
                changes[(x, y)] = target_index
                target_layer.putpixel((x, y), source_index)

        if changes:
            self.layer_undo_stacks[target_layer_index].append(changes)
            self.layer_redo_stacks[target_layer_index].clear()
            self._mark_dirty()
            self.draw_sprite()

    def _resolve_absolute_path(self, path):
        """Resolve to an absolute path without relying on a valid current directory."""
        if os.path.isabs(path):
            return os.path.normpath(path)

        try:
            base_dir = os.getcwd()
        except FileNotFoundError:
            base_dir = os.path.dirname(os.path.realpath(__file__))

        return os.path.normpath(os.path.join(base_dir, path))

    def setup_ui(self):
        """Initializes the user interface."""
        self.create_menus()

        self.main_frame = tk.Frame(self.root)
        self.main_frame.pack(fill=tk.BOTH, expand=True, padx=10, pady=10)

        # Left area: Canvas for the Sprite
        left_frame = tk.Frame(self.main_frame)
        left_frame.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)
        tk.Label(left_frame, text=f"Sprite: {os.path.basename(self.image_path)}").pack()

        # Container for the Canvas and its scroll bars
        canvas_container = tk.Frame(left_frame)
        canvas_container.pack(fill=tk.BOTH, expand=True, padx=5, pady=5)
        
        self.v_scroll = tk.Scrollbar(canvas_container, orient=tk.VERTICAL)
        self.v_scroll.pack(side=tk.RIGHT, fill=tk.Y)
        self.h_scroll = tk.Scrollbar(canvas_container, orient=tk.HORIZONTAL)
        self.h_scroll.pack(side=tk.BOTTOM, fill=tk.X)

        self.sprite_canvas = tk.Canvas(
            canvas_container, 
            bg="#222222",
            xscrollcommand=self.h_scroll.set,
            yscrollcommand=self.v_scroll.set
        )
        self.sprite_canvas.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)
        
        # Define the total scroll area from the start
        self.sprite_canvas.config(scrollregion=(0, 0, self.width * self.zoom, self.height * self.zoom))

        self.h_scroll.config(command=self.on_scroll_h)
        self.v_scroll.config(command=self.on_scroll_v)
        self.sprite_canvas.bind("<Configure>", lambda e: self.draw_sprite())

        self.sprite_canvas.bind("<Button-1>", self.on_sprite_press)
        self.sprite_canvas.bind("<B1-Motion>", self.on_sprite_click)
        self.sprite_canvas.bind("<ButtonRelease-1>", self.on_sprite_release)
        self.sprite_canvas.bind("<Button-3>", self.on_sprite_right_click)
        self.sprite_canvas.bind("<MouseWheel>", self.on_mouse_wheel)
        self.sprite_canvas.bind("<Button-4>", self.on_mouse_wheel)
        self.sprite_canvas.bind("<Button-5>", self.on_mouse_wheel)
        
        self.root.bind("<Control-z>", self.undo)
        self.root.bind("<Control-y>", self.redo)
        self.root.bind("<Escape>", self.clear_selection)
        self.root.bind("<KeyPress-1>", self._on_layer_shortcut)
        self.root.bind("<KeyPress-2>", self._on_layer_shortcut)
        self.root.bind("<KeyPress-3>", self._on_layer_shortcut)
        self.root.bind("<KeyPress-4>", self._on_layer_shortcut)
        self.root.bind("<KeyPress-5>", self._on_layer_shortcut)
        self.root.bind("<KeyPress-KP_1>", self._on_layer_shortcut)
        self.root.bind("<KeyPress-KP_2>", self._on_layer_shortcut)
        self.root.bind("<KeyPress-KP_3>", self._on_layer_shortcut)
        self.root.bind("<KeyPress-KP_4>", self._on_layer_shortcut)
        self.root.bind("<KeyPress-KP_5>", self._on_layer_shortcut)

        # Right Zone : Palette
        right_frame = tk.Frame(self.main_frame)
        right_frame.pack(side=tk.RIGHT, fill=tk.Y, padx=10)
        
        self.selected_label = tk.Label(right_frame, text=f"Index selected : {self.current_color_index}")
        self.selected_label.pack(pady=(0, 6))
        
        self.palette_canvas = tk.Canvas(right_frame, width=8 * self.PALETTE_CELL_SIZE, height=32 * self.PALETTE_CELL_SIZE, bg="white")
        self.palette_canvas.pack()
        self.palette_canvas.bind("<Button-1>", self.on_palette_click)
        self.palette_canvas.bind("<Button-3>", self.on_palette_right_click)

        # Zoom control
        zoom_frame = tk.Frame(right_frame)
        zoom_frame.pack(pady=5)
        tk.Label(zoom_frame, text="Zoom:").pack(side=tk.LEFT)
        self.zoom_slider = tk.Scale(
            zoom_frame,
            from_=self.ZOOM_MIN, to=self.ZOOM_MAX, orient=tk.HORIZONTAL,
            variable=self.zoom_var,
            command=self.on_zoom_change,
            resolution=1
        )
        self.zoom_slider.pack(side=tk.LEFT, padx=5)

        self._create_layers_panel(right_frame)
        self._refresh_layer_buttons()

    def _create_layers_panel(self, parent):
        """Display layer controls and allow switching active drawing layer."""
        layers_frame = tk.LabelFrame(parent, text="")
        layers_frame.pack(fill=tk.X, pady=(12, 0))

        header = tk.Frame(layers_frame)
        header.pack(fill=tk.X, padx=6, pady=(6, 4))
        tk.Label(header, text="Name", width=9, anchor="w").pack(side=tk.LEFT)
        tk.Label(header, text="Copy", width=5).pack(side=tk.LEFT)
        tk.Label(header, text="Paste", width=5).pack(side=tk.LEFT)
        tk.Label(header, text="Reset", width=5).pack(side=tk.LEFT)
        tk.Label(header, text="Display", width=8, anchor="w").pack(side=tk.LEFT, padx=(4, 0))

        self.layer_display_vars = []
        self.layer_name_buttons = []

        for layer_number in range(1, self.LAYER_COUNT + 1):
            row = tk.Frame(layers_frame)
            row.pack(fill=tk.X, padx=6, pady=2)

            layer_index = layer_number - 1
            layer_button = tk.Button(row, text=str(layer_number), width=6, command=lambda idx=layer_index: self._set_active_layer(idx))
            layer_button.pack(side=tk.LEFT)
            self.layer_name_buttons.append(layer_button)
            tk.Button(row, text="C", width=3, command=lambda idx=layer_index: self._copy_layer_to_memory(idx)).pack(side=tk.LEFT)
            tk.Button(row, text="P", width=3, command=lambda idx=layer_index: self._paste_memory_to_layer(idx)).pack(side=tk.LEFT, padx=(2, 0))
            tk.Button(row, text="R", width=3, command=lambda idx=layer_index: self._reset_layer_to_transparent(idx)).pack(side=tk.LEFT, padx=(2, 0))

            display_var = tk.BooleanVar(value=True)
            self.layer_display_vars.append(display_var)
            tk.Checkbutton(row, text="", variable=display_var, command=self._on_layer_display_toggle).pack(side=tk.LEFT, padx=(18, 0))

    def create_menus(self):
        """Create the top menu bar."""
        menu_bar = tk.Menu(self.root)

        file_menu = tk.Menu(menu_bar, tearoff=0)
        file_menu.add_command(label="Open...", command=self.open_image_dialog)
        file_menu.add_command(label="Save...", command=self.save_image)
        file_menu.add_separator()
        file_menu.add_command(label="save_layers", command=self.save_layers)
        file_menu.add_command(label="load_layers", command=self.load_layers)
        file_menu.add_separator()
        file_menu.add_command(label="Quit", command=self.on_exit)
        menu_bar.add_cascade(label="File", menu=file_menu)

        edit_menu = tk.Menu(menu_bar, tearoff=0)
        edit_menu.add_command(label="Undo", command=self.undo, accelerator="Ctrl+Z")
        edit_menu.add_command(label="Redo", command=self.redo, accelerator="Ctrl+Y")
        menu_bar.add_cascade(label="Edit", menu=edit_menu)

        palette_menu = tk.Menu(menu_bar, tearoff=0)
        palette_menu.add_command(label="Edit color...", command=self.edit_palette_color_by_index_dialog)
        palette_menu.add_command(label="Replace color...", command=self.replace_index_dialog)
        palette_menu.add_command(label="Swap palette indexes...", command=self.swap_index_dialog)
        palette_menu.add_command(label="Select pixels by color...", command=self.select_pixels_by_color_dialog)
        menu_bar.add_cascade(label="Palette", menu=palette_menu)

        layer_menu = tk.Menu(menu_bar, tearoff=0)
        layer_menu.add_command(label="Copy...", command=self._open_copy_layer_dialog)
        layer_menu.add_command(label="Paste...", command=self._open_paste_layer_dialog)
        layer_menu.add_command(label="Reset...", command=self._open_reset_layer_dialog)
        layer_menu.add_command(label="Import...", command=self._open_import_layer_dialog)
        layer_menu.add_separator()
        layer_menu.add_command(label="Change...", command=self._open_change_layers_dialog)
        menu_bar.add_cascade(label="Layer", menu=layer_menu)

        self.root.config(menu=menu_bar)

    def open_image_dialog(self):
        """Open a PNG file and refresh the editor state."""
        if not self._confirm_save_if_needed("opening another file"):
            return

        self._ensure_valid_working_directory()

        path = filedialog.askopenfilename(
            title="Select a PNG sprite",
            initialdir=self._get_dialog_initial_dir(),
            filetypes=[("PNG", "*.png")]
        )
        if not path:
            return

        if not self.load_image(path):
            return

        self.sprite_canvas.config(scrollregion=(0, 0, self.width * self.zoom, self.height * self.zoom))
        self.draw_sprite()
        self.draw_palette()
        self._update_rgb_entries()

    def _mark_dirty(self):
        """Mark document as modified."""
        self.has_unsaved_changes = True

    def _confirm_save_if_needed(self, action_text):
        """Ask to save if there are unsaved edits. Returns True if action can continue."""
        if not self.has_unsaved_changes:
            return True

        answer = messagebox.askyesnocancel(
            "Unsaved changes",
            f"You have unsaved changes. Save before {action_text}?"
        )
        if answer is None:
            return False
        if answer:
            return self.save_image()
        return True

    def on_exit(self):
        """Close the application with unsaved-changes protection."""
        if self._confirm_save_if_needed("quitting"):
            self.root.destroy()

    def _get_dialog_initial_dir(self):
        """Return a stable existing directory for file dialogs."""
        image_dir = os.path.dirname(self.image_abs_path)
        if os.path.isdir(image_dir):
            return image_dir
        return os.path.dirname(os.path.realpath(__file__))

    def _ensure_valid_working_directory(self):
        """Guarantee cwd exists before invoking Tk file dialogs."""
        try:
            os.getcwd()
            return
        except FileNotFoundError:
            pass

        fallback_dir = self._get_dialog_initial_dir()
        os.chdir(fallback_dir)

    def _get_color_from_palette(self, index):
        """Retrieves the hexadecimal colour from the PIL palette."""
        palette = self.image.getpalette() # Liste [R,G,B, R,G,B, ...]
        if not palette: return "#000000"
        r = palette[index * 3]
        g = palette[index * 3 + 1]
        b = palette[index * 3 + 2]
        return f'#{r:02x}{g:02x}{b:02x}'

    def _draw_pixel_to_canvas(self, canvas, grid_x, grid_y, size, index, tag, outline="#111111"):
        """Draw a pixel (simple rectangle or special pattern for index 223)."""
        x1, y1 = grid_x * size, grid_y * size
        x2, y2 = x1 + size, y1 + size
        
        if index == 223:
            # Motif de transparence : gris clair avec une croix grise (pour index 223 et 0)
            canvas.create_rectangle(x1, y1, x2, y2, fill="#D3D3D3", outline=outline, tags=tag)
            canvas.create_line(x1, y1, x2, y2, fill="#808080", tags=tag)
            canvas.create_line(x1, y2, x2, y1, fill="#808080", tags=tag)
        elif index == 0:
            # Motif de transparence : gris clair avec une croix grise (pour index 223 et 0)
            canvas.create_rectangle(x1, y1, x2, y2, fill="#000000", outline=outline, tags=tag)
            canvas.create_line(x1, y1, x2, y2, fill="#AAAAAA", tags=tag)
            canvas.create_line(x1, y2, x2, y1, fill="#AAAAAA", tags=tag)
        else:
            color = self._get_color_from_palette(index)
            canvas.create_rectangle(x1, y1, x2, y2, fill=color, outline=outline, tags=tag)

    def _draw_selection_border(self, x, y):
        """Draw selection border for one sprite cell."""
        x1, y1 = x * self.zoom, y * self.zoom
        x2, y2 = x1 + self.zoom, y1 + self.zoom
        self.sprite_canvas.create_rectangle(
            x1,
            y1,
            x2,
            y2,
            outline="#00ffff",
            width=2,
            tags=f"selection_{x}_{y}"
        )

    def _is_shift_pressed(self, event):
        """Return True when SHIFT is held during a mouse event."""
        return bool(event.state & 0x0001)

    def _is_ctrl_pressed(self, event):
        """Return True when CTRL is held during a mouse event."""
        return bool(event.state & 0x0004)

    def select_connected_cells(self, start_x, start_y):
        """Select all 8-connected cells sharing the same palette index."""
        if not (0 <= start_x < self.width and 0 <= start_y < self.height):
            return

        target_index = self.image.getpixel((start_x, start_y))
        queue = deque([(start_x, start_y)])
        visited = {(start_x, start_y)}
        added = False

        while queue:
            x, y = queue.popleft()
            if self.image.getpixel((x, y)) != target_index:
                continue

            if (x, y) not in self.selected_cells:
                self.selected_cells.add((x, y))
                added = True

            for dy in (-1, 0, 1):
                for dx in (-1, 0, 1):
                    if dx == 0 and dy == 0:
                        continue

                    nx, ny = x + dx, y + dy
                    if 0 <= nx < self.width and 0 <= ny < self.height and (nx, ny) not in visited:
                        visited.add((nx, ny))
                        queue.append((nx, ny))

        if added:
            self.draw_sprite()

    def select_all_cells_with_index(self, index):
        """Select all cells in the sprite matching one palette index."""
        added = False
        pixels = self.image.load()

        for y in range(self.height):
            for x in range(self.width):
                if pixels[x, y] == index and (x, y) not in self.selected_cells:
                    self.selected_cells.add((x, y))
                    added = True

        if added:
            self.draw_sprite()

    def clear_selection(self, event=None):
        """Clear all selected cells and redraw the sprite."""
        if self.selected_cells:
            self.selected_cells.clear()
            self.draw_sprite()

    def on_scroll_h(self, *args):
        """Manage horizontal scrolling and redraw visible pixels."""
        self.sprite_canvas.xview(*args)
        self.draw_sprite()

    def on_zoom_change(self, val):
        """Update zoom level and redraw the sprite."""
        self.zoom = int(val)
        # Mettre à jour la scrollregion avec le nouveau zoom
        self.sprite_canvas.config(scrollregion=(0, 0, self.width * self.zoom, self.height * self.zoom))
        self.draw_sprite()

    def on_scroll_v(self, *args):
        """Manage vertical scrolling and redraw visible pixels."""
        self.sprite_canvas.yview(*args)
        self.draw_sprite()

    def on_mouse_wheel(self, event):
        """Scroll vertically when using the mouse wheel."""
        if event.num == 4:
            amount = -1
        elif event.num == 5:
            amount = 1
        else:
            amount = -1 if event.delta > 0 else 1

        self.sprite_canvas.yview_scroll(amount, "units")
        self.draw_sprite()
        return "break"

    def draw_sprite(self):
        """Draw only the pixels visible on the left canvas (Culling)."""
        self.sprite_canvas.delete("all")
        
        # Actual coordinates of the viewport within the canvas (taking scrolling into account)
        x_left = self.sprite_canvas.canvasx(0)
        y_top = self.sprite_canvas.canvasy(0)
        
        # Visible dimensions of the widget
        width = self.sprite_canvas.winfo_width()
        height = self.sprite_canvas.winfo_height()
        
        # At startup, winfo returns 1; we are waiting for the actual display.
        if width <= 1 or height <= 1:
            return

        x_right = x_left + width
        y_bottom = y_top + height

        # Converting screen coordinates to image grid index
        start_x = max(0, int(x_left // self.zoom))
        end_x = min(self.width, int(x_right // self.zoom) + 1)
        start_y = max(0, int(y_top // self.zoom))
        end_y = min(self.height, int(y_bottom // self.zoom) + 1)

        for y in range(start_y, end_y):
            for x in range(start_x, end_x): # self.zoom is now update by the slider
                color_index = self._composited_pixel_index(x, y)
                self._draw_pixel_to_canvas(self.sprite_canvas, x, y, self.zoom, color_index, f"pixel_{x}_{y}")

        for x, y in self.selected_cells:
            if start_x <= x < end_x and start_y <= y < end_y:
                self._draw_selection_border(x, y)

    def _redraw_cell(self, x, y):
        """Redraw one sprite cell and its selection border."""
        tag = f"pixel_{x}_{y}"
        self.sprite_canvas.delete(tag, f"selection_{x}_{y}")
        self._draw_pixel_to_canvas(self.sprite_canvas, x, y, self.zoom, self._composited_pixel_index(x, y), tag)
        if (x, y) in self.selected_cells:
            self._draw_selection_border(x, y)

    def draw_palette(self):
        """Draw the 8x32 grid of colours from the palette."""
        self.palette_canvas.delete("all")
        size = self.PALETTE_CELL_SIZE
        for i in range(256):
            gx, gy = i % 8, i // 8
            tag = f"pal_{i}"
            is_selected = (i == self.current_color_index)
            outline = "red" if is_selected else "black"
            
            self._draw_pixel_to_canvas(self.palette_canvas, gx, gy, size, i, tag, outline=outline)
            
            if is_selected:
                # Force border thickness for selection
                x1, y1 = gx * size, gy * size
                self.palette_canvas.create_rectangle(x1, y1, x1+size, y1+size, outline="red", width=2, tags=tag)

    def _is_index_protected(self, index):
        """Checks if the index belongs to the reserved ranges (Team Colours)."""
        return any(start <= index <= end for start, end in self.PROTECTED_RANGES)

    def _update_rgb_entries(self):
        """Update label according to selected index and protection state."""
        is_protected = self._is_index_protected(self.current_color_index)
        if is_protected:
            self.selected_label.config(text=f"Index {self.current_color_index} (Protected - Team Color)")
        else:
            self.selected_label.config(text=f"Index selected : {self.current_color_index}")

    def replace_index_dialog(self):
        """Open a single-page dialog to replace one color index with another."""
        dialog = tk.Toplevel(self.root)
        dialog.title("Replace color")
        dialog.resizable(False, False)
        dialog.transient(self.root)

        dialog.update_idletasks()
        try:
            dialog.wait_visibility()
            dialog.grab_set()
        except tk.TclError:
            pass

        form = tk.Frame(dialog, padx=12, pady=12)
        form.pack(fill=tk.BOTH, expand=True)

        tk.Label(form, text="Old color (0-255):").grid(row=0, column=0, sticky="w", pady=(0, 6))
        old_entry = tk.Entry(form, width=6)
        old_entry.grid(row=0, column=1, sticky="w", padx=(8, 0), pady=(0, 6))

        tk.Label(form, text="New color (0-255):").grid(row=1, column=0, sticky="w")
        new_entry = tk.Entry(form, width=6)
        new_entry.grid(row=1, column=1, sticky="w", padx=(8, 0))

        def apply_replace():
            try:
                idx_a = int(old_entry.get())
                idx_b = int(new_entry.get())
            except ValueError:
                messagebox.showerror("Error", "A and B must be integers (0-255).", parent=dialog)
                return

            self._replace_index_values(idx_a, idx_b)
            dialog.destroy()

        action_row = tk.Frame(form)
        action_row.grid(row=2, column=0, columnspan=2, sticky="e", pady=(12, 0))
        tk.Button(action_row, text="Replace all", command=apply_replace).pack(side=tk.LEFT)
        tk.Button(action_row, text="Cancel", command=dialog.destroy).pack(side=tk.LEFT, padx=(8, 0))

        old_entry.focus_set()

    def _replace_index_values(self, idx_a, idx_b):
        """Internal helper to replace all occurrences of index A by B."""
        if not (0 <= idx_a <= 255 and 0 <= idx_b <= 255):
            messagebox.showerror("Error", "Indexes must be between 0 and 255.")
            return

        if idx_a == idx_b:
            return

        changes = {}
        pixels = self.image.load()
        for y in range(self.height):
            for x in range(self.width):
                if pixels[x, y] == idx_a:
                    changes[(x, y)] = idx_a
                    self.image.putpixel((x, y), idx_b)

        if changes:
            self.undo_stack.append(changes)
            self.redo_stack.clear()
            self.draw_sprite()
            self._mark_dirty()

    def swap_index_dialog(self):
        """Open a dialog to swap two palette indexes in the sprite."""
        dialog = tk.Toplevel(self.root)
        dialog.title("Swap palette indexes")
        dialog.resizable(False, False)
        dialog.transient(self.root)

        dialog.update_idletasks()
        try:
            dialog.wait_visibility()
            dialog.grab_set()
        except tk.TclError:
            pass

        form = tk.Frame(dialog, padx=12, pady=12)
        form.pack(fill=tk.BOTH, expand=True)

        tk.Label(form, text="Palette A (0-255):").grid(row=0, column=0, sticky="w", pady=(0, 6))
        a_entry = tk.Entry(form, width=6)
        a_entry.grid(row=0, column=1, sticky="w", padx=(8, 0), pady=(0, 6))

        tk.Label(form, text="Palette B (0-255):").grid(row=1, column=0, sticky="w")
        b_entry = tk.Entry(form, width=6)
        b_entry.grid(row=1, column=1, sticky="w", padx=(8, 0))

        def apply_swap():
            try:
                idx_a = int(a_entry.get())
                idx_b = int(b_entry.get())
            except ValueError:
                messagebox.showerror("Error", "A and B must be integers (0-255).", parent=dialog)
                return

            self._swap_index_values(idx_a, idx_b)
            dialog.destroy()

        action_row = tk.Frame(form)
        action_row.grid(row=2, column=0, columnspan=2, sticky="e", pady=(12, 0))
        tk.Button(action_row, text="Swap", command=apply_swap).pack(side=tk.LEFT)
        tk.Button(action_row, text="Cancel", command=dialog.destroy).pack(side=tk.LEFT, padx=(8, 0))

        a_entry.focus_set()

    def _swap_index_values(self, idx_a, idx_b):
        """Internal helper to swap all occurrences of index A and B."""
        if not (0 <= idx_a <= 255 and 0 <= idx_b <= 255):
            messagebox.showerror("Error", "Indexes must be between 0 and 255.")
            return

        if idx_a == idx_b:
            return

        changes = {}
        pixels = self.image.load()
        for y in range(self.height):
            for x in range(self.width):
                current = pixels[x, y]
                if current == idx_a:
                    changes[(x, y)] = idx_a
                    self.image.putpixel((x, y), idx_b)
                elif current == idx_b:
                    changes[(x, y)] = idx_b
                    self.image.putpixel((x, y), idx_a)

        if changes:
            self.undo_stack.append(changes)
            self.redo_stack.clear()
            self.draw_sprite()
            self._mark_dirty()

    def apply_color_to_selection(self, new_index):
        """Apply the selected palette index to all selected cells."""
        if not self.selected_cells:
            return

        changes = {}
        for (x, y) in self.selected_cells:
            if 0 <= x < self.width and 0 <= y < self.height:
                old_index = self.image.getpixel((x, y))
                if old_index != new_index:
                    changes[(x, y)] = old_index
                    self.image.putpixel((x, y), new_index)

        if changes:
            self.undo_stack.append(changes)
            self.redo_stack.clear()
            self.draw_sprite()
            self._mark_dirty()

    def select_pixels_by_color_dialog(self):
        """Ask for a palette index, then select every matching pixel in the sprite."""
        index = simpledialog.askinteger(
            "Select pixels by color",
            "Color index (0-255):",
            parent=self.root,
            minvalue=0,
            maxvalue=255
        )
        if index is None:
            return

        if index != 0:
            self._select_palette_index(index)
        self.select_all_cells_with_index(index)

    def _select_palette_index(self, index):
        """Select one palette index and refresh related UI fields."""
        self.current_color_index = index
        self.selected_label.config(text=f"Index selection : {self.current_color_index}")
        self.draw_palette()
        self._update_rgb_entries()

    def _edit_palette_color_at_index(self, index):
        """Shared entry point to edit one palette color by index."""
        if not (0 <= index <= 255):
            return
        if index == 0:
            return

        self._select_palette_index(index)
        self._open_palette_rgb_dialog(index)

    def edit_palette_color_by_index_dialog(self):
        """Ask for a palette index, then open RGB editor for this index."""
        index = simpledialog.askinteger(
            "Edit color",
            "Color index (1-255):",
            parent=self.root,
            minvalue=1,
            maxvalue=255
        )
        if index is None:
            return

        self._edit_palette_color_at_index(index)

    def _set_palette_rgb(self, index, r, g, b):
        """Update one palette index RGB value."""
        palette = list(self.image.getpalette())
        old_r = palette[index * 3]
        old_g = palette[index * 3 + 1]
        old_b = palette[index * 3 + 2]
        if (old_r, old_g, old_b) == (r, g, b):
            return

        palette[index * 3] = r
        palette[index * 3 + 1] = g
        palette[index * 3 + 2] = b
        for layer in self.layers:
            layer.putpalette(palette)
        self.draw_palette()
        self.draw_sprite()
        self._update_rgb_entries()
        self._mark_dirty()

    def _open_palette_rgb_dialog(self, index):
        """Open a dialog to edit RGB components for one palette index."""
        if self._is_index_protected(index):
            messagebox.showwarning("Palette", "This colour index is protected (Team Color).")
            return

        palette = self.image.getpalette()
        r = palette[index * 3]
        g = palette[index * 3 + 1]
        b = palette[index * 3 + 2]

        dialog = tk.Toplevel(self.root)
        dialog.title(f"Edit color index {index}")
        dialog.resizable(False, False)
        dialog.transient(self.root)

        # Ensure the window is mapped before grabbing focus, otherwise Tk can fail.
        dialog.update_idletasks()
        try:
            dialog.wait_visibility()
            dialog.grab_set()
        except tk.TclError:
            pass

        form = tk.Frame(dialog, padx=12, pady=12)
        form.pack(fill=tk.BOTH, expand=True)

        tk.Label(form, text=f"Index: {index}").grid(row=0, column=0, columnspan=2, sticky="w", pady=(0, 8))

        tk.Label(form, text="R:").grid(row=1, column=0, sticky="w")
        r_entry = tk.Entry(form, width=6)
        r_entry.grid(row=1, column=1, sticky="w", padx=(8, 0))
        r_entry.insert(0, str(r))

        tk.Label(form, text="G:").grid(row=2, column=0, sticky="w")
        g_entry = tk.Entry(form, width=6)
        g_entry.grid(row=2, column=1, sticky="w", padx=(8, 0))
        g_entry.insert(0, str(g))

        tk.Label(form, text="B:").grid(row=3, column=0, sticky="w")
        b_entry = tk.Entry(form, width=6)
        b_entry.grid(row=3, column=1, sticky="w", padx=(8, 0))
        b_entry.insert(0, str(b))

        def apply_rgb():
            try:
                new_r = int(r_entry.get())
                new_g = int(g_entry.get())
                new_b = int(b_entry.get())
            except ValueError:
                messagebox.showerror("Error", "RGB values must be integers.", parent=dialog)
                return

            if not (0 <= new_r <= 255 and 0 <= new_g <= 255 and 0 <= new_b <= 255):
                messagebox.showerror("Error", "RGB values must be between 0 and 255.", parent=dialog)
                return

            self._set_palette_rgb(index, new_r, new_g, new_b)
            dialog.destroy()

        action_row = tk.Frame(form)
        action_row.grid(row=4, column=0, columnspan=2, sticky="e", pady=(12, 0))
        tk.Button(action_row, text="Apply", command=apply_rgb).pack(side=tk.LEFT)
        tk.Button(action_row, text="Cancel", command=dialog.destroy).pack(side=tk.LEFT, padx=(8, 0))

        r_entry.focus_set()

    def on_palette_click(self, event):
        """Select a colour from the palette."""
        col, row = event.x // self.PALETTE_CELL_SIZE, event.y // self.PALETTE_CELL_SIZE
        if 0 <= col < 8 and 0 <= row < 32:
            new_index = row * 8 + col
            if new_index == 0:
                return # L'index 0 (souvent transparence) n'est pas sélectionnable

            self._select_palette_index(new_index)

            if self._is_ctrl_pressed(event):
                self.select_all_cells_with_index(new_index)
                return

            self.apply_color_to_selection(new_index)

    def on_palette_right_click(self, event):
        """Open RGB edit dialog for the palette color under mouse."""
        col, row = event.x // self.PALETTE_CELL_SIZE, event.y // self.PALETTE_CELL_SIZE
        if 0 <= col < 8 and 0 <= row < 32:
            index = row * 8 + col
            self._edit_palette_color_at_index(index)

    def on_sprite_right_click(self, event):
        """Retrieves the colour index of the pixel under the mouse (Eyedropper)."""
        canvas_x = self.sprite_canvas.canvasx(event.x)
        canvas_y = self.sprite_canvas.canvasy(event.y)
        x, y = int(canvas_x // self.zoom), int(canvas_y // self.zoom)
        
        if 0 <= x < self.width and 0 <= y < self.height:
            index = self.image.getpixel((x, y))
            if index == 0:
                return # The index 0 is ignored when using the pipette.
                
            # On récupère l'index directement depuis l'image PIL
            self.current_color_index = index
            self.selected_label.config(text=f"Selected index: {self.current_color_index}")
            self.draw_palette()
            self._update_rgb_entries()

    def on_sprite_press(self, event):
        """Starts recording a new track for the history."""
        if self._is_shift_pressed(event) or self._is_ctrl_pressed(event):
            self.current_undo_data = None
            self.on_sprite_click(event)
            return

        self.current_undo_data = {}
        self.on_sprite_click(event)

    def on_sprite_release(self, event):
        """Closes the current path and adds it to the undo stack."""
        if self.current_undo_data:
            self.undo_stack.append(self.current_undo_data)
            self.redo_stack.clear()
            self._mark_dirty()
        self.current_undo_data = None

    def undo(self, event=None):
        """Undoes the last trace by restoring pixel by pixel."""
        if self.undo_stack:
            changes = self.undo_stack.pop()
            redo_changes = {}
            for (x, y), old_index in changes.items():
                redo_changes[(x, y)] = self.image.getpixel((x, y))
                self.image.putpixel((x, y), old_index)
            self.redo_stack.append(redo_changes)
            self.draw_sprite()

    def redo(self, event=None):
        """Reapply the most recently undone change set."""
        if self.redo_stack:
            changes = self.redo_stack.pop()
            undo_changes = {}
            for (x, y), new_index in changes.items():
                undo_changes[(x, y)] = self.image.getpixel((x, y))
                self.image.putpixel((x, y), new_index)
            self.undo_stack.append(undo_changes)
            self.draw_sprite()

    def on_sprite_click(self, event):
        """Modify the pixel under the mouse on the sprite."""
        # Converting event coordinates into actual canvas coordinates
        # (takes into account the scroll offset)
        canvas_x = self.sprite_canvas.canvasx(event.x)
        canvas_y = self.sprite_canvas.canvasy(event.y)
        x, y = int(canvas_x // self.zoom), int(canvas_y // self.zoom)
        
        if 0 <= x < self.width and 0 <= y < self.height:
            if self._is_ctrl_pressed(event):
                if (x, y) not in self.selected_cells:
                    self.selected_cells.add((x, y))
                    self.draw_sprite()
                return

            if self._is_shift_pressed(event):
                self.select_connected_cells(x, y)
                return

            old_index = self.image.getpixel((x, y))
            if old_index == self.current_color_index:
                return

            # Pixel recording before modification (only once per path)
            if self.current_undo_data is not None and (x, y) not in self.current_undo_data:
                self.current_undo_data[(x, y)] = old_index

            self.image.putpixel((x, y), self.current_color_index)
            self._redraw_cell(x, y)

    def _build_composited_image(self):
        """Create an image from currently visible layers."""
        output = self._create_blank_layer(self.layers[0])
        output_pixels = output.load()

        for y in range(self.height):
            for x in range(self.width):
                output_pixels[x, y] = self._composited_pixel_index(x, y)

        return output

    def _parse_layer_header(self, line):
        """Return 0-based layer index for '<layer N>' lines, else None."""
        cleaned = line.strip()
        if not (cleaned.startswith("<") and cleaned.endswith(">")):
            return None

        content = cleaned[1:-1].strip().lower()
        parts = content.split()
        if len(parts) != 2 or parts[0] != "layer" or not parts[1].isdigit():
            return None

        layer_number = int(parts[1])
        layer_index = layer_number - 1
        if 0 <= layer_index < self.LAYER_COUNT:
            return layer_index
        return None

    def load_layers(self, import_path=None):
        """Load palette and all layers from a text file and overwrite current work.

        With import_path, only return the layers of that file and keep current work.
        """
        path = import_path
        if not path:
            if not self._confirm_save_if_needed("loading layers"):
                return False

            self._ensure_valid_working_directory()

            path = filedialog.askopenfilename(
                title="Load layers",
                initialdir=self._get_dialog_initial_dir(),
                filetypes=[("DSP", "*.dsp")]
            )

        if not path:
            return False

        try:
            with open(path, "r", encoding="utf-8") as file_handle:
                lines = [line.strip() for line in file_handle if line.strip()]

            if not lines:
                raise ValueError("File is empty.")

            try:
                palette_header_index = lines.index("<palette>")
            except ValueError as exc:
                raise ValueError("Missing <palette> section.") from exc

            palette_values = [0] * (256 * 3)
            transparency_value = self.TRANSPARENT_INDEX
            palette_entries = 0
            transparency_line_index = None

            for idx in range(palette_header_index + 1, len(lines)):
                line = lines[idx]
                if line.lower().startswith("transparency"):
                    transparency_line_index = idx
                    value_text = line.split(":", 1)[1].strip() if ":" in line else ""
                    if not value_text.isdigit():
                        raise ValueError("Invalid transparency line.")
                    transparency_value = int(value_text)
                    if not (0 <= transparency_value <= 255):
                        raise ValueError("Transparency must be between 0 and 255.")
                    break

                if ":" not in line:
                    raise ValueError(f"Invalid palette line: {line}")

                left, right = line.split(":", 1)
                left = left.strip()
                if not left.isdigit():
                    raise ValueError(f"Invalid palette index: {line}")

                palette_index = int(left)
                if not (0 <= palette_index <= 255):
                    raise ValueError(f"Palette index out of range: {palette_index}")

                rgb_text = right.strip().split()
                if len(rgb_text) != 3:
                    raise ValueError(f"Palette RGB must have 3 values: {line}")

                rgb_values = []
                for value_text in rgb_text:
                    if not value_text.isdigit():
                        raise ValueError(f"Invalid RGB value: {line}")
                    value = int(value_text)
                    if not (0 <= value <= 255):
                        raise ValueError(f"RGB value out of range: {line}")
                    rgb_values.append(value)

                palette_values[palette_index * 3] = rgb_values[0]
                palette_values[palette_index * 3 + 1] = rgb_values[1]
                palette_values[palette_index * 3 + 2] = rgb_values[2]
                palette_entries += 1

            if palette_entries != 256:
                raise ValueError("Palette section must contain exactly 256 entries.")
            if transparency_line_index is None:
                raise ValueError("Missing transparency line.")

            loaded_layers = {}
            width = 0
            height = 0
            index = transparency_line_index + 1
            while index < len(lines):
                layer_index = self._parse_layer_header(lines[index])
                if layer_index is None:
                    index += 1
                    continue

                index += 1
                rows = []
                while index < len(lines):
                    next_line = lines[index]
                    if self._parse_layer_header(next_line) is not None:
                        break

                    row_values_text = next_line.split()
                    if not width:
                        width = len(row_values_text)
                    if len(row_values_text) != width:
                        raise ValueError(
                            f"Layer {layer_index + 1} row has {len(row_values_text)} values, expected {width}."
                        )

                    row_values = []
                    for value_text in row_values_text:
                        if not value_text.isdigit():
                            raise ValueError(f"Invalid pixel value in layer {layer_index + 1}.")
                        value = int(value_text)
                        if not (0 <= value <= 255):
                            raise ValueError(f"Pixel value out of range in layer {layer_index + 1}.")
                        row_values.append(value)

                    rows.append(row_values)
                    index += 1

                if not height:
                    height = len(rows)
                if not rows or len(rows) != height:
                    raise ValueError(
                        f"Layer {layer_index + 1} has {len(rows)} rows, expected {height}."
                    )

                loaded_layers[layer_index] = rows

            missing_layers = [str(idx + 1) for idx in range(self.LAYER_COUNT) if idx not in loaded_layers]
            if missing_layers:
                raise ValueError(f"Missing layer sections: {', '.join(missing_layers)}")

            new_layers = []
            approximated = {}
            for layer_index in range(self.LAYER_COUNT):
                layer_image = Image.new('P', (width, height))
                layer_image.putpalette(self._flat_game_palette())
                pixels = layer_image.load()

                layer_rows = loaded_layers[layer_index]
                for y in range(height):
                    row_values = layer_rows[y]
                    for x in range(width):
                        value = row_values[x]
                        # The editor always uses TRANSPARENT_INDEX for transparency
                        if value == transparency_value:
                            pixels[x, y] = self.TRANSPARENT_INDEX
                        else:
                            rgb = tuple(palette_values[value * 3:value * 3 + 3])
                            index = None if value == self.TRANSPARENT_INDEX else value
                            pixels[x, y] = self._game_palette_index(index, rgb, approximated)

                new_layers.append(layer_image)

            self._report_approximated(approximated)
            if import_path:
                return new_layers

            self.layers = new_layers
            self.width, self.height = width, height
            self.image_path = os.path.splitext(path)[0].removesuffix("_layers") + ".png"
            self.image_abs_path = self._resolve_absolute_path(self.image_path)
            self.root.title(f"D2TM Sprite Editor - {self.image_path}")
            self.sprite_canvas.config(scrollregion=(0, 0, width * self.zoom, height * self.zoom))
            self.layer_undo_stacks = [[] for _ in range(self.LAYER_COUNT)]
            self.layer_redo_stacks = [[] for _ in range(self.LAYER_COUNT)]
            self.copied_layer_index = None
            self.selected_cells.clear()

            for display_var in self.layer_display_vars:
                display_var.set(True)

            self._set_active_layer(self.DEFAULT_DRAW_LAYER - 1)
            self.draw_palette()
            self._update_rgb_entries()
            self.has_unsaved_changes = False
            messagebox.showinfo("Success", f"Layers loaded from:\n{path}")
            return True
        except Exception as e:
            messagebox.showerror("Error", f"Error on layers loading : {e}")
            return False

    def save_image(self):
        """Save the modified image. Returns True when the image is saved."""
        ext = ".png"

        self._ensure_valid_working_directory()

        path = filedialog.asksaveasfilename(
            initialfile=os.path.basename(self.image_path),
            initialdir=self._get_dialog_initial_dir(),
            defaultextension=ext,
            filetypes=[("PNG", "*.png")]
        )
        
        if not path:
            return False

        try:
            output_image = self._build_composited_image()
            output_image.info["transparency"] = self.TRANSPARENT_INDEX
            output_image.save(path)
            self.has_unsaved_changes = False
            messagebox.showinfo("Success", f"Image saved in 8-bit indexed format in:\n{path}")
            return True
        except Exception as e:
            messagebox.showerror("Error", f"Error on saving : {e}")
            return False

    def save_layers(self):
        """Save palette and all layers as a text file."""
        ext = ".dsp"

        self._ensure_valid_working_directory()

        path = filedialog.asksaveasfilename(
            initialfile=f"{os.path.splitext(os.path.basename(self.image_path))[0]}_layers",
            initialdir=self._get_dialog_initial_dir(),
            defaultextension=ext,
            filetypes=[("DSP", "*.dsp")]
        )

        if not path:
            return False

        try:
            lines = []
            lines.append(f"sprite_editor {datetime.now().strftime('%Y-%m-%d %H:%M:%S')}")
            lines.append("<palette>")

            palette = self.layers[self.DEFAULT_DRAW_LAYER - 1].getpalette() or []
            if len(palette) < 256 * 3:
                palette.extend([0] * ((256 * 3) - len(palette)))

            for index in range(256):
                red = palette[index * 3]
                green = palette[index * 3 + 1]
                blue = palette[index * 3 + 2]
                lines.append(f"{index}: {red} {green} {blue}")

            lines.append(f"transparency: {self.TRANSPARENT_INDEX}")

            for layer_number in range(1, self.LAYER_COUNT + 1):
                layer = self.layers[layer_number - 1]
                layer_pixels = layer.load()
                lines.append(f"<layer {layer_number}>")

                for y in range(self.height):
                    row_values = [str(layer_pixels[x, y]) for x in range(self.width)]
                    lines.append(" ".join(row_values))

            with open(path, "w", encoding="utf-8") as file_handle:
                file_handle.write("\n".join(lines))

            messagebox.showinfo("Success", f"Layers saved in text format in:\n{path}")
            return True
        except Exception as e:
            messagebox.showerror("Error", f"Error on layers saving : {e}")
            return False

if __name__ == "__main__":
    root = tk.Tk()

    if len(sys.argv) >= 2:
        image_path = sys.argv[1]
    else:
        image_path = None

    app = SpriteEditor(root, image_path)
    root.mainloop()