"""Keyboard editor for swin. Only session actions take effect before Save."""
import os
import locale
import subprocess
import sys
from pathlib import Path

from preferences import BOUNDS, CHOICES, CONFIG, DEFAULTS, parse, read_raw, save, validate

try:
    import curses as c
except ImportError:
    sys.exit("swin: Python curses is missing. Install it or use 'swin config'.")

GROUPS = (
    ("Qt Widgets", ("smooth", "rate")),
    ("System Settings", ("scroll", "duration", "settings_glass", "settings_opacity")),
    ("System Monitor", ("monitor_smooth", "monitor_duration", "monitor_step",
                        "monitor_glass", "opacity", "table_background")),
    ("Dolphin", ("dolphin_rate", "dolphin_speed")),
    ("Plasma session", ("session", "startup")),
)
ROWS = [key for _, group in GROUPS for key in group]
LABELS = {
    "settings_glass": "Glass blur",
    "settings_opacity": "Glass opacity",
    "dolphin_rate": "Animation rate",
    "dolphin_speed": "Animation speed",
    "smooth": "Widget animations",
    "rate": "Refresh rate",
    "scroll": "Wheel scrolling",
    "duration": "Scroll duration",
    "monitor_smooth": "Smooth timing",
    "monitor_glass": "Glass blur",
    "monitor_duration": "Table scrolling",
    "monitor_step": "Wheel distance",
    "opacity": "Glass opacity",
    "table_background": "Table background",
    "session": "Current session",
    "startup": "Start at login",
}
HELP = {
    "settings_glass": "Space toggles blur in System Settings. Scrolling stays unchanged.",
    "settings_opacity": "65 to 100%. At 100% the background is opaque and blur is skipped.",
    "dolphin_rate": "24 to 500 Hz. A follows the screen. I uses the Qt Widgets rate.",
    "dolphin_speed": "50 to 200%. Higher values shorten Dolphin animations.",
    "smooth": "Animation timing in Dolphin, Kate, Ark, Konsole and Gwenview.",
    "rate": "Auto follows the screen. Type 24 to 500 Hz or press A for Auto.",
    "scroll": "Smooth the wheel in Quick Settings and the category list.",
    "duration": "85 to 160 ms. Shorter times stop the list sooner.",
    "monitor_smooth": "Smooth animation timing and wheel scrolling in System Monitor.",
    "monitor_glass": "Space toggles blur in System Monitor. Timing stays unchanged.",
    "monitor_duration": "85 to 160 ms. Press O for native wheel scrolling.",
    "monitor_step": "15 to 150 px per notch. Press A to use the system wheel setting.",
    "opacity": "65 to 100%. At 100% the background is opaque and blur is skipped.",
    "table_background": "Glass keeps a fixed background. Native restores striped rows.",
    "session": "Enter starts or stops swin now. Login settings stay unchanged.",
    "startup": "Enter changes future logins. This session stays unchanged.",
}
SHORT_HELP = {
    "settings_glass": "Space toggles Settings blur.",
    "settings_opacity": "65..100%   100% is opaque",
    "dolphin_rate": "24..500 Hz  A auto  I inherit",
    "dolphin_speed": "50..200%   100% is normal",
    "smooth": "Timing for Qt Widgets apps.",
    "rate": "24..500 Hz   A for Auto",
    "scroll": "Wheel in System Settings.",
    "duration": "85..160 ms   Enter to type",
    "monitor_smooth": "Timing and wheel scrolling.",
    "monitor_glass": "Space toggles Monitor blur.",
    "monitor_duration": "85..160 ms   O for native",
    "monitor_step": "15..150 px   A for Auto",
    "opacity": "65..100%   Enter to type",
    "table_background": "Fixed glass or native stripes.",
    "session": "Enter starts or stops now.",
    "startup": "Enter changes future logins.",
}
PRESETS = ("auto", "24", "30", "50", "60", "75", "90", "100", "120", "144", "165",
           "180", "200", "240", "360", "480", "500")


def disabled_reason(values, key):
    if key in ("rate", "dolphin_rate", "dolphin_speed") and values["smooth"] == "0":
        return "Enable widget animations first."
    if key == "duration" and values["scroll"] == "0":
        return "Enable smooth scrolling first."
    if key == "settings_opacity" and values["settings_glass"] == "0":
        return "Enable Glass blur in System Settings first."
    if key in ("monitor_duration", "monitor_step") and values["monitor_smooth"] == "0":
        return "Enable Smooth timing in System Monitor first."
    if key == "monitor_step" and values["monitor_duration"] == "off":
        return "Enable table scrolling first."
    if key in ("opacity", "table_background") and values["monitor_glass"] == "0":
        return "Enable Glass blur in System Monitor first."
    if key == "table_background" and values["opacity"] == "100":
        return "Lower glass opacity below 100% first."
    return ""


def changed_value(key, current, step):
    if key == "dolphin_rate":
        if current == "inherit":
            return "auto" if step > 0 else "500"
        if (current == "auto" and step < 0) or (current == "500" and step > 0):
            return "inherit"
    if key in ("rate", "dolphin_rate"):
        rates = [0 if x == "auto" else int(x) for x in PRESETS]
        value = 0 if current == "auto" else int(current)
        if step > 0:
            return next((str(x) for x in rates if x > value), "auto")
        return next((str(x) if x else "auto" for x in reversed(rates) if x < value), "500")
    if key in CHOICES:
        choices = CHOICES[key]
        return choices[(choices.index(current) + step) % len(choices)]
    if key == "monitor_step":
        if current == "auto":
            return "60"
        if current == "15" and step < 0:
            return "auto"
    if key == "monitor_duration":
        if current == "off":
            return DEFAULTS[key]
        if current == "85" and step < 0:
            return "off"
    low, high = BOUNDS[key]
    return str(min(high, max(low, int(current) + (1 if key.endswith("opacity") else 5) * step)))


def formatted(key, value):
    if value == "inherit":
        return "Qt Widgets"
    if key == "dolphin_rate" and value != "auto":
        return value + " Hz"
    if key in ("dolphin_speed", "settings_opacity"):
        return value + "%"
    if key in ("smooth", "scroll"):
        return "Smooth" if value == "1" else "Stock"
    if key in ("settings_glass", "monitor_glass", "monitor_smooth"):
        return "On" if value == "1" else "Off"
    if key == "table_background":
        return "Fixed glass" if value == "glass" else "Native stripes"
    if value == "auto":
        return "Auto"
    if value == "off":
        return "Native"
    return value + {"rate": " Hz", "duration": " ms", "monitor_duration": " ms",
                    "monitor_step": " px", "opacity": "%"}.get(key, "")


def service(action):
    return subprocess.run(
        ["systemctl", "--user", action, "swin.service"],
        capture_output=True, text=True, timeout=5, stdin=subprocess.DEVNULL,
    )


def service_states():
    states = {"session": "Unavailable", "startup": "Unavailable"}
    try:
        active = service("is-active").stdout.strip()
        startup = service("is-enabled").stdout.strip()
    except (OSError, subprocess.TimeoutExpired):
        return states
    if startup in ("enabled", "disabled", "enabled-runtime"):
        states["startup"] = "On" if startup == "enabled" else "Off"
        if active in ("active", "inactive", "failed"):
            states["session"] = {"active": "On", "inactive": "Off", "failed": "Failed"}[active]
    return states


def colors():
    if not c.has_colors() or os.environ.get("NO_COLOR") or c.COLORS < 16:
        return c.A_BOLD, c.A_REVERSE | c.A_BOLD
    try:
        c.use_default_colors()
        pink = 211 if c.COLORS >= 256 else c.COLOR_MAGENTA + 8
        c.init_pair(1, pink, -1)
        c.init_pair(2, c.COLOR_BLACK, pink)
        return c.color_pair(1) | c.A_BOLD, c.color_pair(2)
    except c.error:
        return c.A_BOLD, c.A_REVERSE | c.A_BOLD


def put(win, y, x, text, attr=0):
    height, width = win.getmaxyx()
    if 0 <= y < height and 0 <= x < width - 1:
        try:
            win.addnstr(y, x, text, width - x - 1, attr)
        except c.error:
            # SIGWINCH can resize the screen between getmaxyx and addnstr.
            pass


class Editor:
    def __init__(self, win):
        self.win = win
        self.accent, self.focus = colors()
        self.unicode = (os.environ.get("TERM") != "linux" and
                        locale.getpreferredencoding(False).lower().replace("-", "") == "utf8")
        self.rule = "─" if self.unicode else "-"
        self.original = read_raw()
        self.saved = parse(self.original)
        self.values = self.saved.copy()
        self.selected = 0
        self.edit = None
        self.discard = False
        self.message = ""
        self.states = service_states()
        self.installed = all((Path.home() / ".local/lib" / ("sly-" + name) / "files.json").is_file()
                             for name in ("smooth", "scroll", "quick"))

    def rows(self, available):
        if available < len(ROWS):
            start = min(max(0, self.selected - available // 2), len(ROWS) - available)
            return ROWS[start:start + available]
        if available < len(ROWS) + len(GROUPS):
            return ROWS
        lines = []
        for title, group in GROUPS:
            if lines and available >= len(ROWS) + 2 * len(GROUPS) - 1:
                lines.append("")
            lines.extend([title, *group])
        return lines

    def draw(self):
        win = self.win
        win.erase()
        height, cols = win.getmaxyx()
        if height < 10 or cols < 34:
            put(win, 0, 0, "Resize to 34 x 10")
            put(win, 1, 0, "Q quit")
            win.refresh()
            return False
        width = min(74, cols - 2)
        left = (cols - width) // 2
        roomy = height >= len(ROWS) + len(GROUPS) + 5
        overhead = 5 if roomy else 3
        lines = self.rows(height - overhead)
        top = (height - len(lines) - overhead) // 2
        key = ROWS[self.selected]
        pending = self.values != self.saved
        title = "swin   Preferences" if width >= 45 else "swin"
        count = sum(value != self.saved[key] for key, value in self.values.items())
        state = f"{count} unsaved" if pending else ("Local settings" if self.original else "Defaults")
        if len(lines) <= len(ROWS):
            title = next(title for title, group in GROUPS if key in group)
            state = ("* " if pending else "") + f"{self.selected + 1}/{len(ROWS)}"
        put(win, top, left, title, self.accent)
        put(win, top, left + width - len(state), state, c.A_BOLD if pending else 0)
        if roomy:
            put(win, top + 1, left, self.rule * width)
        y = top + (2 if roomy else 1)
        for item in lines:
            if item not in ROWS:
                put(win, y, left, item, self.accent if item else 0)
                y += 1
                continue
            focused = item == key
            disabled = disabled_reason(self.values, item)
            attr = self.focus if focused else (c.A_DIM if disabled else 0)
            value = self.values.get(item, self.states.get(item))
            display = formatted(item, value)
            if focused and self.edit is not None:
                display = self.edit + "_"
            elif disabled:
                display = "Inactive"
            if width < 40 and display == "Unavailable":
                display = "N/A"
            if width < 40 and item == "table_background" and not disabled:
                display = value.title()
            marker = "*" if self.saved.get(item) != self.values.get(item) else " "
            cursor = "› " if self.unicode else "> "
            label = (cursor if focused else "  ") + LABELS[item]
            label = label[:width - len(display) - 3]
            row = (label + marker).ljust(width - len(display) - 1) + display + " "
            put(win, y, left, row, attr)
            if (item in ("duration", "monitor_duration", "monitor_step", "opacity", "settings_opacity", "dolphin_speed")
                    and width >= 56 and not disabled and value not in ("off", "auto")):
                low, high = BOUNDS[item]
                length = width - 39
                pos = (int(value) - low) * (length - 1) // (high - low)
                filled, thumb = ("━", "●") if self.unicode else ("=", "|")
                bar = filled * pos + thumb + self.rule * (length - pos - 1)
                put(win, y, left + 24, bar, attr)
                if not focused:
                    put(win, y, left + 24, bar[:pos + 1], self.accent)
            y += 1
        if roomy:
            put(win, y, left, self.rule * width)
            y += 1
        note = disabled_reason(self.values, key) or HELP[key]
        if len(note) > width:
            note = "Enable the setting above." if disabled_reason(self.values, key) else SHORT_HELP[key]
        if key in self.states and self.states[key] == "Unavailable":
            note = "Run swin install in Plasma."
        if self.edit is not None:
            low, high = BOUNDS[key]
            note = f"{low}..{high}  Enter OK  Esc cancel"
        elif key in self.values and self.saved[key] != self.values[key]:
            note = f"Saved {formatted(key, self.saved[key])}   U undo   S save"
        if not self.installed and not pending and not self.message and self.edit is None:
            note = "Run swin install to activate."
        if self.discard:
            note = "Q discard   S save   Esc back"
        if self.message:
            note = self.message
        if len(note) > width:
            note = note[:width - 3] + "..."
        put(win, y, left, note, c.A_BOLD if self.message or self.discard else 0)
        if self.edit is None:
            if width >= 69:
                keys = "Arrows move/edit    Enter edit    U undo    S save    R reset  Q quit"
                if self.unicode:
                    keys = "↑↓ Move   ←→ Change   Enter Edit   U Undo   S Save   R Reset   Q Quit"
            elif width >= 45:
                keys = "Arrows move/edit   S save   R reset   Q quit"
            else:
                keys = "hjkl move/edit  S save  Q quit"
            if roomy and y + 3 < height:
                y += 1
            put(win, y + 1, left, keys[:width], c.A_BOLD)
        win.refresh()
        return True

    def toggle_service(self, key):
        current = self.states[key]
        if not self.installed or current == "Unavailable":
            self.message = "Run swin install in Plasma first."
            return
        if key == "session":
            action = "stop" if current == "On" else "start"
        else:
            action = "disable" if current == "On" else "enable"
        self.message = f"Running systemctl {action}..."
        self.draw()
        try:
            result = service(action)
            if result.returncode:
                self.message = result.stderr.strip().splitlines()[0] if result.stderr.strip() else "Service action failed."
            else:
                self.message = "Reopen affected apps." if key == "session" else "Login preference updated."
        except (OSError, subprocess.TimeoutExpired) as exc:
            self.message = str(exc)
        self.states = service_states()

    def handle(self, ch):
        key = ROWS[self.selected]
        self.message = ""
        enter = ch in (10, 13, c.KEY_ENTER)
        if self.edit is not None:
            if ch == 27:
                self.edit = None
            elif ch in (8, 127, c.KEY_BACKSPACE):
                self.edit = self.edit[:-1]
            elif 48 <= ch <= 57 and len(self.edit) < 3:
                self.edit += chr(ch)
            elif enter:
                try:
                    self.values[key] = validate(key, self.edit)
                    self.edit = None
                except ValueError as exc:
                    self.message = str(exc)
            return True

        if ch in (27, ord("q"), ord("Q")):
            if self.discard and ch == 27:
                self.discard = False
            elif self.discard or self.saved == self.values:
                return False
            else:
                self.discard = True
            return True
        self.discard = False
        if ch in (c.KEY_DOWN, 9, ord("j")):
            self.selected = (self.selected + 1) % len(ROWS)
        elif ch in (c.KEY_UP, c.KEY_BTAB, ord("k")):
            self.selected = (self.selected - 1) % len(ROWS)
        elif ch == c.KEY_HOME:
            self.selected = 0
        elif ch == c.KEY_END:
            self.selected = len(ROWS) - 1
        elif ch in (ord("u"), ord("U")) and key in self.values:
            self.values[key] = self.saved[key]
            self.message = "Saved value restored."
        elif ch in (ord("r"), ord("R")):
            self.values = DEFAULTS.copy()
            self.message = "Defaults loaded. S to save."
        elif ch in (ord("s"), ord("S")):
            try:
                self.original = save(self.values, self.original)
                self.saved = self.values.copy()
                self.message = "Saved. Reopen affected apps." if self.installed else "Saved. Run swin install."
            except (OSError, ValueError) as exc:
                self.message = f"Save failed: {exc}"
        elif key in self.states:
            if enter or ch == 32:
                self.toggle_service(key)
            elif ch in (c.KEY_LEFT, c.KEY_RIGHT, ord("h"), ord("l")):
                self.message = "Press Enter to change now."
        elif disabled_reason(self.values, key):
            self.message = disabled_reason(self.values, key)
        elif key in ("rate", "monitor_step", "dolphin_rate") and ch in (ord("a"), ord("A")):
            self.values[key] = "auto"
        elif key == "dolphin_rate" and ch in (ord("i"), ord("I")):
            self.values[key] = "inherit"
        elif key == "monitor_duration" and ch in (ord("o"), ord("O")):
            self.values[key] = "off"
        elif key in BOUNDS and (enter or 48 <= ch <= 57):
            self.edit = "" if enter else chr(ch)
        elif ch in (c.KEY_RIGHT, ord("l"), ord("+"), 32) or enter:
            self.values[key] = changed_value(key, self.values[key], 1)
        elif ch in (c.KEY_LEFT, ord("h"), ord("-")):
            self.values[key] = changed_value(key, self.values[key], -1)
        return True


def run(win):
    try:
        c.curs_set(0)
    except c.error:
        pass
    if hasattr(c, "set_escdelay"):
        c.set_escdelay(40)
    put(win, 0, 0, "Reading swin settings...")
    win.refresh()
    editor = Editor(win)
    while True:
        ready = editor.draw()
        ch = win.getch()
        if ch == c.KEY_RESIZE:
            continue
        if not ready:
            if ch in (ord("q"), ord("Q"), 27):
                return
        elif not editor.handle(ch):
            return


if __name__ == "__main__":
    if not sys.stdin.isatty() or not sys.stdout.isatty() or os.environ.get("TERM", "dumb") == "dumb":
        sys.exit("swin ui needs an interactive terminal. Use 'swin config' for plain text.")
    try:
        c.wrapper(run)
    except KeyboardInterrupt:
        pass
    except c.error as error:
        sys.exit(f"swin: Terminal unavailable ({error}). Use 'swin config'.")
    except (OSError, ValueError) as error:
        sys.exit(f"swin: {error}\nCheck {CONFIG} or use 'swin config reset'.")
