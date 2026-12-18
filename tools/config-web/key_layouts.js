// Physical arrangement of the keys drawn in the input / output dialogs:
// a PC keyboard (ANSI 104 keys for the US layout, ISO 105 for the
// French one) and the Speed Editor.
//
// Positions are in key units (u): [id, x, y, w, h], w and h being 1
// when left out. Edit these tables to move a key; nothing else needs
// to change.

// ---------------------------------------------------------------- keyboard
// id = HID keyboard usage id (page 0x07).

function row(y, x, keys) {
    // keys: [id, w] in order, or a number = gap before the next key.
    const out = [];
    for (const k of keys) {
        if (typeof k == 'number') {
            x += k;
            continue;
        }
        const [id, w = 1, h = 1] = k;
        out.push([id, x, y, w, h]);
        x += w;
    }
    return out;
}

const ids = (first, n) => Array.from({ length: n }, (_, i) => [first + i]);
const list = (...a) => a.map((id) => [id]);

// Rows common to both layouts: function keys, navigation, arrows, keypad.
const COMMON = [
    ...row(0, 0, [[0x29], 1, ...ids(0x3A, 4), 0.5, ...ids(0x3E, 4), 0.5, ...ids(0x42, 4)]),
    ...row(0, 15.25, list(0x46, 0x47, 0x48)),
    ...row(1.25, 15.25, list(0x49, 0x4A, 0x4B)),
    ...row(2.25, 15.25, list(0x4C, 0x4D, 0x4E)),
    [0x52, 16.25, 4.25, 1, 1],
    ...row(5.25, 15.25, list(0x50, 0x51, 0x4F)),
    ...row(1.25, 18.5, list(0x53, 0x54, 0x55, 0x56)),
    ...row(2.25, 18.5, list(0x5F, 0x60, 0x61)), [0x57, 21.5, 2.25, 1, 2],
    ...row(3.25, 18.5, list(0x5C, 0x5D, 0x5E)),
    ...row(4.25, 18.5, list(0x59, 0x5A, 0x5B)), [0x58, 21.5, 4.25, 1, 2],
    ...row(5.25, 18.5, [[0x62, 2], [0x63]]),
    ...row(5.25, 0, [[0xE0, 1.25], [0xE3, 1.25], [0xE2, 1.25], [0x2C, 6.25],
                     [0xE6, 1.25], [0xE7, 1.25], [0x65, 1.25], [0xE4, 1.25]]),
];

// Top row of the main block: ` 1..0 - = Backspace (same in ANSI and ISO).
const DIGITS_ROW = row(1.25, 0, [[0x35], ...ids(0x1E, 10), [0x2D], [0x2E], [0x2A, 2]]);
const QWERTY_TOP = list(0x14, 0x1A, 0x08, 0x15, 0x17, 0x1C, 0x18, 0x0C, 0x12, 0x13, 0x2F, 0x30);
const QWERTY_HOME = list(0x04, 0x16, 0x07, 0x09, 0x0A, 0x0B, 0x0D, 0x0E, 0x0F, 0x33, 0x34);
const QWERTY_BOTTOM = list(0x1D, 0x1B, 0x06, 0x19, 0x05, 0x11, 0x10, 0x36, 0x37, 0x38);

export const KEYBOARD_ANSI = [
    ...COMMON,
    ...DIGITS_ROW,
    ...row(2.25, 0, [[0x2B, 1.5], ...QWERTY_TOP, [0x31, 1.5]]),
    ...row(3.25, 0, [[0x39, 1.75], ...QWERTY_HOME, [0x28, 2.25]]),
    ...row(4.25, 0, [[0xE1, 2.25], ...QWERTY_BOTTOM, [0xE5, 2.75]]),
];

// ISO: Enter spans two rows (the 'iso_enter' shape), 0x32 left of it,
// 0x64 right of the left Shift.
export const KEYBOARD_ISO = [
    ...COMMON,
    ...DIGITS_ROW,
    ...row(2.25, 0, [[0x2B, 1.5], ...QWERTY_TOP]),
    [0x28, 13.5, 2.25, 1.5, 2, 'iso_enter'],
    ...row(3.25, 0, [[0x39, 1.75], ...QWERTY_HOME, [0x32]]),
    ...row(4.25, 0, [[0xE1, 1.25], [0x64], ...QWERTY_BOTTOM, [0xE5, 2.75]]),
];

export const KEYBOARD_WIDTH = 22.5;
export const KEYBOARD_HEIGHT = 6.25;

// Short labels of the keys that aren't characters (the dialog's list
// and the tooltips keep the full names). Character keys show the name
// of the current keyboard layout.
export const KEYBOARD_LABELS = {
    0x29: 'Esc', 0x2A: '⌫', 0x2B: 'Tab', 0x2C: '', 0x39: 'Caps', 0x28: 'Enter',
    0x46: 'PrtSc', 0x47: 'ScrLk', 0x48: 'Pause',
    0x49: 'Ins', 0x4A: 'Home', 0x4B: 'PgUp', 0x4C: 'Del', 0x4D: 'End', 0x4E: 'PgDn',
    0x4F: '→', 0x50: '←', 0x51: '↓', 0x52: '↑',
    0x53: 'Num', 0x54: '/', 0x55: '*', 0x56: '−', 0x57: '+', 0x58: 'Enter',
    0x59: '1', 0x5A: '2', 0x5B: '3', 0x5C: '4', 0x5D: '5', 0x5E: '6',
    0x5F: '7', 0x60: '8', 0x61: '9', 0x62: '0', 0x63: '.',
    0xE0: 'Ctrl', 0xE1: 'Shift', 0xE2: 'Alt', 0xE3: 'Win',
    0xE4: 'Ctrl', 0xE5: 'Shift', 0xE7: 'Win', 0x65: 'Menu',
};
for (let i = 0; i < 12; i++) {
    KEYBOARD_LABELS[0x3A + i] = 'F' + (i + 1);
}

// ------------------------------------------------------------ Speed Editor
// A plain schematic of the Speed Editor's top: [key code, x, y, w, h,
// printed label]. Key code = the low byte of the 0xFF02_00kk usage
// (src/sed_key.h). Gaps (GAP) separate the groups of rows. Left: edit keys; middle: functions, cameras and
// STOP/PLAY; right: SOURCE / TIMELINE, the jog modes and the wheel.
// The camera block's order follows the LED bits (CAM7 8 9 LIVE O/WR,
// CAM4 5 6 VIDEO ONLY, CAM1 2 3 AUDIO ONLY).

const GAP = 0.3;            // between CLOSE UP and IN, TRANS and CAM7
const GAP_JOG = 0.2;        // between SOURCE and SHTL

export const SPEED_EDITOR = [
    [0x01, 0, 0, 1, 1, 'SMART INSRT'], [0x02, 1, 0, 1, 1, 'APPND'], [0x03, 2, 0, 1, 1, 'RIPL O/WR'],
    [0x04, 0, 1, 1, 1, 'CLOSE UP'], [0x05, 1, 1, 1, 1, 'PLACE ON TOP'], [0x06, 2, 1, 1, 1, 'SRC O/WR'],
    [0x07, 0, 2 + GAP, 1.5, 1, 'IN'], [0x08, 1.5, 2 + GAP, 1.5, 1, 'OUT'],
    [0x09, 0, 3 + GAP, 1, 1, 'TRIM IN'], [0x0A, 1, 3 + GAP, 1, 1, 'TRIM OUT'], [0x0B, 2, 3 + GAP, 1, 1, 'ROLL'],
    [0x0C, 0, 4 + GAP, 1, 1, 'SLIP SRC'], [0x0D, 1, 4 + GAP, 1, 1, 'SLIP DEST'], [0x0E, 2, 4 + GAP, 1, 1, 'TRANS DUR'],
    [0x0F, 0, 5 + GAP, 1, 1, 'CUT'], [0x10, 1, 5 + GAP, 1, 1, 'DIS'], [0x11, 2, 5 + GAP, 1, 1, 'SMTH CUT'],

    [0x31, 3.5, 0, 1, 1, 'ESC'], [0x1F, 4.5, 0, 1, 1, 'SYNC BIN'],
    [0x2C, 5.5, 0, 1, 1, 'AUDIO LEVEL'], [0x2D, 6.5, 0, 1, 1, 'FULL VIEW'],
    [0x22, 3.5, 1, 1, 1, 'TRANS'], [0x2F, 4.5, 1, 1, 1, 'SPLIT'],
    [0x2E, 5.5, 1, 1, 1, 'SNAP'], [0x2B, 6.5, 1, 1, 1, 'RIPL DEL'],
    [0x39, 3.5, 2 + GAP, 1, 1, 'CAM7'], [0x3A, 4.5, 2 + GAP, 1, 1, 'CAM8'], [0x3B, 5.5, 2 + GAP, 1, 1, 'CAM9'], [0x30, 6.5, 2 + GAP, 1, 1, 'LIVE O/WR'],
    [0x36, 3.5, 3 + GAP, 1, 1, 'CAM4'], [0x37, 4.5, 3 + GAP, 1, 1, 'CAM5'], [0x38, 5.5, 3 + GAP, 1, 1, 'CAM6'], [0x25, 6.5, 3 + GAP, 1, 1, 'VIDEO ONLY'],
    [0x33, 3.5, 4 + GAP, 1, 1, 'CAM1'], [0x34, 4.5, 4 + GAP, 1, 1, 'CAM2'], [0x35, 5.5, 4 + GAP, 1, 1, 'CAM3'], [0x26, 6.5, 4 + GAP, 1, 1, 'AUDIO ONLY'],
    [0x3C, 3.5, 5 + GAP, 4, 1, 'STOP / PLAY'],

    [0x1A, 8, 0, 1.5, 1, 'SOURCE'], [0x1B, 9.5, 0, 1.5, 1, 'TIMELINE'],
    [0x1C, 8, 1 + GAP_JOG, 1, 1, 'SHTL'], [0x1D, 9, 1 + GAP_JOG, 1, 1, 'JOG'], [0x1E, 10, 1 + GAP_JOG, 1, 1, 'SCRL'],
];

// The jog wheel (drawn, not a key): centre and diameter.
export const SPEED_EDITOR_WHEEL = { x: 9.5, y: 4.3, d: 3.2 };
export const SPEED_EDITOR_WIDTH = 11.1;
export const SPEED_EDITOR_HEIGHT = 6 + GAP;

// LED of each key that has one: key code -> low 16 bits of the
// 0xFF05_xxxx usage (bit of the LED report, or 0x100.. for the jog
// mode LEDs).
export const SPEED_EDITOR_LEDS = {
    0x04: 0, 0x0F: 1, 0x10: 2, 0x11: 3, 0x22: 4, 0x2E: 5,
    0x39: 6, 0x3A: 7, 0x3B: 8, 0x30: 9,
    0x36: 10, 0x37: 11, 0x38: 12, 0x25: 13,
    0x33: 14, 0x34: 15, 0x35: 16, 0x26: 17,
    0x1D: 0x100, 0x1C: 0x101, 0x1E: 0x102,
};
