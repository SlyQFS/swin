"""Personal swin settings, shared by the configuration command and terminal editor."""
import os
import stat
import sys
import tempfile
from pathlib import Path

DEFAULTS = {
    "smooth": "1",
    "rate": "auto",
    "dolphin_rate": "inherit",
    "dolphin_speed": "100",
    "settings_glass": "0",
    "settings_opacity": "80",
    "scroll": "1",
    "duration": "120",
    "monitor_smooth": "1",
    "monitor_glass": "1",
    "monitor_duration": "150",
    "monitor_step": "auto",
    "opacity": "90",
    "table_background": "glass",
}
# The original four modes remain valid in old profiles and in 'swin config monitor'.
MONITOR_MODES = {"both": ("1", "1"), "glass": ("0", "1"),
                 "low": ("1", "0"), "stock": ("0", "0")}
CHOICES = {
    "smooth": ("0", "1"),
    "scroll": ("0", "1"),
    "settings_glass": ("0", "1"),
    "monitor_smooth": ("0", "1"),
    "monitor_glass": ("0", "1"),
    "monitor": tuple(MONITOR_MODES),
    "table_background": ("glass", "native"),
}
BOUNDS = {"rate": (24, 500), "duration": (85, 160), "monitor_duration": (85, 160),
          "monitor_step": (15, 150), "opacity": (65, 100),
          "dolphin_rate": (24, 500), "dolphin_speed": (50, 200), "settings_opacity": (65, 100)}
config_dir = Path(os.environ.get("XDG_CONFIG_HOME") or ".")
if not config_dir.is_absolute():
    config_dir = Path.home() / ".config"
CONFIG = config_dir / "swin/settings.conf"


def validate(key, value):
    if key in CHOICES:
        if value in CHOICES[key]:
            return value
        raise ValueError(f"{key} accepts " + ", ".join(CHOICES[key]))
    if key not in BOUNDS:
        raise ValueError("Unknown setting. Available keys: " + ", ".join(DEFAULTS))
    if key == "dolphin_rate" and value in ("inherit", "auto"):
        return value
    if key in ("rate", "monitor_step") and value == "auto":
        return value
    if key == "monitor_duration" and value == "off":
        return value
    low, high = BOUNDS[key]
    if value.isascii() and value.isdecimal() and len(value) <= 3 and low <= int(value) <= high:
        return str(int(value))
    suffix = {"rate": " or auto", "monitor_step": " or auto", "monitor_duration": " or off",
              "dolphin_rate": ", auto or inherit"}.get(key, "")
    raise ValueError(f"{key} accepts {low}..{high}{suffix}")


def read_raw():
    try:
        info = CONFIG.lstat()
    except FileNotFoundError:
        return None
    if not stat.S_ISREG(info.st_mode) or info.st_size > 4096:
        raise ValueError(f"Expected a regular file up to 4096 bytes at {CONFIG}")
    return CONFIG.read_bytes()


def assign(settings, key, value):
    if key == "settings_opacity" and value == "off":
        settings["settings_glass"] = "0"
        return
    value = validate(key, value)
    if key == "monitor":
        settings["monitor_smooth"], settings["monitor_glass"] = MONITOR_MODES[value]
    else:
        settings[key] = value


def parse(data):
    settings = DEFAULTS.copy()
    if data is not None:
        for i, line in enumerate(data.decode("utf-8").splitlines(), 1):
            if not line.strip() or line.lstrip().startswith("#"):
                continue
            key, sep, value = line.partition("=")
            if not sep:
                raise ValueError(f"Expected key=value on line {i}")
            try:
                assign(settings, key.strip(), value.strip())
            except ValueError as exc:
                raise ValueError(f"Line {i}: {exc}") from exc
    return settings


def serialize(settings):
    return "".join(f"{key}={validate(key, settings[key])}\n" for key in DEFAULTS)


def write_atomic(path, data):
    tmp = None
    try:
        with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as handle:
            tmp = Path(handle.name)
            handle.write(data)
            handle.flush()
            os.fsync(handle.fileno())
        tmp.replace(path)
    finally:
        if tmp is not None:
            tmp.unlink(missing_ok=True)


def save(settings, original):
    import fcntl

    data = serialize(settings).encode("utf-8")
    CONFIG.parent.mkdir(parents=True, mode=0o700, exist_ok=True)
    directory = os.open(CONFIG.parent, os.O_RDONLY | os.O_DIRECTORY)
    try:
        fcntl.flock(directory, fcntl.LOCK_EX)
        if read_raw() != original:
            raise ValueError("Settings changed on disk. Reopen the editor before saving.")
        if data != original:
            if original is not None:
                write_atomic(CONFIG.with_suffix(".conf.bak"), original)
            write_atomic(CONFIG, data)
    finally:
        os.close(directory)
    return data


def main(args):
    if args in (["-h"], ["--help"]):
        print("swin config [path | reset | KEY [VALUE]]")
        print("monitor [both | low | glass | stock] sets monitor_smooth and monitor_glass together.")
        print(serialize(DEFAULTS), end="")
        return
    if args == ["path"]:
        print(CONFIG)
        return
    raw = read_raw()
    if args == ["reset"]:
        save(DEFAULTS, raw)
        print("Defaults saved. Reopen affected apps.")
        return
    settings = parse(raw)
    if not args:
        print(serialize(settings), end="")
    elif args == ["monitor"]:
        pair = settings["monitor_smooth"], settings["monitor_glass"]
        print(next(mode for mode, flags in MONITOR_MODES.items() if flags == pair))
    elif len(args) == 1 and args[0] in settings:
        print(settings[args[0]])
    elif len(args) == 2:
        key, value = args
        assign(settings, key, value)
        save(settings, raw)
        if key == "settings_opacity" and value == "off":
            key = "settings_glass"
        print(f"{key}={settings.get(key, value)}")
    else:
        raise ValueError("Usage: swin config [path | reset | KEY [VALUE]]")


if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except (OSError, ValueError) as exc:
        sys.exit(f"swin: {exc}")
