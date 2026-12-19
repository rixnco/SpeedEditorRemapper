# SpeedEditorRemapper

Firmware for an nRF52840 board that sits between a **Blackmagic DaVinci Resolve
Speed Editor** used over **Bluetooth LE** and a computer connected over **USB**,
and lets you remap its keys and jog wheel to keyboard shortcuts, mouse
actions and media keys.

```
 Speed Editor  ))) BLE )))  nRF52840 dongle  === USB ===  PC (DaVinci Resolve)
```

## What it does

1. Scans for a BLE HID peripheral, pairs/bonds with it and checks through the
   Device Information Service that it really is a Speed Editor
   (VID `0x1EDB`, PID `0xDA0E`). Other devices are rejected.
2. Discovers the HID report characteristics and performs the Speed Editor
   challenge/response authentication (`src/sed_auth.c`), without which the
   keyboard does not send any report.
3. Enumerates on USB as a Speed Editor (same VID/PID, serial number copied
   from the keyboard, vendor interface + HID interface with the original
   report descriptor) **plus** a standard HID keyboard, mouse and consumer
   control (media keys).
4. Forwards reports in both directions (keys, jog wheel, LEDs, battery,
   authentication done by DaVinci Resolve).
5. Remaps the keys and the jog wheel with a configurable engine adapted
   from HID Remapper: layers, tap / hold / double tap, sticky, macros, LED
   overlay. Outputs: keyboard keys, Speed Editor keys sent to Resolve,
   mouse buttons, pointer and wheels, media keys (play/pause, volume...),
   LEDs. A mapped key or wheel is no longer sent to Resolve. The config is
   edited with [tools/config-web](tools/config-web) or
   [tools/config-tool](tools/config-tool) and saved in the dongle. By
   default `CAM1`..`CAM9` become `Alt+1`..`Alt+9`.

Diagrams: [architecture](architecture.md), [remapping engine](engine.md),
[mappings in detail](mapping.md) (layers, tap / hold / double tap, sticky).

## Hardware

| Board | PlatformIO env | Notes |
|---|---|---|
| Makerdiary MDK nRF52840 USB dongle | `mdk_nrf52840_dongle` (default) | custom board/variant in `boards/` and `variants/` |
| Adafruit Feather nRF52840 Express | `adafruit_feather_nrf52840` | |

Both need the Adafruit UF2 bootloader with SoftDevice S140 6.1.1. Ready to
flash bootloaders are in `bootloader/<board>/` (`.hex` for an SWD probe,
`update-*.uf2` to update an existing UF2 bootloader).

## Build and flash

Requires [PlatformIO](https://platformio.org/).

```sh
pio run                          # build the default env (MDK dongle)
pio run -t upload                # flash
pio run -e adafruit_feather_nrf52840 -t upload
```

The firmware depends on forks of the Adafruit nRF52 Arduino core and of
Adafruit TinyUSB (USB initialisation is left to the user code so the device
can attach only once the Speed Editor is authenticated). Both are pinned to a
commit in `platformio.ini`.

## Usage

- Power the board: it scans and connects to the Speed Editor automatically.
  The LED blinks once the bridge is ready.
- **Clear bonds**: hold the user button during the first 2 seconds after
  boot (the LED flashes 4 times).
- If the Speed Editor disconnects, the USB device disappears from the
  computer and the board scans again, without a reset: the config changes
  not saved yet and the stats are kept; the mappings start again from a
  clean state (sticky layers off). The CLI terminal must be reopened.
- If the firmware crashes or hangs, the board resets by itself after 60 s at
  most; the cause is traced on `Serial1`.

## Debug and build options

Options are set in `src/config.h`; one can be overridden for a build
with `-D<OPTION>=<value>` in `build_flags` of `platformio.ini`:

| Option | Values |
|---|---|
| `APP_CLI_ENABLED` | `1` (default): command line interface on the USB CDC serial port. `0`: no CLI. |
| `APP_USB_CDC_ENABLED` | `1` (default): the USB device also exposes a CDC serial port. `0`: no serial port, only the Speed Editor interfaces and the keyboard (needs `APP_CLI_ENABLED=0` and `APP_DEBUG_PORT` other than `1`). |
| `APP_DEBUG_PORT` | `2` (default): debug traces on the hardware UART `Serial1`, 115200 baud. `1`: on the USB CDC port `Serial` (needs `APP_USB_CDC_ENABLED=1` and `APP_CLI_ENABLED=0`). `0`: no traces. |
| `APP_DEBUG_BUFFER_SIZE` | RAM buffer of the traces waiting to be sent, `16*1024` bytes by default (about 1.4 s of output on `Serial1`): the firmware does not wait for them. When it is full, the oldest traces are dropped and `[DBG] n bytes lost` is printed. |
| `APP_DEBUG_LEVEL_BLE`, `APP_DEBUG_LEVEL_USB`, `APP_DEBUG_LEVEL_APP`, `APP_DEBUG_LEVEL_CLI` | Level of the debug traces of each module: Bluetooth (`[BLE]`, `[BLE][SED]`, `[BLE][HID]`, `[BLE][DIS]`), USB (`[USB]`, `[USB][HID]`, `[USB][DFU]`, `[USB][VND]`), application (`[APP]`, `[APP][CFG]`, `[APP][MAP]`, `[APP][LED]`) and CLI (`[CLI]`). Each level includes the lower ones: `0` off (default for the CLI), `1` errors, `2` main steps (default for the others), `3` details (discovery, requests, keys, jog summary every 500 ms, decisions of the mapping engine, LED changes, state changes, CLI commands), `4` content of every report, every LED write. With `APP_DEBUG_LEVEL_BLE=4` the BLE bond key is printed: remove it before sharing a log. |
| `APP_SED_FW_VERSION`, `APP_SED_FW_BUILD` | `0` (default): the host gets the firmware version and build of the Speed Editor. Otherwise the values to report instead, e.g. `0x010502` (1.5.2) and `0x7b25024d`. The Speed Editor itself is not changed. |
| `CFG_LOGGER` | Adafruit core option that selects where `printf()` goes: `1` = `Serial1`, `0` = `Serial`. Keep it consistent with `APP_DEBUG_PORT`. |

For example, to get the traces on the USB serial port instead of the UART,
in `src/config.h` (or as `-D` flags in `build_flags`, plus
`-DCFG_LOGGER=0`):

```c
#define APP_CLI_ENABLED 0
#define APP_DEBUG_PORT  DEBUG_PORT_SERIAL
```

Traces sent to the USB serial port before a terminal opens it are lost.

## Command line

With `APP_CLI_ENABLED=1`, a command line runs on the USB serial port
(115200 baud, any terminal). `help` lists the commands, and
`<command> help` details one. These edit the remapping config:

| Command | Action |
|---|---|
| `cfg` or `cfg show` | show the settings, mappings and macros |
| `cfg clear [all\|map\|macro\|set]` | clear everything (default), the mappings, the macros, or put the settings back to their defaults (the saved config is kept) |
| `cfg save` / `cfg load` | save the config to flash / reload the saved config |
| `cfg defaults` | reload the built-in config |
| `cfg erase` | remove the saved config |
| `map` | list the mappings, with their index |
| `map <index>` | show a mapping |
| `map <index> <in> <out> <layers> <scaling> <flags>` | change a mapping; an empty field keeps its value: `map 3,,,0\|2,,` only changes the layers |
| `map add <in> <out> <layers> <scaling> <flags>` | add a mapping at the end |
| `map ins <index> <in> <out> <layers> <scaling> <flags>` | insert a mapping at `index`; the next ones move down |
| `map mv <from> <to>` | move a mapping to index `to` |
| `map rm <index>` | remove a mapping; the next ones move up |
| `macro` / `macro <n>` | list the macros / show macro `n` (1..32) |
| `macro <n> <step> <step> ...` | set macro `n`: each step is hex usages pressed together, separated by `\|`; `-` is an empty step (a pause); 32 items max, step separators included. A mapping plays it with the output `0xFFF200nn` (`nn` = `n` in hex). |
| `macro rm <n>` | clear macro `n` |
| `set` | show the settings |
| `set <name>=<value> ...` | change settings (the others are kept): `key_passthrough` / `jog_passthrough` (layers where unmapped keys / the jog wheel go to Resolve), `tap_hold` and `double_tap` (ms), `macro_step` (ms per macro step), `cam_blink` and `exclusive` (sticky layers): `on` / `off`. All or nothing: an invalid value changes nothing. |
| `raw <hex>` | send a raw config protocol packet |

The 5 fields of a mapping are always required. `in` and `out` are hex
usages (`0xFF020033`); `layers` is `0`..`9` separated by `|`; `scaling` is
decimal; `flags` are `s` sticky, `t` tap, `d` double tap and `h` hold,
separated by `|`. `-` stands for no layer / no flag. With `map add` and
`map ins`, an empty `layers`, `scaling` or `flags` (written with commas:
`a,b,,,`) takes its default: `0`, `1` and none.

Fields are separated by spaces or commas. For example
`map add 0xFF020033 0x0007041E 0 1 t` sends Alt+1 on a tap of CAM1,
`macro 1 0x00070106 0x00070119` makes macro 1 Ctrl+C then Ctrl+V, and
`set tap_hold=180 exclusive=off` changes two settings. The mappings,
macros and settings are printed the way the commands take them, so a line
can be typed back. Changes are used at once, and lost at reboot unless
saved with `cfg save`.

`stats` shows runtime measurements (BLE interval, key latency, forwarded
reports, LEDs) and `stats reset` resets the counters. `stats <s>` also
prints them in the debug traces every `s` seconds (1..3600) when they
changed, until `stats off` or a reboot.

## Repository layout

| Path | Content |
|---|---|
| `src/main.cpp` | state machine, BLE central, USB bridge, remapping |
| `src/sed_auth.*` | Speed Editor authentication algorithm |
| `src/BLEClientHIDReportCharacteristic.*` | BLE HID report client reading Report Reference descriptors |
| `src/DavinciResolve_USBD_Vendor.*`, `src/sed_hid_desc.h` | USB interfaces mimicking the original device |
| `src/Cli.*` | serial console |
| `src/sed_key.h`, `src/hid_key.h` | Speed Editor and HID keycodes |
| `tools/config-tool`, `tools/config-web` | configuration tools (Python, web) |

## Credits

The remapping is based on [HID Remapper](https://github.com/jfedor2/hid-remapper)
by Jacek Fedorynski: its concepts (layers, tap / hold, sticky, macros,
mappings from input to output usages) and its implementation. The
remapping engine, the configuration protocol and the configuration tools
(Python and web) are adapted from it (MIT License, see [NOTICE](NOTICE)).

The Speed Editor protocol and authentication were documented by
Sylvain Munaut (`bmd.py` in
[smunaut/blackmagic-misc](https://github.com/smunaut/blackmagic-misc),
Apache-2.0).

## License

[PolyForm Noncommercial License 1.0.0](LICENSE.md): free to use, modify
and share for any noncommercial purpose; commercial use is not allowed.

Required Notice: Copyright (c) 2026 Rix (https://github.com/rixnco)

Third-party code keeps its own license: the parts derived from
[hid-remapper](https://github.com/jfedor2/hid-remapper) are under the MIT
License (Jacek Fedorynski), the authentication algorithm comes from
Sylvain Munaut's `bmd.py` (Apache-2.0). See [NOTICE](NOTICE).
