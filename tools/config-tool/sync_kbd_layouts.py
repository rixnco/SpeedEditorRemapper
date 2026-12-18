#!/usr/bin/env python3
"""Copies kbd_layouts.json into tools/config-web/kbd_layouts.js, so both
tools use the same keyboard layouts. With --check, only checks (exit
code 1 on a problem): the web copy is up to date, every key a layout
names is in the web tool's output list, and every name of every layout
reads back as its key (and the preferred name is the one written)."""

import argparse
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.join(HERE, "kbd_layouts.json")
TARGET = os.path.join(HERE, "..", "config-web", "kbd_layouts.js")
USAGES_JS = os.path.join(HERE, "..", "config-web", "usages.js")

HEADER = (
    "// Keyboard layouts of the key names. Generated from\n"
    "// tools/config-tool/kbd_layouts.json by sync_kbd_layouts.py: edit the\n"
    "// JSON file, not this one.\n\n"
)


def expected():
    with open(SOURCE, encoding="utf-8") as f:
        layouts = json.load(f)
    return HEADER + "const kbd_layouts = " + json.dumps(layouts, indent=4, ensure_ascii=False) + \
        ";\n\nexport default kbd_layouts;\n"


def check_names():
    """Problems with the layouts' names (empty list if none)."""
    sys.path.insert(0, HERE)
    import usage_names

    with open(USAGES_JS, encoding="utf-8") as f:
        js = f.read()
    target = js[js.index("'target': {"):]
    web_keys = {int(u, 16) for u in re.findall(r'"(0x0007[0-9a-f]{4})"', target)}

    problems = []
    for layout, definition in usage_names.LAYOUTS.items():
        usage_names.set_layout(layout)
        for key, names in definition["keys"].items():
            usage = usage_names.PAGE_KEYBOARD | int(key, 16)
            if usage not in web_keys:
                problems.append("{}: {} ({}) is not in the web output list".format(layout, key, names[0]))
            for name in names:
                if not name.strip():
                    problems.append("{}: empty name for {}".format(layout, key))
                    continue
                try:
                    got = usage_names.name_to_usage(name, "target")
                except ValueError as e:
                    problems.append("{}: '{}': {}".format(layout, name, e))
                    continue
                if got != usage:
                    problems.append("{}: '{}' reads as 0x{:08x}, not {}".format(layout, name, got, key))
            if usage_names.usage_to_name(usage) not in (names[0], "Key " + names[0]):
                problems.append("{}: {} is written '{}', not '{}'".format(
                    layout, key, usage_names.usage_to_name(usage), names[0]))
    usage_names.set_layout("us")
    return problems


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="only check the web copy")
    args = parser.parse_args()
    text = expected()
    if args.check:
        try:
            with open(TARGET, encoding="utf-8") as f:
                current = f.read()
        except FileNotFoundError:
            current = None
        problems = check_names()
        if current != text:
            problems.insert(0, "tools/config-web/kbd_layouts.js is not up to date: run sync_kbd_layouts.py")
        for p in problems:
            print(p)
        if problems:
            sys.exit(1)
        print("OK: web copy up to date, every layout name present and read back")
        return
    with open(TARGET, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    print("Wrote " + os.path.normpath(TARGET))


if __name__ == "__main__":
    main()
