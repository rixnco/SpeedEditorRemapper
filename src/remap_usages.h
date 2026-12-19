#ifndef __REMAP_USAGES_H__
#define __REMAP_USAGES_H__

//--------------------------------------------------------
// 32-bit usages (page << 16 | id) understood by the remapper.
//
// "Their" usages are the inputs (mapping sources), "our"
// usages the outputs (mapping targets), as in hid-remapper.
//
//   0x0001_0030/31  mouse X / Y                            target
//   0x0001_0038  mouse wheel                                target
//   0x0007_MMkk  keyboard key kk (0x000700E0..E7 = modifiers)  target
//                with the modifiers MM pressed along (bit n =
//                0xE0+n: 0 LCtrl, 1 LShift, 2 LAlt, 3 LGUI, 4 RCtrl,
//                5 RShift, 6 RAlt, 7 RGUI), e.g. 0x0007_041E = Alt+1.
//                Only MM = 00 is listed in GET_OUR_USAGES.
//   0x0009_0001..0005  mouse buttons 1..5                   target
//   0x000C_xxxx  consumer (media) key, see CONSUMER_USAGES  target
//   0x000C_0238  AC Pan (horizontal mouse wheel)             target
//   0xFF02_00kk  Speed Editor key, kk = code (sed_key.h)    source and target
//                (as a target: the key is sent to Resolve)
//   0xFF03_0001  jog wheel movement                          source
//   0xFF03_0002/3  jog wheel turned clockwise / counter-     source
//                clockwise, one press per step
//   0xFF05_00bb  Speed Editor LED, bb = bit of report 2     target
//   0xFF05_0100..0102  JOG / SHTL / SCRL LEDs (report 4)    target
//   0xFFF1_000n  layer n (1..9)                             target
//   0xFFF2_000n  macro n (1..CONFIG_NMACROS)                target
//   0xFFF6_000n  "layer n is active" (0 = base, 1..9)        source
//--------------------------------------------------------

#include <stdint.h>
#include <stddef.h>

#define USAGE_PAGE_MASK         0xFFFF0000u
#define USAGE_PAGE_DESKTOP      0x00010000u
#define USAGE_PAGE_KEYBOARD     0x00070000u
#define USAGE_PAGE_BUTTON       0x00090000u
#define USAGE_PAGE_CONSUMER     0x000C0000u
#define USAGE_PAGE_SE_KEY       0xFF020000u
#define USAGE_PAGE_JOG          0xFF030000u
#define USAGE_PAGE_SE_LED       0xFF050000u
#define USAGE_PAGE_LAYER        0xFFF10000u
#define USAGE_PAGE_MACRO        0xFFF20000u
#define USAGE_PAGE_LAYER_STATE  0xFFF60000u

#define USAGE_KEYBOARD_LEFT_CTRL  0x000700E0u
#define USAGE_KEYBOARD_LEFT_ALT   0x000700E2u
#define USAGE_KEYBOARD_1          0x0007001Eu
#define USAGE_KEYBOARD_MOD_LALT   0x0400u     // MM of 0x0007_MMkk
#define USAGE_MOUSE_X             0x00010030u
#define USAGE_MOUSE_Y             0x00010031u
#define USAGE_MOUSE_WHEEL         0x00010038u
#define USAGE_MOUSE_PAN           0x000C0238u     // AC Pan
#define USAGE_JOG                 0xFF030001u
#define USAGE_JOG_PLUS            0xFF030002u
#define USAGE_JOG_MINUS           0xFF030003u

#define MOUSE_BUTTON_COUNT      5       // 0x0009_0001..0005
#define CONSUMER_MAX_KEYS       2       // consumer keys pressed at once

#define SE_LED_REPORT2_BITS     18      // LEDs 0xFF05_0000..0011
#define SE_LED_JOG_COUNT        3       // LEDs 0xFF05_0100..0102

#define CONFIG_NMACROS          32

// Run-length encoded list of usages, as in hid-remapper.
struct __attribute__((packed)) usage_rle_t {
    uint32_t usage;
    uint32_t count;
};

// Builds the lists. Called once at boot.
void usages_init(void);

uint16_t usages_our_count(void);
const usage_rle_t* usages_our(void);

uint16_t usages_their_count(void);
const usage_rle_t* usages_their(void);

// Short text of a usage for the traces, its type then its value:
//   sed:33  kbd:1E  kbd:04+1E (with the modifiers)  mouse:btn1  mouse:X
//   mouse:Y  mouse:wheel  mouse:pan  media:00E9  led:0E  layer:2  macro:1
// Any other one in full, 0x........ Returns buffer.
#define USAGE_TEXT_LEN 16
const char* usage_text(uint32_t usage, char* buffer, size_t size);

// Speed Editor key codes known in sed_key.h.
uint8_t se_key_code_count(void);
const uint8_t* se_key_codes(void);

#endif
