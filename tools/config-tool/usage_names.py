# Readable names for the 32-bit usages understood by the Speed Editor
# remapper firmware (see src/remap_usages.h).
#
#   0x0001_0030/31/38  mouse X / Y / wheel     "Mouse X", "Mouse wheel"
#   0x0007_xxxx        keyboard key            "C", "LCtrl", "F5", "Key Esc"
#   0x0007_MMkk        key with modifiers      "Ctrl+C", "Ctrl+Shift+F5", "AltGr+E"
#   0x0009_0001..0005  mouse buttons           "Mouse left", "Mouse back"
#   0x000C_xxxx        media (consumer) key    "Play/Pause", "Volume up"
#   0x000C_0238        horizontal mouse wheel  "Mouse pan"
#   0xFF02_00kk        Speed Editor key        "CAM1", "CLOSE_UP", "SE ESC"
#   0xFF03_0001..0003  jog wheel (source)      "Jog wheel", "Jog wheel +", "Jog wheel -"
#   0xFF05_00bb        Speed Editor LED        "LED CAM1", "LED LIVE_OWR"
#   0xFF05_0100..0102  JOG / SHTL / SCRL LEDs  "LED JOG"
#   0xFFF1_000n        layer n (1..9)          "Layer 1"
#   0xFFF2_000n        macro n (1..32)         "Macro 1"
#   0xFFF6_000n        layer n is active       "Layer 1 active", "Base active" (n = 0)
#
# Names are case-insensitive; spaces, '-' and '/' inside a name can be
# written as '_' ("CLOSE UP" = "CLOSE_UP", "LIVE O/WR" = "LIVE_OWR").
# A hex string ("0x000700e2") is always accepted.
#
# Without a prefix, a source name is looked up in the Speed Editor keys
# first and a target name in the keyboard keys first: "ESC" as a source
# is the Speed Editor's ESC key, as a target the keyboard's Escape. Use
# "SE ..." or "Key ..." to choose explicitly.
#
# Keyboard key names follow a keyboard layout (kbd_layouts.json): "us"
# by default, set_layout("fr") for AZERTY ("A" is then the key that types
# 'a' on a French keyboard, usage 0x14). Only the names change: usages
# are key positions, whatever the layout.

import json
import os
import re

PAGE_KEYBOARD = 0x00070000
PAGE_SE_KEY = 0xFF020000
PAGE_SE_LED = 0xFF050000
PAGE_LAYER = 0xFFF10000
PAGE_MACRO = 0xFFF20000
PAGE_LAYER_STATE = 0xFFF60000

# Modifiers of a keyboard target 0x0007_MMkk: bit n of MM is 0xE0+n.
# Names written, then other accepted names; Ctrl / Shift / Alt / Win
# without a side are the left ones, AltGr is the right Alt.
KEY_MODIFIERS = [
    ("Ctrl", ["LCtrl", "Control", "LControl"]),
    ("Shift", ["LShift"]),
    ("Alt", ["LAlt"]),
    ("Win", ["LWin", "GUI", "LGUI", "Cmd", "Meta"]),
    ("RCtrl", ["RControl"]),
    ("RShift", []),
    ("AltGr", ["RAlt"]),
    ("RWin", ["RGUI"]),
]
_MODIFIER_BITS = {n.upper(): bit for bit, (name, aliases) in enumerate(KEY_MODIFIERS)
                  for n in [name] + aliases}

NLAYERS = 10      # base layer (0) + layers 1..9
NMACROS = 32

# Jog wheel (sources), mouse and media keys (targets): name, usage,
# other accepted names. Must match src/remap_usages.*.
OTHER_USAGES = [
    ("Jog wheel", 0xFF030001, []),
    ("Jog wheel +", 0xFF030002, ["Jog wheel CW"]),
    ("Jog wheel -", 0xFF030003, ["Jog wheel CCW"]),
    ("Mouse X", 0x00010030, []),
    ("Mouse Y", 0x00010031, []),
    ("Mouse wheel", 0x00010038, ["Wheel"]),
    ("Mouse pan", 0x000C0238, ["Mouse horizontal wheel", "Pan"]),
    ("Mouse left", 0x00090001, ["Mouse button 1"]),
    ("Mouse right", 0x00090002, ["Mouse button 2"]),
    ("Mouse middle", 0x00090003, ["Mouse button 3"]),
    ("Mouse back", 0x00090004, ["Mouse button 4"]),
    ("Mouse forward", 0x00090005, ["Mouse button 5"]),
    ("Brightness up", 0x000C006F, []),
    ("Brightness down", 0x000C0070, []),
    ("Fast forward", 0x000C00B3, []),
    ("Rewind", 0x000C00B4, []),
    ("Next track", 0x000C00B5, ["Next"]),
    ("Previous track", 0x000C00B6, ["Previous"]),
    ("Stop", 0x000C00B7, []),
    ("Play/Pause", 0x000C00CD, ["Play Pause", "Play"]),
    ("Mute", 0x000C00E2, []),
    ("Volume up", 0x000C00E9, ["Volume +"]),
    ("Volume down", 0x000C00EA, ["Volume -"]),
]

# src/sed_key.h
SE_KEYS = {
    "SMART_INSRT": 0x01,
    "APPND": 0x02,
    "RIPL_OWR": 0x03,
    "CLOSE_UP": 0x04,
    "PLACE_ON_TOP": 0x05,
    "SRC_OWR": 0x06,
    "IN": 0x07,
    "OUT": 0x08,
    "TRIM_IN": 0x09,
    "TRIM_OUT": 0x0A,
    "ROLL": 0x0B,
    "SLIP_SRC": 0x0C,
    "SLIP_DEST": 0x0D,
    "TRANS_DUR": 0x0E,
    "CUT": 0x0F,
    "DIS": 0x10,
    "SMTH_CUT": 0x11,
    "SOURCE": 0x1A,
    "TIMELINE": 0x1B,
    "SHTL": 0x1C,
    "JOG": 0x1D,
    "SCRL": 0x1E,
    "SYNC_BIN": 0x1F,
    "TRANS": 0x22,
    "VIDEO_ONLY": 0x25,
    "AUDIO_ONLY": 0x26,
    "RIPL_DEL": 0x2B,
    "AUDIO_LEVEL": 0x2C,
    "FULL_VIEW": 0x2D,
    "SNAP": 0x2E,
    "SPLIT": 0x2F,
    "LIVE_OWR": 0x30,
    "ESC": 0x31,
    "CAM1": 0x33,
    "CAM2": 0x34,
    "CAM3": 0x35,
    "CAM4": 0x36,
    "CAM5": 0x37,
    "CAM6": 0x38,
    "CAM7": 0x39,
    "CAM8": 0x3A,
    "CAM9": 0x3B,
    "STOP_PLAY": 0x3C,
}

# Bits of the Speed Editor's LED report 2 (bmd.py by Sylvain Munaut), then the
# jog mode LEDs of report 4 at 0x100.
SE_LEDS = {
    "CLOSE_UP": 0,
    "CUT": 1,
    "DIS": 2,
    "SMTH_CUT": 3,
    "TRANS": 4,
    "SNAP": 5,
    "CAM7": 6,
    "CAM8": 7,
    "CAM9": 8,
    "LIVE_OWR": 9,
    "CAM4": 10,
    "CAM5": 11,
    "CAM6": 12,
    "VIDEO_ONLY": 13,
    "CAM1": 14,
    "CAM2": 15,
    "CAM3": 16,
    "AUDIO_ONLY": 17,
    "JOG": 0x100,
    "SHTL": 0x101,
    "SCRL": 0x102,
}


def _keyboard_names():
    names = {}
    for i, c in enumerate("ABCDEFGHIJKLMNOPQRSTUVWXYZ"):
        names[c] = 0x04 + i
    for i, c in enumerate("1234567890"):
        names[c] = 0x1E + i
    for i in range(12):
        names["F%d" % (i + 1)] = 0x3A + i
    for i in range(12):
        names["F%d" % (i + 13)] = 0x68 + i
    for i, c in enumerate("123456789"):
        names["KP" + c] = 0x59 + i
    names.update(
        {
            "ENTER": 0x28,
            "ESC": 0x29,
            "BACKSPACE": 0x2A,
            "TAB": 0x2B,
            "SPACE": 0x2C,
            "MINUS": 0x2D,
            "-": 0x2D,
            "EQUAL": 0x2E,
            "=": 0x2E,
            "LEFT_BRACKET": 0x2F,
            "[": 0x2F,
            "RIGHT_BRACKET": 0x30,
            "]": 0x30,
            "BACKSLASH": 0x31,
            "\\": 0x31,
            "SEMICOLON": 0x33,
            ";": 0x33,
            "QUOTE": 0x34,
            "'": 0x34,
            "GRAVE": 0x35,
            "`": 0x35,
            "COMMA": 0x36,
            ",": 0x36,
            "PERIOD": 0x37,
            ".": 0x37,
            "SLASH": 0x38,
            "/": 0x38,
            "CAPS_LOCK": 0x39,
            "PRINT_SCREEN": 0x46,
            "SCROLL_LOCK": 0x47,
            "PAUSE": 0x48,
            "INSERT": 0x49,
            "HOME": 0x4A,
            "PAGE_UP": 0x4B,
            "DELETE": 0x4C,
            "END": 0x4D,
            "PAGE_DOWN": 0x4E,
            "RIGHT": 0x4F,
            "LEFT": 0x50,
            "DOWN": 0x51,
            "UP": 0x52,
            "NUM_LOCK": 0x53,
            "KP_SLASH": 0x54,
            "KP_ASTERISK": 0x55,
            "KP_MINUS": 0x56,
            "KP_PLUS": 0x57,
            "KP_ENTER": 0x58,
            "KP0": 0x62,
            "KP_PERIOD": 0x63,
            "MENU": 0x65,
            "LCTRL": 0xE0,
            "LSHIFT": 0xE1,
            "LALT": 0xE2,
            "LGUI": 0xE3,
            "RCTRL": 0xE4,
            "RSHIFT": 0xE5,
            "RALT": 0xE6,
            "RGUI": 0xE7,
        }
    )
    # Aliases.
    for alias, name in {
        "ESCAPE": "ESC",
        "RETURN": "ENTER",
        "DEL": "DELETE",
        "INS": "INSERT",
        "PGUP": "PAGE_UP",
        "PGDN": "PAGE_DOWN",
        "CTRL": "LCTRL",
        "SHIFT": "LSHIFT",
        "ALT": "LALT",
        "GUI": "LGUI",
        "WIN": "LGUI",
        "CMD": "LGUI",
        "LWIN": "LGUI",
        "LCMD": "LGUI",
        "RWIN": "RGUI",
        "RCMD": "RGUI",
        "ALTGR": "RALT",
    }.items():
        names[alias] = names[name]
    return {k: PAGE_KEYBOARD | v for k, v in names.items()}


KEYBOARD_US = _keyboard_names()

with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "kbd_layouts.json"),
          encoding="utf-8") as _f:
    LAYOUTS = {k: v for k, v in json.load(_f).items() if not k.startswith("_")}

_US_DISPLAY = {
    "LCTRL": "LCtrl",
    "LSHIFT": "LShift",
    "LALT": "LAlt",
    "LGUI": "LGui",
    "RCTRL": "RCtrl",
    "RSHIFT": "RShift",
    "RALT": "RAlt",
    "RGUI": "RGui",
}

KEYBOARD = {}             # normalized name -> usage, current layout
_KEYBOARD_REVERSE = {}    # usage -> preferred name, current layout
layout = "us"


def set_layout(name):
    """Selects the keyboard layout of the key names ("us", "fr")."""
    global KEYBOARD, _KEYBOARD_REVERSE, layout
    if name not in LAYOUTS:
        raise ValueError("Unknown keyboard layout '{}' ({})".format(name, ", ".join(LAYOUTS)))
    keys = {PAGE_KEYBOARD | int(k, 16): names for k, names in LAYOUTS[name]["keys"].items()}
    renamed = {_normalize(n) for names in keys.values() for n in names}
    table = {n: u for n, u in KEYBOARD_US.items() if u not in keys and n not in renamed}
    reverse = {}
    for n, u in table.items():
        reverse.setdefault(u, _US_DISPLAY.get(n, n))
    for u, names in keys.items():
        for n in names:
            table[_normalize(n)] = u
        reverse[u] = names[0]
    KEYBOARD, _KEYBOARD_REVERSE, layout = table, reverse, name


def _normalize(text):
    # "close up" / "LIVE O/WR" / "smth-cut" -> "CLOSE_UP" / "LIVE_OWR" / "SMTH_CUT"
    text = text.strip().upper()
    if len(text) > 1:
        text = text.replace("/", "")
        text = re.sub(r"[\s\-]+", "_", text)
    return text


def _lookup(table, name, page):
    key = _normalize(name)
    if key in table:
        return page | table[key]
    return None


def name_to_usage(name, role):
    """Converts a usage name or a hex string to a 32-bit usage.

    role is "source" or "target": it decides whether an unprefixed name
    is first looked up in the Speed Editor keys or in the keyboard keys.
    """
    if isinstance(name, int):
        return name
    text = name.strip()
    if re.fullmatch(r"0[xX][0-9a-fA-F]{1,8}", text):
        return int(text, 16)

    # "Ctrl+Shift+S": modifiers, then a keyboard key.
    mods = 0
    while True:
        m = re.fullmatch(r"([A-Za-z]+)\s*\+\s*(.+)", text)
        if not m or m.group(1).upper() not in _MODIFIER_BITS:
            break
        mods |= 1 << _MODIFIER_BITS[m.group(1).upper()]
        text = m.group(2).strip()
    if mods:
        usage = name_to_usage(text, "target")
        if (usage & 0xFFFF0000) != PAGE_KEYBOARD or usage & 0xFF00:
            raise ValueError("'{}': modifiers go with a keyboard key".format(name))
        return usage | (mods << 8)

    words = text.split()
    head = words[0].upper() if words else ""
    rest = " ".join(words[1:])

    if re.fullmatch(r"BASE(\s+LAYER)?\s+ACTIVE", text, re.IGNORECASE):
        return PAGE_LAYER_STATE | 0
    m = re.fullmatch(r"LAYER\s*(\d+)(\s+ACTIVE)?", text, re.IGNORECASE)
    if m:
        n = int(m.group(1))
        if m.group(2):
            if 0 <= n < NLAYERS:
                return PAGE_LAYER_STATE | n
        elif 1 <= n < NLAYERS:
            return PAGE_LAYER | n
        raise ValueError("Invalid layer in '{}'".format(name))

    m = re.fullmatch(r"MACRO\s*(\d+)", text, re.IGNORECASE)
    if m:
        n = int(m.group(1))
        if 1 <= n <= NMACROS:
            return PAGE_MACRO | n
        raise ValueError("Invalid macro in '{}'".format(name))

    if head == "LED" and rest:
        usage = _lookup(SE_LEDS, rest, PAGE_SE_LED)
        if usage is None:
            raise ValueError("Unknown LED '{}'".format(rest))
        return usage
    if head == "SE" and rest:
        usage = _lookup(SE_KEYS, rest, PAGE_SE_KEY)
        if usage is None:
            raise ValueError("Unknown Speed Editor key '{}'".format(rest))
        return usage
    if head in ("KEY", "KB") and rest:
        usage = _lookup(KEYBOARD, rest, 0)
        if usage is None:
            raise ValueError("Unknown keyboard key '{}'".format(rest))
        return usage

    other = _OTHER.get(_normalize(text))
    if other is not None:
        return other

    se = _lookup(SE_KEYS, text, PAGE_SE_KEY)
    kb = _lookup(KEYBOARD, text, 0)
    first, second = (se, kb) if role == "source" else (kb, se)
    if first is not None:
        return first
    if second is not None:
        return second
    raise ValueError("Unknown usage name '{}'".format(name))


set_layout("us")

_SE_KEYS_REVERSE = {v: k for k, v in SE_KEYS.items()}
_OTHER = {_normalize(n): u for name, u, aliases in OTHER_USAGES for n in [name] + aliases}
_OTHER_REVERSE = {u: name for name, u, _ in OTHER_USAGES}
_SE_LEDS_REVERSE = {v: k for k, v in SE_LEDS.items()}


def usage_to_name(usage):
    """Readable name of a usage, or its hex form when it has none.

    The names are unambiguous: they read back as the same usage whatever
    the role.
    """
    page = usage & 0xFFFF0000
    low = usage & 0xFFFF
    if page == PAGE_KEYBOARD and low & 0xFF00:
        mods = [KEY_MODIFIERS[bit][0] for bit in range(8) if low & (0x100 << bit)]
        key = usage & ~0xFF00
        return "+".join(mods + [usage_to_name(key)]) if (low & 0xFF) else "+".join(mods)
    if page == PAGE_KEYBOARD and usage in _KEYBOARD_REVERSE:
        name = _KEYBOARD_REVERSE[usage]
        if _normalize(name) in SE_KEYS:     # e.g. ESC
            return "Key " + name
        return name
    if page == PAGE_SE_KEY and low in _SE_KEYS_REVERSE:
        name = _SE_KEYS_REVERSE[low]
        if _normalize(name) in KEYBOARD:    # e.g. ESC
            return "SE " + name
        return name
    if page == PAGE_SE_LED and low in _SE_LEDS_REVERSE:
        return "LED " + _SE_LEDS_REVERSE[low]
    if page == PAGE_LAYER and 1 <= low < NLAYERS:
        return "Layer %d" % low
    if page == PAGE_MACRO and 1 <= low <= NMACROS:
        return "Macro %d" % low
    if page == PAGE_LAYER_STATE and low == 0:
        return "Base active"
    if page == PAGE_LAYER_STATE and low < NLAYERS:
        return "Layer %d active" % low
    if usage in _OTHER_REVERSE:
        return _OTHER_REVERSE[usage]
    return "0x%08x" % usage
