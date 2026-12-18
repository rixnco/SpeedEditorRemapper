# config-tool

Command-line tools to read and write the remapping configuration of the
Speed Editor dongle. They are a fork of
[hid-remapper](https://github.com/jfedor2/hid-remapper)'s config-tool
(MIT License, Copyright (c) 2023 Jacek Fedorynski) and speak the same
protocol: feature report 100 on the keyboard interface's vendor collection
(usage page 0xFF00, usage 0x30). The dongle is found by that collection,
whatever its VID/PID.

## Setup

```
pip install -r requirements.txt
```

The `hid` module needs the hidapi library. On Windows, download
`hidapi.dll` (x64) from https://github.com/libusb/hidapi/releases and put
it next to the scripts or in a folder on the PATH. `--serial` doesn't
need it.

## Usage

```
python set_config.py examples/demo.json     # load, then save to flash
python get_config.py > current.json         # read back
```

`set_config.py` suspends the remapping, sends the settings, replaces the
mappings and the macros, checks that the dongle took every mapping, saves
the config to flash (`/config.bin`, loaded at boot) and resumes.

Options:

- `--serial COM5`: send the same packets through the firmware CLI's
  `cfg <hex>` command on the CDC serial port, instead of USB HID. Close
  any serial terminal on that port first.
- `--no-persist` (set_config): don't save to flash; the config is lost at
  the next reboot.
- `--dry-run` (set_config): print the `cfg <hex>` lines instead of sending
  them. They can be pasted in the CLI.
- `--layout us|fr`: keyboard layout of the key names (see below).
  set_config: overrides the file's `kbd_layout`; get_config: names of the
  `_comment` fields, and written as `kbd_layout`.

The JSON comes from a file or from standard input.

## JSON format

```json
{
    "version": 1,
    "unmapped_passthrough_layers": [0, 1, 2, 3, 4, 5, 6, 7, 8, 9],
    "unmapped_jog_passthrough_layers": [0, 1, 2, 3, 4, 5, 6, 7, 8, 9],
    "tap_hold_threshold": 200000,
    "double_tap_window": 250000,
    "macro_entry_duration": 2,
    "cam_led_blink": false,
    "exclusive_sticky_layers": true,
    "mappings": [
        {"source": "CAM1", "target": "Alt+1", "layers": [0]},
        {"source": "IN", "target": "I", "layers": [0], "tap": true},
        {"source": "IN", "target": "LShift", "layers": [0], "hold": true},
        {"source": "OUT", "target": "O", "tap": true},
        {"source": "OUT", "target": "LCtrl", "double_tap": true},
        {"source": "CLOSE UP", "target": "Macro 1"}
    ],
    "macros": [
        [["LCtrl", "C"], ["LCtrl", "V"]]
    ]
}
```

- Layers: `0` (or `"base"`) is the base layer, active when no other
  layer is; `1`..`9` are the layers activated by mappings to `Layer 1`
  .. `Layer 9`. Layer n goes with CAMn (see `cam_led_blink`).
- `version`: 1. A file with another version is refused.
- `unmapped_passthrough_layers`: layers on which the keys without a
  mapping are sent to Resolve unchanged.
- `unmapped_jog_passthrough_layers` (default: every layer): the same for
  the jog wheel. When a jog mapping applies on the active layers, the
  wheel is never sent to Resolve.
- `tap_hold_threshold`: in microseconds.
- `double_tap_window`: in microseconds (default 250000): how long after
  a tap the second press of a double tap may come.
- `macro_entry_duration`: how long each macro step lasts, in ms.
- `cam_led_blink`: blink the CAMn LED for about a second when layer n
  becomes active.
- `exclusive_sticky_layers` (default `true`, also when absent): a `sticky` mapping to
  `Layer n` that turns on turns off the other sticky layer mappings, so
  that only one layer is latched at a time; turning it off again goes
  back to the base layer. Layers held by momentary (non-sticky) layer
  mappings still add to it. Without it, sticky layers add up (several
  active layers: the mappings of each of them apply). See
  [examples/exclusive_layers.json](examples/exclusive_layers.json).
- Mappings: `layers` (default `[0]`), `tap`, `hold`, `sticky`, as in
  hid-remapper, and `double_tap`. `source`/`target` take a name or a
  hex string; hid-remapper's `source_usage`/`target_usage` (hex) work
  too.
- Double tap: a `double_tap` mapping is active while the key is held on
  its second press, when it comes less than `double_tap_window` after
  the release of a first tap. On a key that has one, a single tap waits
  for the window to end before its `tap` mappings fire (the price of
  telling the two apart); keys without one are not delayed. Plain and
  `hold` mappings of the first press work as usual. On the second
  press only the `double_tap` mappings act (sticky ones toggle, macros
  start). In the example above, OUT tapped once gives `o`, tapped twice
  and held, Ctrl.
- LED targets: on the layers where the mapping applies, the LED shows
  its source (a key held, `Layer n active`) instead of what Resolve set;
  on the other layers Resolve's state is back. Use the layers of the
  mapping to choose: `{"source": "Layer 1 active", "target": "LED
  LIVE_OWR", "layers": [1]}` lights LIVE O/WR on layer 1 and leaves it
  to Resolve elsewhere; with all the layers, it is off outside layer 1.
  As for any mapping, a key mapped to an LED is no longer sent to
  Resolve on those layers.
- Macros: macro n is the n-th list. Each macro is a list of steps, each
  step a list of usages pressed together.
- Mouse and media keys: mouse buttons and media keys behave like keys.
  The mouse axes (`Mouse X`, `Mouse Y`, `Mouse wheel`, `Mouse pan`) move
  while the mapping is active, at a speed set by `scaling` (in
  thousandths, default 1000): 1000 is 1 pixel per ms for X / Y, 1 wheel
  step per 50 ms for the wheels; negative goes the other way. A tap moves
  once by `scaling`/1000, a macro step by 1. Two media keys at most are
  pressed at once.
- Jog wheel: `Jog wheel` (its movement) moves a mouse axis by
  `scaling`/1000 units per step, a step being 256 jog units (about 1/32
  of a turn). `Jog wheel +` / `Jog wheel -` count only the clockwise /
  counter-clockwise movement: to a mouse axis they move it the same way;
  to a key, a mouse button or a media key they give one press per step
  times `scaling`/1000 (e.g. 250: one press every 4 steps), one after the
  other. While a jog mapping applies on the active layers, the wheel is
  not sent to Resolve; otherwise `unmapped_jog_passthrough_layers`
  decides. See [examples/media_mouse.json](examples/media_mouse.json).
- `scaling` otherwise: 1000 (default); 0 makes a mapping produce nothing,
  as in hid-remapper.

Other hid-remapper fields (`interval_override`, ports) are
accepted and stored, but unused; `our_descriptor_number` is ignored. Expressions and quirks aren't supported.

### Usage names

| Name | Usage | Use |
|---|---|---|
| `CAM1`, `CLOSE_UP`, `SE ESC` | `0xFF02_00kk` Speed Editor key | source, or target (sent to Resolve) |
| `C`, `1`, `F5`, `LCtrl`, `Key Esc` | `0x0007_00kk` keyboard key | target |
| `Ctrl+C`, `Ctrl+Shift+F5`, `AltGr+E`, `Win+D` | `0x0007_MMkk` keyboard key with modifiers | target |
| `Mouse left`, `Mouse right`, `Mouse middle`, `Mouse back`, `Mouse forward` | `0x0009_0001..0005` mouse button | target |
| `Mouse X`, `Mouse Y`, `Mouse wheel`, `Mouse pan` | `0x0001_0030/31/38`, `0x000C_0238` mouse axis | target |
| `Play/Pause`, `Stop`, `Next track`, `Previous track`, `Fast forward`, `Rewind`, `Mute`, `Volume up`, `Volume down`, `Brightness up`, `Brightness down` | `0x000C_xxxx` media key | target |
| `Jog wheel`, `Jog wheel +`, `Jog wheel -` | `0xFF03_0001..0003` jog wheel | source |
| `LED CAM1`, `LED LIVE_OWR`, `LED JOG` | `0xFF05_xxxx` Speed Editor LED | target |
| `Layer 1` .. `Layer 9` | `0xFFF1_000n` momentary (or sticky) layer | target |
| `Macro 1` .. `Macro 32` | `0xFFF2_000n` macro | target |
| `Base active`, `Layer 1 active` .. `Layer 9 active` | `0xFFF6_000n` layer n is active | source |

Names are case-insensitive. Spaces, `-` and `/` in a name can be written
as `_`: `CLOSE UP`, `LIVE O/WR`. Without a prefix, a source name is
looked up in the Speed Editor keys first and a target name in the
keyboard keys first, so `ESC` as a source is the Speed Editor key and as
a target the keyboard's Escape. `SE ...` and `Key ...` choose explicitly.

A keyboard target can carry modifiers, pressed and released with the key
in one go: `Ctrl+C`, `Ctrl + Shift + S`, `AltGr+E`. The modifiers are
`Ctrl`, `Shift`, `Alt`, `Win` (left side; `LCtrl`... also work), `RCtrl`,
`RShift`, `AltGr` (= `RAlt`), `RWin`; in the usage, bit n of MM is the
modifier 0xE0+n (`Alt+1` = `0x0007_041E`). This replaces two mappings
(modifier, then key) or a macro. A `+` is only a separator after a
modifier name, so `Jog wheel +` and `Volume +` are unchanged.
The full lists are in [usage_names.py](usage_names.py).

`get_config.py` prints hex usages and a `_comment` with the names of each
mapping (ignored by `set_config.py`).

### Keyboard layout

A USB keyboard sends key positions, and the usage names are those of a
US QWERTY keyboard: on a French AZERTY keyboard, the key named `A` types
'q'. With `"kbd_layout": "fr"` in the JSON (or `--layout fr`), key names
are those of a French keyboard instead: `A` is the key that types 'a'
(usage 0x14), `Q` 0x04, `M` the key right of L (0x33), `ù`, `^`, `$`,
`*`, `²`, `!`, `:`, `;`, `,`, `<`, `AltGr`; the top row is named
`1 (&)`, `2 (é)` .. `0 (à)` (`1`, `&` and `é` also work), since Windows
and most programs, Resolve included, see these keys as 1..0. Other keys
(Enter, F1, arrows, modifiers) keep their names. Only the names change:
the JSON's usages and the packets are the same, so a config works on
any keyboard layout; characters that need Shift or AltGr are still
written as a modifier plus a key. The default is `us`.

The layouts are defined in [kbd_layouts.json](kbd_layouts.json), shared
with tools/config-web: after editing it, run `python sync_kbd_layouts.py`
(`--check` checks that the web copy is up to date, that every renamed key
is in the web tool's output list, and that every name reads back as its
key).

## Examples

- [examples/default.json](examples/default.json): the built-in config
  (CAM1..9 send Alt+1..9).
- [examples/demo.json](examples/demo.json): the built-in config, plus:
  - holding SOURCE activates layer 1, where CAM1..3 send F1..F3 and the
    LIVE O/WR LED is on (CAM1 blinks when layer 1 starts);
  - IN: tap for `i`, hold for Shift;
  - CLOSE UP plays Ctrl+C then Ctrl+V.
- [examples/demo_fr.json](examples/demo_fr.json): the same config with
  French AZERTY key names (`"kbd_layout": "fr"`); same packets.
- [examples/exclusive_layers.json](examples/exclusive_layers.json):
  with `exclusive_sticky_layers`, a long press on CAMn switches to layer
  n alone, a long press on the same CAMn goes back to the base layer; a
  short press on CAMn still sends Alt+n (base layer), and the CAMn LED
  is on while layer n is.
  - CAMn → `Layer n` is a `sticky` + `hold` mapping ticked on every
    layer, so that the long press also works from inside a layer (to
    leave it or to switch to another one).
  - CAMn → `Alt+n` is a `tap` mapping: a plain mapping fires on press,
    so a long press would send Alt+n as well.
  - `Layer n active` → `LED CAMn` on every layer: Resolve no longer
    drives the CAM LEDs. Inside a layer, CAMn sends nothing on a short
    press unless you add mappings for that layer.
- [examples/media_mouse.json](examples/media_mouse.json): AUDIO ONLY
  toggles a media layer (layer 1, its LED on): the jog wheel sets the
  volume (one step up or down every 4 jog steps), STOP PLAY is
  Play/Pause, IN / OUT previous / next track, CUT mute. VIDEO ONLY
  toggles a mouse layer (layer 2): the jog wheel scrolls, CAM1..3 are the
  left, middle and right buttons, TRIM IN / OUT and SLIP SRC / DEST move
  the pointer. Elsewhere the wheel goes to Resolve as usual.
