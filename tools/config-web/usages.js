// Usage names of the Speed Editor remapper, for the web config tool.
//
// Structure and keyboard names from hid-remapper's config-tool-web
// (usages.js), Copyright (c) 2023 Jacek Fedorynski, MIT License (see
// LICENSE). The Speed Editor tables and name_to_usage() mirror
// tools/config-tool/usage_names.py: keep them in step.
//
//   0x0001_0030/31/38  mouse X / Y / wheel     target
//   0x0007_xxxx        keyboard key            target
//   0x0007_MMkk        key with modifiers      target ("Ctrl+C", "AltGr+E")
//   0x0009_0001..0005  mouse buttons           target
//   0x000C_xxxx        media (consumer) key    target
//   0x000C_0238        horizontal mouse wheel  target
//   0xFF02_00kk        Speed Editor key        source, or target (sent to Resolve)
//   0xFF03_0001..0003  jog wheel, + / -        source
//   0xFF05_00bb        Speed Editor LED        target
//   0xFF05_0100..0102  JOG / SHTL / SCRL LEDs  target
//   0xFFF1_000n        layer n (1..9)          target
//   0xFFF2_000n        macro n (1..32)         target
//   0xFFF6_000n        layer n is active       source ("Base active": n = 0)

import kbd_layouts from './kbd_layouts.js';

const usages = {
    'source': {
        "0xff020001": { 'name': "SMART INSRT", 'class': 'speededitor' },
        "0xff020002": { 'name': "APPND", 'class': 'speededitor' },
        "0xff020003": { 'name': "RIPL OWR", 'class': 'speededitor' },
        "0xff020004": { 'name': "CLOSE UP", 'class': 'speededitor' },
        "0xff020005": { 'name': "PLACE ON TOP", 'class': 'speededitor' },
        "0xff020006": { 'name': "SRC OWR", 'class': 'speededitor' },
        "0xff020007": { 'name': "IN", 'class': 'speededitor' },
        "0xff020008": { 'name': "OUT", 'class': 'speededitor' },
        "0xff020009": { 'name': "TRIM IN", 'class': 'speededitor' },
        "0xff02000a": { 'name': "TRIM OUT", 'class': 'speededitor' },
        "0xff02000b": { 'name': "ROLL", 'class': 'speededitor' },
        "0xff02000c": { 'name': "SLIP SRC", 'class': 'speededitor' },
        "0xff02000d": { 'name': "SLIP DEST", 'class': 'speededitor' },
        "0xff02000e": { 'name': "TRANS DUR", 'class': 'speededitor' },
        "0xff02000f": { 'name': "CUT", 'class': 'speededitor' },
        "0xff020010": { 'name': "DIS", 'class': 'speededitor' },
        "0xff020011": { 'name': "SMTH CUT", 'class': 'speededitor' },
        "0xff02001a": { 'name': "SOURCE", 'class': 'speededitor' },
        "0xff02001b": { 'name': "TIMELINE", 'class': 'speededitor' },
        "0xff02001c": { 'name': "SHTL", 'class': 'speededitor' },
        "0xff02001d": { 'name': "JOG", 'class': 'speededitor' },
        "0xff02001e": { 'name': "SCRL", 'class': 'speededitor' },
        "0xff02001f": { 'name': "SYNC BIN", 'class': 'speededitor' },
        "0xff020022": { 'name': "TRANS", 'class': 'speededitor' },
        "0xff020025": { 'name': "VIDEO ONLY", 'class': 'speededitor' },
        "0xff020026": { 'name': "AUDIO ONLY", 'class': 'speededitor' },
        "0xff02002b": { 'name': "RIPL DEL", 'class': 'speededitor' },
        "0xff02002c": { 'name': "AUDIO LEVEL", 'class': 'speededitor' },
        "0xff02002d": { 'name': "FULL VIEW", 'class': 'speededitor' },
        "0xff02002e": { 'name': "SNAP", 'class': 'speededitor' },
        "0xff02002f": { 'name': "SPLIT", 'class': 'speededitor' },
        "0xff020030": { 'name': "LIVE OWR", 'class': 'speededitor' },
        "0xff020031": { 'name': "ESC", 'class': 'speededitor' },
        "0xff020033": { 'name': "CAM1", 'class': 'speededitor' },
        "0xff020034": { 'name': "CAM2", 'class': 'speededitor' },
        "0xff020035": { 'name': "CAM3", 'class': 'speededitor' },
        "0xff020036": { 'name': "CAM4", 'class': 'speededitor' },
        "0xff020037": { 'name': "CAM5", 'class': 'speededitor' },
        "0xff020038": { 'name': "CAM6", 'class': 'speededitor' },
        "0xff020039": { 'name': "CAM7", 'class': 'speededitor' },
        "0xff02003a": { 'name': "CAM8", 'class': 'speededitor' },
        "0xff02003b": { 'name': "CAM9", 'class': 'speededitor' },
        "0xff02003c": { 'name': "STOP PLAY", 'class': 'speededitor' },
        "0xfff60000": { 'name': "Base active", 'class': 'other' },
        "0xfff60001": { 'name': "Layer 1 active", 'class': 'other' },
        "0xfff60002": { 'name': "Layer 2 active", 'class': 'other' },
        "0xfff60003": { 'name': "Layer 3 active", 'class': 'other' },
        "0xfff60004": { 'name': "Layer 4 active", 'class': 'other' },
        "0xfff60005": { 'name': "Layer 5 active", 'class': 'other' },
        "0xfff60006": { 'name': "Layer 6 active", 'class': 'other' },
        "0xfff60007": { 'name': "Layer 7 active", 'class': 'other' },
        "0xfff60008": { 'name': "Layer 8 active", 'class': 'other' },
        "0xfff60009": { 'name': "Layer 9 active", 'class': 'other' },
    },
    'target': {
        "0x00000000": { 'name': "Nothing", 'class': 'other' },
        "0x000700e0": { 'name': "Left Control", 'class': 'keyboard' },
        "0x000700e1": { 'name': "Left Shift", 'class': 'keyboard' },
        "0x000700e2": { 'name': "Left Alt", 'class': 'keyboard' },
        "0x000700e3": { 'name': "Left GUI", 'class': 'keyboard' },
        "0x000700e4": { 'name': "Right Control", 'class': 'keyboard' },
        "0x000700e5": { 'name': "Right Shift", 'class': 'keyboard' },
        "0x000700e6": { 'name': "Right Alt", 'class': 'keyboard' },
        "0x000700e7": { 'name': "Right GUI", 'class': 'keyboard' },
        "0x00070004": { 'name': "A", 'class': 'keyboard' },
        "0x00070005": { 'name': "B", 'class': 'keyboard' },
        "0x00070006": { 'name': "C", 'class': 'keyboard' },
        "0x00070007": { 'name': "D", 'class': 'keyboard' },
        "0x00070008": { 'name': "E", 'class': 'keyboard' },
        "0x00070009": { 'name': "F", 'class': 'keyboard' },
        "0x0007000a": { 'name': "G", 'class': 'keyboard' },
        "0x0007000b": { 'name': "H", 'class': 'keyboard' },
        "0x0007000c": { 'name': "I", 'class': 'keyboard' },
        "0x0007000d": { 'name': "J", 'class': 'keyboard' },
        "0x0007000e": { 'name': "K", 'class': 'keyboard' },
        "0x0007000f": { 'name': "L", 'class': 'keyboard' },
        "0x00070010": { 'name': "M", 'class': 'keyboard' },
        "0x00070011": { 'name': "N", 'class': 'keyboard' },
        "0x00070012": { 'name': "O", 'class': 'keyboard' },
        "0x00070013": { 'name': "P", 'class': 'keyboard' },
        "0x00070014": { 'name': "Q", 'class': 'keyboard' },
        "0x00070015": { 'name': "R", 'class': 'keyboard' },
        "0x00070016": { 'name': "S", 'class': 'keyboard' },
        "0x00070017": { 'name': "T", 'class': 'keyboard' },
        "0x00070018": { 'name': "U", 'class': 'keyboard' },
        "0x00070019": { 'name': "V", 'class': 'keyboard' },
        "0x0007001a": { 'name': "W", 'class': 'keyboard' },
        "0x0007001b": { 'name': "X", 'class': 'keyboard' },
        "0x0007001c": { 'name': "Y", 'class': 'keyboard' },
        "0x0007001d": { 'name': "Z", 'class': 'keyboard' },
        "0x0007001e": { 'name': "1", 'class': 'keyboard' },
        "0x0007001f": { 'name': "2", 'class': 'keyboard' },
        "0x00070020": { 'name': "3", 'class': 'keyboard' },
        "0x00070021": { 'name': "4", 'class': 'keyboard' },
        "0x00070022": { 'name': "5", 'class': 'keyboard' },
        "0x00070023": { 'name': "6", 'class': 'keyboard' },
        "0x00070024": { 'name': "7", 'class': 'keyboard' },
        "0x00070025": { 'name': "8", 'class': 'keyboard' },
        "0x00070026": { 'name': "9", 'class': 'keyboard' },
        "0x00070027": { 'name': "0", 'class': 'keyboard' },
        "0x00070028": { 'name': "Enter", 'class': 'keyboard' },
        "0x00070029": { 'name': "Escape", 'class': 'keyboard' },
        "0x0007002a": { 'name': "Backspace", 'class': 'keyboard' },
        "0x0007002b": { 'name': "Tab", 'class': 'keyboard' },
        "0x0007002c": { 'name': "Space", 'class': 'keyboard' },
        "0x00070039": { 'name': "Caps Lock", 'class': 'keyboard' },
        "0x00070046": { 'name': "PrintScreen", 'class': 'keyboard' },
        "0x00070047": { 'name': "Scroll Lock", 'class': 'keyboard' },
        "0x00070048": { 'name': "Pause", 'class': 'keyboard' },
        "0x00070049": { 'name': "Insert", 'class': 'keyboard' },
        "0x0007004a": { 'name': "Home", 'class': 'keyboard' },
        "0x0007004b": { 'name': "PageUp", 'class': 'keyboard' },
        "0x0007004c": { 'name': "Delete", 'class': 'keyboard' },
        "0x0007004d": { 'name': "End", 'class': 'keyboard' },
        "0x0007004e": { 'name': "PageDown", 'class': 'keyboard' },
        "0x0007004f": { 'name': "Right arrow", 'class': 'keyboard' },
        "0x00070050": { 'name': "Left arrow", 'class': 'keyboard' },
        "0x00070051": { 'name': "Down arrow", 'class': 'keyboard' },
        "0x00070052": { 'name': "Up arrow", 'class': 'keyboard' },
        "0x00070053": { 'name': "Num Lock", 'class': 'keyboard' },
        "0x0007002d": { 'name': "- _", 'class': 'keyboard' },
        "0x0007002e": { 'name': "= +", 'class': 'keyboard' },
        "0x0007002f": { 'name': "[ {", 'class': 'keyboard' },
        "0x00070030": { 'name': "] }", 'class': 'keyboard' },
        "0x00070031": { 'name': "\\ |", 'class': 'keyboard' },
        "0x00070033": { 'name': "; :", 'class': 'keyboard' },
        "0x00070034": { 'name': "‘ “", 'class': 'keyboard' },
        "0x00070035": { 'name': "` ~", 'class': 'keyboard' },
        "0x00070036": { 'name': ", <", 'class': 'keyboard' },
        "0x00070037": { 'name': ". >", 'class': 'keyboard' },
        "0x00070038": { 'name': "/ ?", 'class': 'keyboard' },
        "0x0007003a": { 'name': "F1", 'class': 'keyboard' },
        "0x0007003b": { 'name': "F2", 'class': 'keyboard' },
        "0x0007003c": { 'name': "F3", 'class': 'keyboard' },
        "0x0007003d": { 'name': "F4", 'class': 'keyboard' },
        "0x0007003e": { 'name': "F5", 'class': 'keyboard' },
        "0x0007003f": { 'name': "F6", 'class': 'keyboard' },
        "0x00070040": { 'name': "F7", 'class': 'keyboard' },
        "0x00070041": { 'name': "F8", 'class': 'keyboard' },
        "0x00070042": { 'name': "F9", 'class': 'keyboard' },
        "0x00070043": { 'name': "F10", 'class': 'keyboard' },
        "0x00070044": { 'name': "F11", 'class': 'keyboard' },
        "0x00070045": { 'name': "F12", 'class': 'keyboard' },
        "0x00070068": { 'name': "F13", 'class': 'keyboard' },
        "0x00070069": { 'name': "F14", 'class': 'keyboard' },
        "0x0007006a": { 'name': "F15", 'class': 'keyboard' },
        "0x0007006b": { 'name': "F16", 'class': 'keyboard' },
        "0x0007006c": { 'name': "F17", 'class': 'keyboard' },
        "0x0007006d": { 'name': "F18", 'class': 'keyboard' },
        "0x0007006e": { 'name': "F19", 'class': 'keyboard' },
        "0x0007006f": { 'name': "F20", 'class': 'keyboard' },
        "0x00070070": { 'name': "F21", 'class': 'keyboard' },
        "0x00070071": { 'name': "F22", 'class': 'keyboard' },
        "0x00070072": { 'name': "F23", 'class': 'keyboard' },
        "0x00070073": { 'name': "F24", 'class': 'keyboard' },
        "0x00070054": { 'name': "Keypad /", 'class': 'keyboard' },
        "0x00070055": { 'name': "Keypad *", 'class': 'keyboard' },
        "0x00070056": { 'name': "Keypad -", 'class': 'keyboard' },
        "0x00070057": { 'name': "Keypad +", 'class': 'keyboard' },
        "0x00070058": { 'name': "Keypad Enter", 'class': 'keyboard' },
        "0x00070059": { 'name': "Keypad 1", 'class': 'keyboard' },
        "0x0007005a": { 'name': "Keypad 2", 'class': 'keyboard' },
        "0x0007005b": { 'name': "Keypad 3", 'class': 'keyboard' },
        "0x0007005c": { 'name': "Keypad 4", 'class': 'keyboard' },
        "0x0007005d": { 'name': "Keypad 5", 'class': 'keyboard' },
        "0x0007005e": { 'name': "Keypad 6", 'class': 'keyboard' },
        "0x0007005f": { 'name': "Keypad 7", 'class': 'keyboard' },
        "0x00070060": { 'name': "Keypad 8", 'class': 'keyboard' },
        "0x00070061": { 'name': "Keypad 9", 'class': 'keyboard' },
        "0x00070062": { 'name': "Keypad 0", 'class': 'keyboard' },
        "0x00070063": { 'name': "Keypad .", 'class': 'keyboard' },
        "0x00070067": { 'name': "Keypad =", 'class': 'keyboard' },
        "0x00070064": { 'name': "Non-US \\ |", 'class': 'keyboard' },
        "0x00070032": { 'name': "Non-US # ~", 'class': 'keyboard' },
        "0x00070065": { 'name': "Application", 'class': 'keyboard' },
        "0x00070066": { 'name': "Power", 'class': 'keyboard' },
        "0x00070087": { 'name': "\\ _", 'class': 'keyboard' },
        "0x00070089": { 'name': "¥ |", 'class': 'keyboard' },
        "0x0007008a": { 'name': "Henkan", 'class': 'keyboard' },
        "0x0007008b": { 'name': "Muhenkan", 'class': 'keyboard' },
        "0x00070088": { 'name': "Kana", 'class': 'keyboard' },
        "0x00070090": { 'name': "Kana (Mac)", 'class': 'keyboard' },
        "0x00070091": { 'name': "Eisū (Mac)", 'class': 'keyboard' },
        "0xff020001": { 'name': "SMART INSRT", 'class': 'speededitor' },
        "0xff020002": { 'name': "APPND", 'class': 'speededitor' },
        "0xff020003": { 'name': "RIPL OWR", 'class': 'speededitor' },
        "0xff020004": { 'name': "CLOSE UP", 'class': 'speededitor' },
        "0xff020005": { 'name': "PLACE ON TOP", 'class': 'speededitor' },
        "0xff020006": { 'name': "SRC OWR", 'class': 'speededitor' },
        "0xff020007": { 'name': "IN", 'class': 'speededitor' },
        "0xff020008": { 'name': "OUT", 'class': 'speededitor' },
        "0xff020009": { 'name': "TRIM IN", 'class': 'speededitor' },
        "0xff02000a": { 'name': "TRIM OUT", 'class': 'speededitor' },
        "0xff02000b": { 'name': "ROLL", 'class': 'speededitor' },
        "0xff02000c": { 'name': "SLIP SRC", 'class': 'speededitor' },
        "0xff02000d": { 'name': "SLIP DEST", 'class': 'speededitor' },
        "0xff02000e": { 'name': "TRANS DUR", 'class': 'speededitor' },
        "0xff02000f": { 'name': "CUT", 'class': 'speededitor' },
        "0xff020010": { 'name': "DIS", 'class': 'speededitor' },
        "0xff020011": { 'name': "SMTH CUT", 'class': 'speededitor' },
        "0xff02001a": { 'name': "SOURCE", 'class': 'speededitor' },
        "0xff02001b": { 'name': "TIMELINE", 'class': 'speededitor' },
        "0xff02001c": { 'name': "SHTL", 'class': 'speededitor' },
        "0xff02001d": { 'name': "JOG", 'class': 'speededitor' },
        "0xff02001e": { 'name': "SCRL", 'class': 'speededitor' },
        "0xff02001f": { 'name': "SYNC BIN", 'class': 'speededitor' },
        "0xff020022": { 'name': "TRANS", 'class': 'speededitor' },
        "0xff020025": { 'name': "VIDEO ONLY", 'class': 'speededitor' },
        "0xff020026": { 'name': "AUDIO ONLY", 'class': 'speededitor' },
        "0xff02002b": { 'name': "RIPL DEL", 'class': 'speededitor' },
        "0xff02002c": { 'name': "AUDIO LEVEL", 'class': 'speededitor' },
        "0xff02002d": { 'name': "FULL VIEW", 'class': 'speededitor' },
        "0xff02002e": { 'name': "SNAP", 'class': 'speededitor' },
        "0xff02002f": { 'name': "SPLIT", 'class': 'speededitor' },
        "0xff020030": { 'name': "LIVE OWR", 'class': 'speededitor' },
        "0xff020031": { 'name': "ESC", 'class': 'speededitor' },
        "0xff020033": { 'name': "CAM1", 'class': 'speededitor' },
        "0xff020034": { 'name': "CAM2", 'class': 'speededitor' },
        "0xff020035": { 'name': "CAM3", 'class': 'speededitor' },
        "0xff020036": { 'name': "CAM4", 'class': 'speededitor' },
        "0xff020037": { 'name': "CAM5", 'class': 'speededitor' },
        "0xff020038": { 'name': "CAM6", 'class': 'speededitor' },
        "0xff020039": { 'name': "CAM7", 'class': 'speededitor' },
        "0xff02003a": { 'name': "CAM8", 'class': 'speededitor' },
        "0xff02003b": { 'name': "CAM9", 'class': 'speededitor' },
        "0xff02003c": { 'name': "STOP PLAY", 'class': 'speededitor' },
        "0xff050000": { 'name': "LED CLOSE UP", 'class': 'leds' },
        "0xff050001": { 'name': "LED CUT", 'class': 'leds' },
        "0xff050002": { 'name': "LED DIS", 'class': 'leds' },
        "0xff050003": { 'name': "LED SMTH CUT", 'class': 'leds' },
        "0xff050004": { 'name': "LED TRANS", 'class': 'leds' },
        "0xff050005": { 'name': "LED SNAP", 'class': 'leds' },
        "0xff050006": { 'name': "LED CAM7", 'class': 'leds' },
        "0xff050007": { 'name': "LED CAM8", 'class': 'leds' },
        "0xff050008": { 'name': "LED CAM9", 'class': 'leds' },
        "0xff050009": { 'name': "LED LIVE OWR", 'class': 'leds' },
        "0xff05000a": { 'name': "LED CAM4", 'class': 'leds' },
        "0xff05000b": { 'name': "LED CAM5", 'class': 'leds' },
        "0xff05000c": { 'name': "LED CAM6", 'class': 'leds' },
        "0xff05000d": { 'name': "LED VIDEO ONLY", 'class': 'leds' },
        "0xff05000e": { 'name': "LED CAM1", 'class': 'leds' },
        "0xff05000f": { 'name': "LED CAM2", 'class': 'leds' },
        "0xff050010": { 'name': "LED CAM3", 'class': 'leds' },
        "0xff050011": { 'name': "LED AUDIO ONLY", 'class': 'leds' },
        "0xff050100": { 'name': "LED JOG", 'class': 'leds' },
        "0xff050101": { 'name': "LED SHTL", 'class': 'leds' },
        "0xff050102": { 'name': "LED SCRL", 'class': 'leds' },
        "0xfff10001": { 'name': "Layer 1", 'class': 'other' },
        "0xfff10002": { 'name': "Layer 2", 'class': 'other' },
        "0xfff10003": { 'name': "Layer 3", 'class': 'other' },
        "0xfff10004": { 'name': "Layer 4", 'class': 'other' },
        "0xfff10005": { 'name': "Layer 5", 'class': 'other' },
        "0xfff10006": { 'name': "Layer 6", 'class': 'other' },
        "0xfff10007": { 'name': "Layer 7", 'class': 'other' },
        "0xfff10008": { 'name': "Layer 8", 'class': 'other' },
        "0xfff10009": { 'name': "Layer 9", 'class': 'other' },
        "0xfff20001": { 'name': "Macro 1", 'class': 'other' },
        "0xfff20002": { 'name': "Macro 2", 'class': 'other' },
        "0xfff20003": { 'name': "Macro 3", 'class': 'other' },
        "0xfff20004": { 'name': "Macro 4", 'class': 'other' },
        "0xfff20005": { 'name': "Macro 5", 'class': 'other' },
        "0xfff20006": { 'name': "Macro 6", 'class': 'other' },
        "0xfff20007": { 'name': "Macro 7", 'class': 'other' },
        "0xfff20008": { 'name': "Macro 8", 'class': 'other' },
        "0xfff20009": { 'name': "Macro 9", 'class': 'other' },
        "0xfff2000a": { 'name': "Macro 10", 'class': 'other' },
        "0xfff2000b": { 'name': "Macro 11", 'class': 'other' },
        "0xfff2000c": { 'name': "Macro 12", 'class': 'other' },
        "0xfff2000d": { 'name': "Macro 13", 'class': 'other' },
        "0xfff2000e": { 'name': "Macro 14", 'class': 'other' },
        "0xfff2000f": { 'name': "Macro 15", 'class': 'other' },
        "0xfff20010": { 'name': "Macro 16", 'class': 'other' },
        "0xfff20011": { 'name': "Macro 17", 'class': 'other' },
        "0xfff20012": { 'name': "Macro 18", 'class': 'other' },
        "0xfff20013": { 'name': "Macro 19", 'class': 'other' },
        "0xfff20014": { 'name': "Macro 20", 'class': 'other' },
        "0xfff20015": { 'name': "Macro 21", 'class': 'other' },
        "0xfff20016": { 'name': "Macro 22", 'class': 'other' },
        "0xfff20017": { 'name': "Macro 23", 'class': 'other' },
        "0xfff20018": { 'name': "Macro 24", 'class': 'other' },
        "0xfff20019": { 'name': "Macro 25", 'class': 'other' },
        "0xfff2001a": { 'name': "Macro 26", 'class': 'other' },
        "0xfff2001b": { 'name': "Macro 27", 'class': 'other' },
        "0xfff2001c": { 'name': "Macro 28", 'class': 'other' },
        "0xfff2001d": { 'name': "Macro 29", 'class': 'other' },
        "0xfff2001e": { 'name': "Macro 30", 'class': 'other' },
        "0xfff2001f": { 'name': "Macro 31", 'class': 'other' },
        "0xfff20020": { 'name': "Macro 32", 'class': 'other' },
    },
};

// Modifiers of a keyboard target 0x0007_MMkk: bit n of MM is 0xE0+n.
// Name written, then other accepted names (as KEY_MODIFIERS in
// tools/config-tool/usage_names.py).
export const KEY_MODIFIERS = [
    ["Ctrl", ["LCtrl", "Control", "LControl"]],
    ["Shift", ["LShift"]],
    ["Alt", ["LAlt"]],
    ["Win", ["LWin", "GUI", "LGUI", "Cmd", "Meta"]],
    ["RCtrl", ["RControl"]],
    ["RShift", []],
    ["AltGr", ["RAlt"]],
    ["RWin", ["RGUI"]],
];
const MODIFIER_BITS = Object.fromEntries(KEY_MODIFIERS.flatMap(([name, aliases], bit) =>
    [name, ...aliases].map((n) => [n.toUpperCase(), bit])));

// Jog wheel (sources), mouse and media keys (targets): name, usage,
// other accepted names, class (list section and dialog tab). Same as
// OTHER_USAGES in tools/config-tool/usage_names.py.
export const OTHER_USAGES = [
    ["Jog wheel", 0xFF030001, [], 'jog'],
    ["Jog wheel +", 0xFF030002, ["Jog wheel CW"], 'jog'],
    ["Jog wheel -", 0xFF030003, ["Jog wheel CCW"], 'jog'],
    ["Mouse X", 0x00010030, [], 'mouse'],
    ["Mouse Y", 0x00010031, [], 'mouse'],
    ["Mouse wheel", 0x00010038, ["Wheel"], 'mouse'],
    ["Mouse pan", 0x000C0238, ["Mouse horizontal wheel", "Pan"], 'mouse'],
    ["Mouse left", 0x00090001, ["Mouse button 1"], 'mouse'],
    ["Mouse right", 0x00090002, ["Mouse button 2"], 'mouse'],
    ["Mouse middle", 0x00090003, ["Mouse button 3"], 'mouse'],
    ["Mouse back", 0x00090004, ["Mouse button 4"], 'mouse'],
    ["Mouse forward", 0x00090005, ["Mouse button 5"], 'mouse'],
    ["Brightness up", 0x000C006F, [], 'media'],
    ["Brightness down", 0x000C0070, [], 'media'],
    ["Fast forward", 0x000C00B3, [], 'media'],
    ["Rewind", 0x000C00B4, [], 'media'],
    ["Next track", 0x000C00B5, ["Next"], 'media'],
    ["Previous track", 0x000C00B6, ["Previous"], 'media'],
    ["Stop", 0x000C00B7, [], 'media'],
    ["Play/Pause", 0x000C00CD, ["Play Pause", "Play"], 'media'],
    ["Mute", 0x000C00E2, [], 'media'],
    ["Volume up", 0x000C00E9, ["Volume +"], 'media'],
    ["Volume down", 0x000C00EA, ["Volume -"], 'media'],
];
for (const [name, usage, , usage_class] of OTHER_USAGES) {
    const role = (usage_class == 'jog') ? 'source' : 'target';
    usages[role]['0x' + (usage >>> 0).toString(16).padStart(8, '0')] = { 'name': name, 'class': usage_class };
}

// Names accepted in JSON files (usage_names.py).
const SE_KEYS = {
    "SMART_INSRT": 1,
    "APPND": 2,
    "RIPL_OWR": 3,
    "CLOSE_UP": 4,
    "PLACE_ON_TOP": 5,
    "SRC_OWR": 6,
    "IN": 7,
    "OUT": 8,
    "TRIM_IN": 9,
    "TRIM_OUT": 10,
    "ROLL": 11,
    "SLIP_SRC": 12,
    "SLIP_DEST": 13,
    "TRANS_DUR": 14,
    "CUT": 15,
    "DIS": 16,
    "SMTH_CUT": 17,
    "SOURCE": 26,
    "TIMELINE": 27,
    "SHTL": 28,
    "JOG": 29,
    "SCRL": 30,
    "SYNC_BIN": 31,
    "TRANS": 34,
    "VIDEO_ONLY": 37,
    "AUDIO_ONLY": 38,
    "RIPL_DEL": 43,
    "AUDIO_LEVEL": 44,
    "FULL_VIEW": 45,
    "SNAP": 46,
    "SPLIT": 47,
    "LIVE_OWR": 48,
    "ESC": 49,
    "CAM1": 51,
    "CAM2": 52,
    "CAM3": 53,
    "CAM4": 54,
    "CAM5": 55,
    "CAM6": 56,
    "CAM7": 57,
    "CAM8": 58,
    "CAM9": 59,
    "STOP_PLAY": 60
};

const SE_LEDS = {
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
    "JOG": 256,
    "SHTL": 257,
    "SCRL": 258
};

const KEYBOARD_US = {
    "A": 4,
    "B": 5,
    "C": 6,
    "D": 7,
    "E": 8,
    "F": 9,
    "G": 10,
    "H": 11,
    "I": 12,
    "J": 13,
    "K": 14,
    "L": 15,
    "M": 16,
    "N": 17,
    "O": 18,
    "P": 19,
    "Q": 20,
    "R": 21,
    "S": 22,
    "T": 23,
    "U": 24,
    "V": 25,
    "W": 26,
    "X": 27,
    "Y": 28,
    "Z": 29,
    "1": 30,
    "2": 31,
    "3": 32,
    "4": 33,
    "5": 34,
    "6": 35,
    "7": 36,
    "8": 37,
    "9": 38,
    "0": 39,
    "F1": 58,
    "F2": 59,
    "F3": 60,
    "F4": 61,
    "F5": 62,
    "F6": 63,
    "F7": 64,
    "F8": 65,
    "F9": 66,
    "F10": 67,
    "F11": 68,
    "F12": 69,
    "F13": 104,
    "F14": 105,
    "F15": 106,
    "F16": 107,
    "F17": 108,
    "F18": 109,
    "F19": 110,
    "F20": 111,
    "F21": 112,
    "F22": 113,
    "F23": 114,
    "F24": 115,
    "KP1": 89,
    "KP2": 90,
    "KP3": 91,
    "KP4": 92,
    "KP5": 93,
    "KP6": 94,
    "KP7": 95,
    "KP8": 96,
    "KP9": 97,
    "ENTER": 40,
    "ESC": 41,
    "BACKSPACE": 42,
    "TAB": 43,
    "SPACE": 44,
    "MINUS": 45,
    "-": 45,
    "EQUAL": 46,
    "=": 46,
    "LEFT_BRACKET": 47,
    "[": 47,
    "RIGHT_BRACKET": 48,
    "]": 48,
    "BACKSLASH": 49,
    "\\": 49,
    "SEMICOLON": 51,
    ";": 51,
    "QUOTE": 52,
    "'": 52,
    "GRAVE": 53,
    "`": 53,
    "COMMA": 54,
    ",": 54,
    "PERIOD": 55,
    ".": 55,
    "SLASH": 56,
    "/": 56,
    "CAPS_LOCK": 57,
    "PRINT_SCREEN": 70,
    "SCROLL_LOCK": 71,
    "PAUSE": 72,
    "INSERT": 73,
    "HOME": 74,
    "PAGE_UP": 75,
    "DELETE": 76,
    "END": 77,
    "PAGE_DOWN": 78,
    "RIGHT": 79,
    "LEFT": 80,
    "DOWN": 81,
    "UP": 82,
    "NUM_LOCK": 83,
    "KP_SLASH": 84,
    "KP_ASTERISK": 85,
    "KP_MINUS": 86,
    "KP_PLUS": 87,
    "KP_ENTER": 88,
    "KP0": 98,
    "KP_PERIOD": 99,
    "MENU": 101,
    "LCTRL": 224,
    "LSHIFT": 225,
    "LALT": 226,
    "LGUI": 227,
    "RCTRL": 228,
    "RSHIFT": 229,
    "RALT": 230,
    "RGUI": 231,
    "ESCAPE": 41,
    "RETURN": 40,
    "DEL": 76,
    "INS": 73,
    "PGUP": 75,
    "PGDN": 78,
    "CTRL": 224,
    "SHIFT": 225,
    "ALT": 226,
    "GUI": 227,
    "WIN": 227,
    "CMD": 227,
    "LWIN": 227,
    "LCMD": 227,
    "RWIN": 231,
    "RCMD": 231,
    "ALTGR": 230
};

// Keyboard layouts (kbd_layouts.js, from tools/config-tool's
// kbd_layouts.json): key names follow the selected layout, usages are
// key positions whatever the layout. set_layout() rebuilds KEYBOARD /
// KEYBOARD_REVERSE and renames the keyboard keys of the usages table.
let KEYBOARD = {};
let KEYBOARD_REVERSE = {};
let current_layout = 'us';
const US_DISPLAY = {
    'LCTRL': 'LCtrl', 'LSHIFT': 'LShift', 'LALT': 'LAlt', 'LGUI': 'LGui',
    'RCTRL': 'RCtrl', 'RSHIFT': 'RShift', 'RALT': 'RAlt', 'RGUI': 'RGui',
};
const US_LABELS = {};     // usages table labels of US, by role and usage

export const LAYOUTS = Object.fromEntries(Object.entries(kbd_layouts)
    .filter(([k]) => !k.startsWith('_')).map(([k, v]) => [k, v['description']]));

export function get_layout() {
    return current_layout;
}

export function set_layout(name) {
    if (!(name in LAYOUTS)) {
        throw new Error("Unknown keyboard layout '" + name + "' (" + Object.keys(LAYOUTS).join(', ') + ').');
    }
    const keys = {};
    for (const [id, names] of Object.entries(kbd_layouts[name]['keys'])) {
        keys[parseInt(id, 16)] = names;
    }
    const renamed = new Set(Object.values(keys).flat().map(normalize));
    const table = {};
    const reverse = {};
    for (const [n, id] of Object.entries(KEYBOARD_US)) {
        if (!(id in keys) && !renamed.has(n)) {
            table[n] = id;
            if (!(id in reverse)) {
                reverse[id] = US_DISPLAY[n] ?? n;
            }
        }
    }
    for (const [id, names] of Object.entries(keys)) {
        for (const n of names) {
            table[normalize(n)] = Number(id);
        }
        reverse[id] = names[0];
    }
    KEYBOARD = table;
    KEYBOARD_REVERSE = reverse;
    current_layout = name;

    // Labels of the selection dialogs.
    for (const role of ['source', 'target']) {
        US_LABELS[role] ??= {};
        for (const [usage, def] of Object.entries(usages[role])) {
            const u = parseInt(usage, 16) >>> 0;
            if (((u & 0xFFFF0000) >>> 0) != PAGE_KEYBOARD) {
                continue;
            }
            US_LABELS[role][usage] ??= def['name'];
            const id = u & 0xFFFF;
            def['name'] = (id in keys) ? keys[id][0] : US_LABELS[role][usage];
        }
    }
}

const PAGE_KEYBOARD = 0x00070000;
const PAGE_SE_KEY = 0xFF020000;
const PAGE_SE_LED = 0xFF050000;
const PAGE_LAYER = 0xFFF10000;
const PAGE_MACRO = 0xFFF20000;
const PAGE_LAYER_STATE = 0xFFF60000;
const NLAYERS = 10;     // base layer (0) + layers 1..9
const NMACROS = 32;

function hex(usage) {
    return '0x' + (usage >>> 0).toString(16).padStart(8, '0');
}

// "close up" / "LIVE O/WR" / "smth-cut" -> "CLOSE_UP" / "LIVE_OWR" / "SMTH_CUT"
function normalize(text) {
    text = text.trim().toUpperCase();
    if (text.length > 1) {
        text = text.replaceAll('/', '').replace(/[\s\-]+/g, '_');
    }
    return text;
}

function lookup(table, name, page) {
    const key = normalize(name);
    return (key in table) ? ((page | table[key]) >>> 0) : null;
}

// Converts a usage name ("CAM1", "LAlt", "Layer 1 active", "Macro 1",
// "LED LIVE_OWR", ...) or a hex string to a usage, as a "0x%08x"
// string. role is "source" or "target": an unprefixed name is looked up
// in the Speed Editor keys first for a source, in the keyboard keys
// first for a target. "SE ..." and "Key ..." choose explicitly.
export function name_to_usage(name, role) {
    if (typeof name === 'number') {
        return hex(name);
    }
    let text = String(name).trim();
    if (/^0[xX][0-9a-fA-F]{1,8}$/.test(text)) {
        return hex(parseInt(text, 16));
    }

    // "Ctrl+Shift+S": modifiers, then a keyboard key.
    let mods = 0;
    for (;;) {
        const m = /^([A-Za-z]+)\s*\+\s*(.+)$/.exec(text);
        if (!m || !(m[1].toUpperCase() in MODIFIER_BITS)) {
            break;
        }
        mods |= 1 << MODIFIER_BITS[m[1].toUpperCase()];
        text = m[2].trim();
    }
    if (mods) {
        const usage = parseInt(name_to_usage(text, 'target'), 16);
        if (((usage & 0xFFFF0000) >>> 0) != PAGE_KEYBOARD || (usage & 0xFF00)) {
            throw new Error("'" + name + "': modifiers go with a keyboard key");
        }
        return hex(usage | (mods << 8));
    }

    if (/^BASE(\s+LAYER)?\s+ACTIVE$/i.test(text)) {
        return hex(PAGE_LAYER_STATE | 0);
    }
    let m = /^LAYER\s*(\d+)(\s+ACTIVE)?$/i.exec(text);
    if (m) {
        const n = parseInt(m[1], 10);
        if (m[2] !== undefined) {
            if (n >= 0 && n < NLAYERS) return hex(PAGE_LAYER_STATE | n);
        } else if (n >= 1 && n < NLAYERS) {
            return hex(PAGE_LAYER | n);
        }
        throw new Error("Invalid layer in '" + name + "'");
    }
    m = /^MACRO\s*(\d+)$/i.exec(text);
    if (m) {
        const n = parseInt(m[1], 10);
        if (n >= 1 && n <= NMACROS) return hex(PAGE_MACRO | n);
        throw new Error("Invalid macro in '" + name + "'");
    }

    const words = text.split(/\s+/);
    const head = words[0].toUpperCase();
    const rest = words.slice(1).join(' ');
    if (head == 'LED' && rest) {
        const u = lookup(SE_LEDS, rest, PAGE_SE_LED);
        if (u === null) throw new Error("Unknown LED '" + rest + "'");
        return hex(u);
    }
    if (head == 'SE' && rest) {
        const u = lookup(SE_KEYS, rest, PAGE_SE_KEY);
        if (u === null) throw new Error("Unknown Speed Editor key '" + rest + "'");
        return hex(u);
    }
    if ((head == 'KEY' || head == 'KB') && rest) {
        const u = lookup(KEYBOARD, rest, PAGE_KEYBOARD);
        if (u === null) throw new Error("Unknown keyboard key '" + rest + "'");
        return hex(u);
    }

    const other = OTHER_BY_NAME[normalize(text)];
    if (other !== undefined) return hex(other);

    const se = lookup(SE_KEYS, text, PAGE_SE_KEY);
    const kb = lookup(KEYBOARD, text, PAGE_KEYBOARD);
    const [first, second] = role == 'source' ? [se, kb] : [kb, se];
    if (first !== null) return hex(first);
    if (second !== null) return hex(second);
    throw new Error("Unknown usage name '" + name + "'");
}

// Name of a usage for the "_comment" fields of exported JSON, in the
// form name_to_usage() reads back (as get_config.py writes it).
const SE_KEYS_REVERSE = Object.fromEntries(Object.entries(SE_KEYS).map(([k, v]) => [v, k]));
const SE_LEDS_REVERSE = Object.fromEntries(Object.entries(SE_LEDS).map(([k, v]) => [v, k]));
const OTHER_BY_NAME = Object.fromEntries(OTHER_USAGES.flatMap(([name, usage, aliases]) =>
    [name, ...aliases].map((n) => [normalize(n), usage])));
const OTHER_REVERSE = Object.fromEntries(OTHER_USAGES.map(([name, usage]) => [usage, name]));

export function usage_to_name(usage_str) {
    const usage = parseInt(usage_str, 16) >>> 0;
    const page = (usage & 0xFFFF0000) >>> 0;
    const low = usage & 0xFFFF;
    if (page == PAGE_KEYBOARD && (low & 0xFF00)) {
        const mods = KEY_MODIFIERS.filter((m, bit) => low & (0x100 << bit)).map(([n]) => n);
        return (low & 0xFF) ? [...mods, usage_to_name(hex(usage & ~0xFF00))].join('+') : mods.join('+');
    }
    if (page == PAGE_KEYBOARD && low in KEYBOARD_REVERSE) {
        const name = KEYBOARD_REVERSE[low];
        return (normalize(name) in SE_KEYS) ? 'Key ' + name : name;
    }
    if (page == PAGE_SE_KEY && low in SE_KEYS_REVERSE) {
        const name = SE_KEYS_REVERSE[low];
        return (normalize(name) in KEYBOARD) ? 'SE ' + name : name;
    }
    if (page == PAGE_SE_LED && low in SE_LEDS_REVERSE) return 'LED ' + SE_LEDS_REVERSE[low];
    if (page == PAGE_LAYER && low >= 1 && low < NLAYERS) return 'Layer ' + low;
    if (page == PAGE_MACRO && low >= 1 && low <= NMACROS) return 'Macro ' + low;
    if (page == PAGE_LAYER_STATE && low == 0) return 'Base active';
    if (page == PAGE_LAYER_STATE && low < NLAYERS) return 'Layer ' + low + ' active';
    if (usage in OTHER_REVERSE) return OTHER_REVERSE[usage];
    return hex(usage);
}

set_layout('us');

export default usages;
