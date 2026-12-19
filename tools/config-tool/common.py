# Configuration protocol of the Speed Editor remapper firmware.
#
# Based on hid-remapper's config-tool (common.py):
#
#   MIT License
#
#   Copyright (c) 2023 Jacek Fedorynski
#
#   Permission is hereby granted, free of charge, to any person obtaining a copy
#   of this software and associated documentation files (the "Software"), to deal
#   in the Software without restriction, including without limitation the rights
#   to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
#   copies of the Software, and to permit persons to whom the Software is
#   furnished to do so, subject to the following conditions:
#
#   The above copyright notice and this permission notice shall be included in all
#   copies or substantial portions of the Software.
#
#   THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
#   IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
#   FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
#   AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
#   LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
#   OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
#   SOFTWARE.
#
# Differences: the device is found by its config collection (usage page
# 0xFF00, usage 0x30) whatever its VID/PID, our CONFIG_VERSION and command
# subset, mappings without hub ports (15 bytes), and a serial transport that sends the same packets through the
# firmware's "raw <hex>" CLI command.

import binascii
import itertools
import struct
import sys
import time

CONFIG_USAGE_PAGE = 0xFF00
CONFIG_USAGE = 0x0030

# Our format: 16-bit layer masks, base layer + layers 1..9 (hid-remapper:
# 8 bits).
CONFIG_VERSION = 1
CONFIG_SIZE = 32
REPORT_ID_CONFIG = 100

# Built-in values of the firmware (src/remap_config.cpp).
DEFAULT_DOUBLE_TAP_WINDOW = 250000     # us; in hid-remapper's partial_scroll_timeout field
DEFAULT_TAP_HOLD_THRESHOLD = 200000
DEFAULT_SCALING = 1000
DEFAULT_MACRO_ENTRY_DURATION = 2    # in ms, as in the JSON (firmware value + 1)

# Layers: 0 = the base layer (active when no other layer is), 1..9.
NLAYERS = 10
NMACROS = 32
MACRO_ITEMS_IN_PACKET = 6

# Commands implemented by the firmware (same codes as hid-remapper).
SET_CONFIG = 2
GET_CONFIG = 3
CLEAR_MAPPING = 4
ADD_MAPPING = 5
GET_MAPPING = 6
PERSIST_CONFIG = 7
GET_OUR_USAGES = 8
GET_THEIR_USAGES = 9
SUSPEND = 10
RESUME = 11
CLEAR_MACROS = 15
APPEND_TO_MACRO = 16
GET_MACRO = 17
INVALID_COMMAND = 18

PERSIST_CONFIG_IN_PROGRESS = 0     # hid-remapper's UNKNOWN: read again
PERSIST_CONFIG_SUCCESS = 1
PERSIST_CONFIG_CONFIG_TOO_BIG = 2
PERSIST_CONFIG_WRITE_ERROR = 3      # ours
PERSIST_TIMEOUT = 10                # s

# Mapping flags.
STICKY_FLAG = 1 << 0
TAP_FLAG = 1 << 1
HOLD_FLAG = 1 << 2
DOUBLE_TAP_FLAG = 1 << 3     # ours

# Config flags. Bits 4..6 are hid-remapper's (unused here), bit 7 is ours.
IGNORE_AUTH_DEV_INPUTS_FLAG = 1 << 4
NORMALIZE_GAMEPAD_INPUTS_FLAG = 1 << 6
CAM_LED_BLINK_FLAG = 1 << 7
EXCLUSIVE_STICKY_LAYERS_FLAG = 1 << 3     # ours


def crc32(data):
    return binascii.crc32(data) & 0xFFFFFFFF


def make_packet(command, payload=b""):
    """32-byte set packet: version, command, 26 bytes of data, CRC32."""
    if len(payload) > 26:
        raise ValueError("Payload too long")
    data = struct.pack("<BB", CONFIG_VERSION, command) + payload.ljust(26, b"\0")
    return data + struct.pack("<L", crc32(data))


def check_answer(answer):
    """Checks a 32-byte answer (28 bytes of data, CRC32) and returns the data."""
    if len(answer) != CONFIG_SIZE:
        raise Exception("Bad answer length ({})".format(len(answer)))
    (crc,) = struct.unpack("<L", answer[28:])
    if crc32(answer[:28]) != crc:
        raise Exception("CRC mismatch")
    if answer[:28] == b"\xff" * 28:
        raise Exception("The device answered INVALID_COMMAND")
    return answer[:28]


class HidTransport:
    """Feature report 100 on the keyboard interface's config collection."""

    def __init__(self):
        try:
            import hid
        except ImportError:
            raise Exception(
                "The 'hid' module is missing: pip install -r requirements.txt"
            )
        devices = [
            d
            for d in hid.enumerate()
            if d["usage_page"] == CONFIG_USAGE_PAGE and d["usage"] == CONFIG_USAGE
        ]
        if len(devices) == 0:
            raise Exception("No Speed Editor remapper found (usage page 0xFF00, usage 0x30).")
        if len(devices) > 1:
            raise Exception("More than one Speed Editor remapper found.")
        self.device = hid.Device(path=devices[0]["path"])

    def send(self, packet):
        self.device.send_feature_report(bytes([REPORT_ID_CONFIG]) + packet)

    def request(self, packet):
        self.send(packet)
        # A read that fails (STALL, USB hiccup) is retried a few times.
        # PERSIST_CONFIG in progress is not a failure: it answers 0.
        attempts_left = 10
        delay = 0.002
        while True:
            try:
                data = bytes(self.device.get_feature_report(REPORT_ID_CONFIG, CONFIG_SIZE + 1))
            except Exception:
                data = b""
            if len(data) == CONFIG_SIZE + 1:
                return check_answer(data[1:])
            if len(data) == CONFIG_SIZE:
                return check_answer(data)
            attempts_left -= 1
            if attempts_left <= 0:
                raise Exception("No answer from the device (given up retrying)")
            time.sleep(delay)
            delay *= 2

    def read_again(self):
        # Another read of the last command's answer (PERSIST_CONFIG
        # in progress), without sending anything.
        data = bytes(self.device.get_feature_report(REPORT_ID_CONFIG, CONFIG_SIZE + 1))
        if len(data) == CONFIG_SIZE + 1:
            data = data[1:]
        return check_answer(data)

    def close(self):
        self.device.close()


class SerialTransport:
    """The same packets, through the firmware CLI: "raw <hex>" sends a
    packet and prints the answer as "< <hex>"."""

    def __init__(self, port, timeout=3.0):
        try:
            import serial
        except ImportError:
            raise Exception(
                "The 'serial' module is missing: pip install -r requirements.txt"
            )
        self.timeout = timeout
        self.port = serial.Serial(port, 115200, timeout=0.1)
        # Get rid of a half-typed line and of the banner.
        self.port.write(b"\r\n")
        time.sleep(0.2)
        self.port.reset_input_buffer()

    def _exchange(self, packet):
        self.port.reset_input_buffer()
        self.port.write(b"raw " + packet.hex().encode() + b"\r\n")
        deadline = time.monotonic() + self.timeout
        buffer = b""
        while time.monotonic() < deadline:
            buffer += self.port.read(256)
            while b"\n" in buffer:
                line, buffer = buffer.split(b"\n", 1)
                text = line.decode("ascii", "replace").strip().lstrip("$ ")
                if text.startswith("< ("):
                    return None     # no answer
                if text.startswith("< "):
                    digits = text[2:2 + 2 * CONFIG_SIZE]
                    return bytes.fromhex(digits)
                if text.startswith(("Expected", "Invalid hex", "Too many", "Unknown command")):
                    raise Exception("CLI error: " + text)
        raise Exception("No answer from the CLI on the serial port")

    def send(self, packet):
        answer = self._exchange(packet)
        if answer is not None and answer[:28] == b"\xff" * 28:
            raise Exception("The device answered INVALID_COMMAND")

    def request(self, packet):
        answer = self._exchange(packet)
        if answer is None:
            raise Exception("No answer from the device")
        return check_answer(answer)

    def close(self):
        self.port.close()


class DryRunTransport:
    """Prints the "raw <hex>" lines instead of sending them."""

    def __init__(self, out=sys.stdout):
        self.out = out

    def send(self, packet):
        print("raw " + packet.hex(), file=self.out)

    def request(self, packet):
        raise Exception("--dry-run can't read from the device")

    def close(self):
        pass


def add_transport_arguments(parser):
    parser.add_argument(
        "--serial",
        metavar="PORT",
        help="talk to the CLI on this serial port (e.g. COM5) instead of USB HID",
    )


def open_transport(args):
    if getattr(args, "dry_run", False):
        return DryRunTransport()
    if args.serial:
        return SerialTransport(args.serial)
    return HidTransport()


def mask_to_layer_list(layer_mask):
    return [layer for layer in range(NLAYERS) if (layer_mask & (1 << layer))]


def layer_number(layer):
    # 0 or "base" = the base layer, 1..9 = layers 1..9.
    if isinstance(layer, str):
        if layer.strip().lower() == "base":
            return 0
        layer = int(layer)
    if not 0 <= layer < NLAYERS:
        raise ValueError("Invalid layer {} (0 or \"base\", or 1..9)".format(layer))
    return layer


def layer_list_to_mask(layer_list):
    return sum({1 << layer_number(layer) for layer in layer_list})


def layers_text(layers):
    return ",".join("base" if l == 0 else str(l) for l in layers) or "none"


def batched(iterable, n):
    "Batch data into tuples of length n. The last batch may be shorter."
    # batched('ABCDEFG', 3) --> ABC DEF G
    if n < 1:
        raise ValueError("n must be at least one")
    it = iter(iterable)
    while batch := tuple(itertools.islice(it, n)):
        yield batch
