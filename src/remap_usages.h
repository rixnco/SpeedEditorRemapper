#ifndef __REMAP_USAGES_H__
#define __REMAP_USAGES_H__

//--------------------------------------------------------
// 32-bit usages (page << 16 | id) understood by the remapper.
//
// "Their" usages are the inputs (mapping sources), "our"
// usages the outputs (mapping targets), as in hid-remapper.
//
//   0x0007_xxxx  keyboard key, 0x000700E0..E7 = modifiers   target
//   0xFF02_00kk  Speed Editor key, kk = code (sed_key.h)    source and target
//                (as a target: the key is sent to Resolve)
//   0xFF05_00bb  Speed Editor LED, bb = bit of report 2     target
//   0xFF05_0100..0102  JOG / SHTL / SCRL LEDs (report 4)    target
//   0xFFF1_000n  layer n (1..9)                             target
//   0xFFF2_000n  macro n (1..CONFIG_NMACROS)                target
//   0xFFF6_000n  "layer n is active" (0 = base, 1..9)        source
//--------------------------------------------------------

#include <stdint.h>

#define USAGE_PAGE_MASK         0xFFFF0000u
#define USAGE_PAGE_KEYBOARD     0x00070000u
#define USAGE_PAGE_SE_KEY       0xFF020000u
#define USAGE_PAGE_SE_LED       0xFF050000u
#define USAGE_PAGE_LAYER        0xFFF10000u
#define USAGE_PAGE_MACRO        0xFFF20000u
#define USAGE_PAGE_LAYER_STATE  0xFFF60000u

#define USAGE_KEYBOARD_LEFT_CTRL  0x000700E0u
#define USAGE_KEYBOARD_LEFT_ALT   0x000700E2u
#define USAGE_KEYBOARD_1          0x0007001Eu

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

// Speed Editor key codes known in sed_key.h.
uint8_t se_key_code_count(void);
const uint8_t* se_key_codes(void);

#endif
