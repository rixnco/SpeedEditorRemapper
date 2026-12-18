#!/usr/bin/env python3
# Reads the configuration of the Speed Editor remapper and prints it as
# JSON, in the format set_config.py reads.
#
# Based on hid-remapper's config-tool (get_config.py),
# Copyright (c) 2023 Jacek Fedorynski, MIT License (see common.py).

import argparse
import json
import struct
import sys

from common import *
import usage_names
from usage_names import LAYOUTS, usage_to_name, set_layout


def main():
    parser = argparse.ArgumentParser(
        description="Print the Speed Editor remapper's configuration as JSON."
    )
    add_transport_arguments(parser)
    parser.add_argument(
        "--layout",
        choices=sorted(LAYOUTS),
        default="us",
        help="keyboard layout of the key names in the _comment fields (default: us)",
    )
    args = parser.parse_args()
    set_layout(args.layout)

    device = open_transport(args)
    try:
        config = read_config(device)
    finally:
        device.close()
    sys.stdout.reconfigure(encoding="utf-8")
    print(json.dumps(config, indent=4, ensure_ascii=False))


def read_config(device):
    data = device.request(make_packet(GET_CONFIG))
    (
        version,
        flags,
        unmapped_passthrough_layer_mask,
        double_tap_window,
        mapping_count,
        our_usage_count,
        their_usage_count,
        interval_override,
        tap_hold_threshold,
        unmapped_jog_passthrough_layer_mask,
        macro_entry_duration,
        quirk_count,
    ) = struct.unpack_from("<BBHLHLLBLHBH", data)

    if version != CONFIG_VERSION:
        raise Exception(
            "The device uses config version {}, this tool version {}.".format(
                version, CONFIG_VERSION
            )
        )

    config = {
        "version": version,
        "kbd_layout": usage_names.layout,
        "unmapped_passthrough_layers": mask_to_layer_list(unmapped_passthrough_layer_mask),
        "unmapped_jog_passthrough_layers": mask_to_layer_list(unmapped_jog_passthrough_layer_mask),
        "tap_hold_threshold": tap_hold_threshold,
        "double_tap_window": double_tap_window,
        "macro_entry_duration": macro_entry_duration + 1,
        "cam_led_blink": bool(flags & CAM_LED_BLINK_FLAG),
        "exclusive_sticky_layers": bool(flags & EXCLUSIVE_STICKY_LAYERS_FLAG),
        "interval_override": interval_override,
        "mappings": [],
        "macros": [],
    }

    for i in range(mapping_count):
        data = device.request(make_packet(GET_MAPPING, struct.pack("<L", i)))
        (
            target_usage,
            source_usage,
            scaling,
            layer_mask,
            mapping_flags,
            hub_ports,
        ) = struct.unpack_from("<LLlHBB", data)
        layers = mask_to_layer_list(layer_mask)
        options = [
            name
            for flag, name in (
                (STICKY_FLAG, "sticky"),
                (TAP_FLAG, "tap"),
                (HOLD_FLAG, "hold"),
                (DOUBLE_TAP_FLAG, "double tap"),
            )
            if mapping_flags & flag
        ]
        comment = "{} -> {} (layer{} {}){}".format(
            usage_to_name(source_usage),
            usage_to_name(target_usage),
            "s" if len(layers) != 1 else "",
            layers_text(layers),
            "".join(", " + o for o in options),
        )
        config["mappings"].append(
            {
                "_comment": comment,
                "source_usage": "{0:#010x}".format(source_usage),
                "target_usage": "{0:#010x}".format(target_usage),
                "layers": layers,
                "sticky": (mapping_flags & STICKY_FLAG) != 0,
                "tap": (mapping_flags & TAP_FLAG) != 0,
                "hold": (mapping_flags & HOLD_FLAG) != 0,
                "double_tap": (mapping_flags & DOUBLE_TAP_FLAG) != 0,
                "scaling": scaling,
                "source_port": hub_ports & 0x0F,
                "target_port": (hub_ports >> 4) & 0x0F,
            }
        )

    macros = []
    for macro_i in range(NMACROS):
        macro = []
        i = 0
        keep_going = True
        while keep_going:
            data = device.request(
                make_packet(GET_MACRO, struct.pack("<LL", macro_i, i))
            )
            nitems, *usages = struct.unpack_from("<B6L", data)
            if nitems < MACRO_ITEMS_IN_PACKET:
                keep_going = False
            if (len(macro) == 0) and (nitems > 0):
                macro = [[]]
            for usage in usages[0:nitems]:
                if usage == 0:
                    macro.append([])
                else:
                    macro[-1].append("{0:#010x}".format(usage))
            i += MACRO_ITEMS_IN_PACKET
        macros.append(macro)

    # Drop the empty macros at the end.
    while macros and not macros[-1]:
        macros.pop()
    config["macros"] = macros
    if macros:
        config["_macros_comment"] = [
            "Macro {}: {}".format(
                n + 1,
                " then ".join(
                    "+".join(usage_to_name(int(u, 16)) for u in step) for step in macro
                ),
            )
            for n, macro in enumerate(macros)
            if macro
        ]

    return config


if __name__ == "__main__":
    try:
        main()
    except Exception as e:
        sys.exit("Error: {}".format(e))
