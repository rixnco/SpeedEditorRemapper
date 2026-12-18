#!/usr/bin/env python3
# Uploads a JSON configuration to the Speed Editor remapper and saves it
# to its flash.
#
# Based on hid-remapper's config-tool (set_config.py),
# Copyright (c) 2023 Jacek Fedorynski, MIT License (see common.py).

import argparse
import json
import struct
import sys

from common import *
from usage_names import LAYOUTS, name_to_usage, set_layout


def usage_field(mapping, name, role):
    # "source": "CAM1" (readable) or "source_usage": "0xff020033" (hex).
    if name in mapping:
        return name_to_usage(mapping[name], role)
    if name + "_usage" in mapping:
        return int(mapping[name + "_usage"], 16)
    raise Exception("Mapping without {}: {}".format(name, json.dumps(mapping)))


def mapping_layer_mask(mapping):
    if "layers" in mapping:
        return layer_list_to_mask(mapping["layers"])
    return 1 << layer_number(mapping.get("layer", 0))


def build_packets(config):
    """The packets that load the config, from SET_CONFIG to the last
    macro item. Returns (packets, number of mappings)."""
    packets = []

    version = config.get("version", CONFIG_VERSION)
    if version != CONFIG_VERSION:
        raise Exception("Unsupported config version {} (this tool: {}).".format(version, CONFIG_VERSION))

    unmapped_passthrough_layer_mask = layer_list_to_mask(
        config.get("unmapped_passthrough_layers", list(range(NLAYERS))))
    unmapped_jog_passthrough_layer_mask = layer_list_to_mask(
        config.get("unmapped_jog_passthrough_layers", list(range(NLAYERS))))
    flags = CAM_LED_BLINK_FLAG if config.get("cam_led_blink", False) else 0
    flags |= EXCLUSIVE_STICKY_LAYERS_FLAG if config.get("exclusive_sticky_layers", True) else 0
    macro_entry_duration = config.get("macro_entry_duration", DEFAULT_MACRO_ENTRY_DURATION) - 1
    if not 0 <= macro_entry_duration <= 255:
        raise Exception("macro_entry_duration must be 1..256")
    packets.append(
        make_packet(
            SET_CONFIG,
            struct.pack(
                "<BHLBLHB",
                flags,
                unmapped_passthrough_layer_mask,
                config.get("double_tap_window", DEFAULT_DOUBLE_TAP_WINDOW),
                config.get("interval_override", 0),
                config.get("tap_hold_threshold", DEFAULT_TAP_HOLD_THRESHOLD),
                unmapped_jog_passthrough_layer_mask,
                macro_entry_duration,
            ),
        )
    )

    packets.append(make_packet(CLEAR_MAPPING))

    mappings = config.get("mappings", [])
    for mapping in mappings:
        target_usage = usage_field(mapping, "target", "target")
        source_usage = usage_field(mapping, "source", "source")
        flags = 0
        flags |= STICKY_FLAG if mapping.get("sticky", False) else 0
        flags |= TAP_FLAG if mapping.get("tap", False) else 0
        flags |= HOLD_FLAG if mapping.get("hold", False) else 0
        flags |= DOUBLE_TAP_FLAG if mapping.get("double_tap", False) else 0
        hub_ports = ((mapping.get("target_port", 0) & 0x0F) << 4) | (
            mapping.get("source_port", 0) & 0x0F
        )
        packets.append(
            make_packet(
                ADD_MAPPING,
                struct.pack(
                    "<LLlHBB",
                    target_usage,
                    source_usage,
                    mapping.get("scaling", DEFAULT_SCALING),
                    mapping_layer_mask(mapping),
                    flags,
                    hub_ports,
                ),
            )
        )

    packets.append(make_packet(CLEAR_MACROS))

    macros = config.get("macros", [])
    if len(macros) > NMACROS:
        raise Exception("Too many macros (max {})".format(NMACROS))
    for macro_index, macro in enumerate(macros):
        # Steps separated by 0, as in hid-remapper.
        flat_zero_separated = [
            usage
            for step in macro
            for usage in [name_to_usage(item, "target") for item in step] + [0]
        ][:-1]
        for chunk in batched(flat_zero_separated, MACRO_ITEMS_IN_PACKET):
            packets.append(
                make_packet(
                    APPEND_TO_MACRO,
                    struct.pack(
                        "<BB6L",
                        macro_index,
                        len(chunk),
                        *(chunk + (0,) * (MACRO_ITEMS_IN_PACKET - len(chunk)))
                    ),
                )
            )

    return packets, len(mappings)


def main():
    parser = argparse.ArgumentParser(
        description="Load a JSON configuration into the Speed Editor remapper and save it to flash."
    )
    parser.add_argument("file", nargs="?", help="JSON file (default: standard input)")
    add_transport_arguments(parser)
    parser.add_argument(
        "--no-persist",
        action="store_true",
        help="don't save to flash: the config is lost at the next reboot",
    )
    parser.add_argument(
        "--dry-run",
        action="store_true",
        help="print the 'cfg <hex>' CLI commands instead of sending them",
    )
    parser.add_argument(
        "--layout",
        choices=sorted(LAYOUTS),
        help="keyboard layout of the key names in the file (default: its "
        "\"kbd_layout\", else us)",
    )
    args = parser.parse_args()

    if args.file:
        with open(args.file, encoding="utf-8") as f:
            config = json.load(f)
    else:
        sys.stdin.reconfigure(encoding="utf-8")
        config = json.load(sys.stdin)

    # Key names ("A", "1 (&)") are read in this layout; usages are key
    # positions, so the packets don't depend on it.
    set_layout(args.layout or config.get("kbd_layout", "us"))

    packets, mapping_count = build_packets(config)

    device = open_transport(args)
    try:
        device.send(make_packet(SUSPEND))
        for packet in packets:
            device.send(packet)

        if args.dry_run:
            if not args.no_persist:
                device.send(make_packet(PERSIST_CONFIG))
            device.send(make_packet(RESUME))
            return

        # Check that every mapping was taken (the table holds 256).
        data = device.request(make_packet(GET_CONFIG))
        (count,) = struct.unpack_from("<H", data, 8)
        if count != mapping_count:
            device.send(make_packet(RESUME))
            raise Exception(
                "The device took {} of the {} mappings.".format(count, mapping_count)
            )

        persist_config_return_code = PERSIST_CONFIG_SUCCESS
        if not args.no_persist:
            # 0 = the flash write is still in progress: read again (the
            # CLI transport writes before answering, so never 0 there).
            data = device.request(make_packet(PERSIST_CONFIG))
            deadline = time.monotonic() + PERSIST_TIMEOUT
            while data[0] == PERSIST_CONFIG_IN_PROGRESS and time.monotonic() < deadline:
                time.sleep(0.05)
                data = device.read_again()
            persist_config_return_code = data[0]
            if persist_config_return_code == PERSIST_CONFIG_IN_PROGRESS:
                device.send(make_packet(RESUME))
                raise Exception("The device did not finish writing the flash in {} s.".format(PERSIST_TIMEOUT))

        device.send(make_packet(RESUME))
    finally:
        device.close()

    if persist_config_return_code == PERSIST_CONFIG_SUCCESS:
        pass
    elif persist_config_return_code == PERSIST_CONFIG_CONFIG_TOO_BIG:
        raise Exception("Configuration too big to persist.")
    elif persist_config_return_code == PERSIST_CONFIG_WRITE_ERROR:
        raise Exception("Flash write error.")
    else:
        raise Exception(
            "Unknown PERSIST_CONFIG return code ({}).".format(persist_config_return_code)
        )


if __name__ == "__main__":
    try:
        main()
    except Exception as e:
        sys.exit("Error: {}".format(e))
