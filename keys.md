# Key Bindings

## Global (any state)

| Key | Action |
|-----|--------|
| F11 | Take screenshot |
| M / MUTE | Toggle music on/off |
| O / VOLUME DOWN | Decrease music volume |
| P / VOLUME UP | Increase music volume |
| KP + | Increase game speed |
| KP - | Decrease game speed |
| ALT + ENTER | Toggle fullscreen |
| ALT + L | Toggle fullscreen scaling mode (integer scale / letterbox) |
| ALT + C | Toggle cheat/debug mode |
| `` ` `` | Open/close the console (only with `Console=true` in `settings.ini`) |

The console is disabled by default for now: it opens on every screen, is hard to close, takes over the
keyboard and only knows `help`.

---

## Game Playing — General

| Key | Action |
|-----|--------|
| ESCAPE | Open options menu |
| H | Centre view on player's focus cell |
| C | Centre view on selected structure |
| Z | Reset zoom level |
| Arrow keys (hold) | Scroll map |
| T | Track selected units (press again or scroll map to stop) |
| F (hold) | Show FPS counter |
| \ | Toggle time display |
| ALT + F1–F5 | Save current viewport position/zoom to bookmark 1–5 |
| F1–F5 | Jump to viewport bookmark 1–5 (no-op if that bookmark was never saved) |

---

## Game Playing — Units & Structures

| Key | Action |
|-----|--------|
| R | Toggle repair mode |
| D | Harvester: return to refinery / Repair pad: deploy unit |
| P | Set structure as primary |
| F (units selected) | Retreat selected units to base |
| 1–6 | Select unit group 1–6 |
| CTRL + 1–6 | Assign selected units to group 1–6 |
| SHIFT + 1–6 (units selected) | Add group to current selection |
| CTRL + Z (1 unit selected) | Select all units of the same type on screen; if it is the only one on screen, all of that type on the map |
| CTRL + I / SHIFT + I | Select all infantry on the map / on screen |
| CTRL + W / SHIFT + W | Select all wheeled units on the map / on screen |
| CTRL + T / SHIFT + T | Select all tanks on the map / on screen |
| CTRL + L / SHIFT + L | Select all rocket launchers on the map / on screen |
| CTRL + H / SHIFT + H | Select all harvesters on the map / on screen |
| CTRL + A | Select all attacking units on the map |
| CTRL (hold, units selected) | Switch mouse to attack mode |
| SHIFT (hold, units selected) | Append to selection |
| SHIFT (hold, build mode) | Enable build multiplier |

---

## Game Playing — Sidebar build icons

Not remappable. The starport is not affected.

| Click | Action |
|-------|--------|
| Left click | Add 1 to the queue |
| SHIFT + left click | Add 4 to the queue |
| CTRL + SHIFT + left click (unit) | Build it forever (the icon shows ∞, which replaces any queued count); without money it waits and continues later |
| Right click | Pause; right click again to remove 1 |
| SHIFT + right click | Remove 4 from the queue |
| CTRL + SHIFT + right click | Remove all from the queue |

Any right click that removes also ends "forever".

---

## Game Playing — Debug Mode

| Key | Action |
|-----|--------|
| TAB | Cycle debug visualisation mode |
| G (hold) | Show grid overlay |
| D (hold, + TAB) | Show map without shroud |
| SHIFT + TAB + F1 | Freeze/unfreeze the AI (sandworms keep moving) |
| SHIFT + TAB + F2 | Win mission |
| SHIFT + TAB + F3 | Lose mission |
| SHIFT + TAB + F4 | Give 5000 credits to all players |
| SHIFT + TAB + F5 | Reveal entire map |
| SHIFT + TAB + F6 | Kill all carry-alls |
| SHIFT + TAB + F7 | Destroy unit/structure at mouse cell |
| SHIFT + TAB + F8 | Spawn enemy ornithopter at mouse cell |
| SHIFT + TAB + F9 | Spawn sandworm at mouse cell |
| SHIFT + TAB + F10 | Damage unit at mouse cell (→ 25 HP) |
| SHIFT + TAB + F12 | Clear shroud at mouse cell |
| TAB + 0–3 (hold) | Switch camera/control to player 0–3 |

---

## Editor State

| Key | Action |
|-----|--------|
| ESCAPE | Return to main menu |
| CTRL + S | Save map |
| Arrow keys (hold) | Scroll camera |
| PAGE UP / SHIFT + UP | Zoom in |
| PAGE DOWN / SHIFT + DOWN | Zoom out |
| G | Show grid overlay |
| A | Show axes |
| CTRL + Z / CTRL + Y | Undo / redo |
| CTRL + C / CTRL + X / CTRL + V | Copy / cut / paste |

---

## Menu / Other States

| Key | State | Action |
|-----|-------|--------|
| ESCAPE | Main Menu | Exit game |
| SHIFT + TAB + F2 | Main Menu (debug mode) | Unlock all campaign missions in mission select, until restored or the game is closed |
| SHIFT + TAB + F3 | Main Menu (debug mode) | Restore mission select to your campaign progress |
| ESCAPE | Credits | Return to main menu |
| ESCAPE | Choose House | Return to main menu |
| ESCAPE | Setup Skirmish | Return to main menu |
| ESCAPE | Select Conquest | Return to options |
| Arrow keys | Setup Skirmish | Move map cursor (wraps rows, changes page at edges) |
| ENTER | Setup Skirmish | Start game with selected map |
| ENTER | Mentat (yes / no question) | Yes |
| BACKSPACE | Mentat (yes / no question) | No |

---

## Mouse settings

Tunable in the `[MOUSE]` section of `settings.ini`:

| Setting | Default | Meaning |
|---------|---------|---------|
| `CameraDragMoveSpeed` | 0.5 | How fast the map moves when you drag it |
| `CameraEdgeMove` | off when windowed, on in fullscreen | Scroll when the cursor reaches the screen edge |
| `CursorShadowOffset` | 2,2 | Cursor drop shadow as "x,y" in pixels (-16 to 16) |
| `CursorShadowOffsetMountain` | 1,1 | The same, while the cursor is over a mountain |

---

## Gamepad (cursor mode)

Active whenever a gamepad is connected. Mouse and keyboard keep working alongside it.
Edge scrolling is off while the pad drives the cursor.

Tunable in the `[PAD]` section of `settings.ini` (a missing or out of range value falls back to the default):

| Setting | Default | Range | Meaning |
|---------|---------|-------|---------|
| `GamepadCursorSpeed` | 600 | 1 to 10000 | Cursor speed in pixels per second at full stick tilt |
| `GamepadDeadzone` | 0.2 | 0 to 0.9 | Stick tilt that is ignored (both sticks) |
| `GamepadCursorCurve` | 2 | 0.1 to 5 | Cursor stick response: 1 is linear, higher is more precise near the centre |
| `GamepadScrollThreshold` | 0.5 | 0.05 to 0.95 | Right stick tilt (after the deadzone) at which the map scrolls |

| Button | Action |
|--------|--------|
| Left stick | Move the cursor |
| Right stick | Scroll the map (holds the `SCROLL_*` keys, same speed as the keyboard or a screen edge) |
| South (A) | Left click (hold and move to box select or drag) |
| East (B) | Right click |
| Right shoulder | Mouse wheel up (zoom in) |
| Left shoulder | Mouse wheel down (zoom out) |

The right stick holds the `SCROLL_*` keys itself, so do not bind `SCROLL_*` actions to pad buttons in `[PAD]`: the stick and the button would release each other's key.

### Gamepad key actions

A pad button triggers the action of a key, so it does exactly what that key does. Bindings are set in the
`[PAD]` section of `settings.ini` (action names as in `[KEYS]`, button names as below, `none` to unbind).

Button names: `a`, `b`, `x`, `y`, `back`, `guide`, `start`, `leftstick`, `rightstick`, `leftshoulder`,
`rightshoulder`, `dpup`, `dpdown`, `dpleft`, `dpright`, `paddle1` to `paddle4`, `touchpad`, `misc1` to `misc6`.

Axis and trigger names (`leftx`, `lefty`, `rightx`, `righty`, `lefttrigger`, `righttrigger`) are not bindable yet.

| Button | Action |
|--------|--------|
| Start | MENU_BACK (Escape) |
| West (X) | MENU_CONFIRM (Enter) |
| North (Y) | CENTER_ON_HOME |
| D-pad up / down | EDITOR_ZOOM_IN / EDITOR_ZOOM_OUT |
| D-pad left / right | EDITOR_UNDO / EDITOR_REDO |
| Back | EDITOR_SAVE |
| Left stick click (hold) | Acts as Shift (`MODIFIER_SHIFT`) |
| Right stick click (hold) | Acts as Ctrl (`MODIFIER_CTRL`) |
| (unbound) | `MODIFIER_ALT` |
