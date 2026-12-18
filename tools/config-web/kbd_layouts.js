// Keyboard layouts of the key names. Generated from
// tools/config-tool/kbd_layouts.json by sync_kbd_layouts.py: edit the
// JSON file, not this one.

const kbd_layouts = {
    "_comment": [
        "Keyboard layouts for the readable key names of the configuration tools.",
        "A USB keyboard sends key positions (HID usages), named after a US QWERTY",
        "keyboard; the OS turns them into characters with its own layout. A layout",
        "here renames the keys whose character differs from US: 'keys' maps a HID",
        "keyboard usage id to its names in that layout, the first one being the name",
        "displayed and written. Every US name of these keys, and any US name equal to",
        "one of these names, is dropped; the other US names stay (Enter, F1, LCtrl...).",
        "'shift' (optional): the character a key types with Shift, drawn above its",
        "name on the keyboard of the web tool; not a name.",
        "Edit this file, then run sync_kbd_layouts.py to update tools/config-web."
    ],
    "us": {
        "description": "US (QWERTY)",
        "keys": {}
    },
    "fr": {
        "description": "French (AZERTY)",
        "keys": {
            "0x04": [
                "Q"
            ],
            "0x14": [
                "A"
            ],
            "0x1a": [
                "Z"
            ],
            "0x1d": [
                "W"
            ],
            "0x10": [
                ","
            ],
            "0x33": [
                "M"
            ],
            "0x1e": [
                "1 (&)",
                "1",
                "&"
            ],
            "0x1f": [
                "2 (é)",
                "2",
                "é"
            ],
            "0x20": [
                "3 (\")",
                "3",
                "\""
            ],
            "0x21": [
                "4 (')",
                "4",
                "'"
            ],
            "0x22": [
                "5 (()",
                "5",
                "("
            ],
            "0x23": [
                "6 (-)",
                "6",
                "-"
            ],
            "0x24": [
                "7 (è)",
                "7",
                "è"
            ],
            "0x25": [
                "8 (_)",
                "8",
                "_"
            ],
            "0x26": [
                "9 (ç)",
                "9",
                "ç"
            ],
            "0x27": [
                "0 (à)",
                "0",
                "à"
            ],
            "0x2d": [
                ")"
            ],
            "0x2e": [
                "="
            ],
            "0x2f": [
                "^"
            ],
            "0x30": [
                "$"
            ],
            "0x31": [
                "* (US \\)"
            ],
            "0x32": [
                "*"
            ],
            "0x34": [
                "ù"
            ],
            "0x35": [
                "²"
            ],
            "0x36": [
                ";"
            ],
            "0x37": [
                ":"
            ],
            "0x38": [
                "!"
            ],
            "0x64": [
                "<"
            ],
            "0xe6": [
                "AltGr",
                "RAlt"
            ]
        },
        "shift": {
            "0x10": "?",
            "0x2d": "°",
            "0x2e": "+",
            "0x2f": "¨",
            "0x30": "£",
            "0x31": "µ",
            "0x32": "µ",
            "0x34": "%",
            "0x36": ".",
            "0x37": "/",
            "0x38": "§",
            "0x64": ">"
        }
    }
};

export default kbd_layouts;
