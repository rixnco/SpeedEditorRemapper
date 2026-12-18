# config-web

A web page to edit the remapping configuration of the Speed Editor
dongle over WebHID. It is a fork of
[hid-remapper](https://github.com/jfedor2/hid-remapper)'s
config-tool-web (MIT License, Copyright (c) 2023 Jacek Fedorynski, see
[LICENSE](LICENSE)), reduced to what the dongle's firmware implements.

## Running it

WebHID needs a secure origin, which `localhost` is. From this folder:

```
python -m http.server
```

then open http://localhost:8000 in Chrome or Edge (desktop). Bootstrap is
loaded from a CDN, so the page needs an internet connection.

**Open device** lists the dongle by its configuration collection (usage
page 0xFF00, usage 0x30, on the keyboard interface), whatever its
VID/PID. Then **Load from device** reads the current config and **Save
to device** writes it and saves it to flash (`/config.bin`, loaded at
boot).

## What it can edit

- **Mappings**: input (a Speed Editor key, the jog wheel, "Base active" or "Layer n active"), output
  (a keyboard key, a mouse button or axis, a media key, a Speed Editor
  key sent to Resolve, an LED, a layer, a macro), layers B (base, active when no other layer is) and 1..9
  (layer n goes with CAMn), sticky / tap / double tap (2×: see
  [the config tool's README](../config-tool/README.md)) / hold. Reorder the mappings
  by dragging a row by its handle (⠿), or
  sort them by clicking the Input, Output or Layer column header; the
  order is kept by Save to device and the JSON export. The Scale column
  is editable on the rows where it is a speed: jog wheel inputs (units
  per step) and mouse axis outputs (see the config tool's README).
  Elsewhere it is hidden: new mappings use 1, and a loaded or imported
  scale is kept as is (saved and exported); such a row whose scale isn't
  1 shows a "!" (its tooltip gives the value). 0 makes the mapping
  produce nothing.
  The input and output dialogs draw the keys where they are: a PC
  keyboard (ISO with the French layout, ANSI with the US one), the
  Speed Editor (input: with its jog wheel, the big circle, and two round
  buttons on it for its clockwise / counter-clockwise turns), its keys
  with an LED, (output) the mouse and the media keys, the layers (input: the layer
  states; output: Layer 1..9) and (output) the 32 macros, each with a
  preview of its steps (light: empty); the List tab has every choice,
  and typing in Search switches to it. The current choice is outlined
  in orange, and a yellow dot marks keys other mappings already use (as
  input in the input dialog, as output in the output one). Above the
  keyboard of the output dialog, the Ctrl, Shift, Alt, AltGr and Win
  boxes add modifiers to the key clicked: the output is the combination
  (e.g. Ctrl+C, usage 0x0007_MMkk), pressed and released at once; they
  show the modifiers of the current output when the dialog opens. The
  positions are in [key_layouts.js](key_layouts.js).
- **Settings**: keyboard layout of the key names (US QWERTY or French
  AZERTY: with French, "A" is the key that types 'a' on a French
  keyboard; remembered by the browser, taken from an imported JSON's
  `kbd_layout` and written to the export; the device config doesn't
  change, usages are key positions), layers on which unmapped keys are sent to Resolve,
  layers on which the jog wheel, when not mapped, is sent to Resolve,
  tap-hold threshold, double tap window, macro step duration, CAM LED blink on layer change
  (config flag bit 7), exclusive sticky layers (config flag bit 3: one
  sticky layer at a time, see the config tool's README).
- **Macros**: 32 macros, up to 32 items each (keys and step separators).
- **JSON**: export / import. The files are those of
  [tools/config-tool](../config-tool) (`set_config.py`, `get_config.py`):
  the export has hex usages and a `_comment` per mapping, the import also
  takes readable names ("CAM1", "LAlt", "Ctrl+C", "Layer 1 active", "Macro 1",
  "LED LIVE_OWR", "Jog wheel +", "Mouse left", "Play/Pause") and layers written "base". Config version 1; a file
  with another version is refused.
- **Examples**: the built-in config and the demo config of
  tools/config-tool/examples.

The Monitor tab is there but not available yet: the firmware doesn't send
monitor reports. hid-remapper's expressions, quirks, Bluetooth
pairing, firmware flashing and descriptor selection are left out (the
firmware answers INVALID_COMMAND to them).

## Files

- `index.html`, `code.js`: the page.
- `usages.js`: usage names; the Speed Editor tables and `name_to_usage()`
  mirror `tools/config-tool/usage_names.py`, keep them in step.
- `examples.js`: same configs as `tools/config-tool/examples/*.json`.
- `key_layouts.js`: positions of the keys drawn in the dialogs (PC
  keyboard, Speed Editor, LEDs).
- `kbd_layouts.js`: keyboard layouts of the key names, generated from
  `tools/config-tool/kbd_layouts.json` by `sync_kbd_layouts.py`.
- `crc.js`: CRC32, unchanged.
