#ifndef __REMAP_CONFIG_H__
#define __REMAP_CONFIG_H__

//--------------------------------------------------------
// Configuration protocol, compatible with hid-remapper.
//
// The host writes a 32-byte feature report (ID 100):
//   version(1) command(1) data(26) crc32(4)
// then reads one back:
//   data(28) crc32(4)
// The CRC32 (standard, as zlib/binascii.crc32) covers the 28
// bytes before it. A packet with a wrong CRC or version, or an
// unknown command, turns the next read into 32 bytes of 0xFF
// (INVALID_COMMAND). A read after a command that returns nothing
// is answered with 0 bytes, i.e. the USB request is STALLed.
//
// The command codes and packet structures below come from
// hid-remapper (firmware/src/types.h, config.cc):
//
//   https://github.com/jfedor2/hid-remapper
//
//   Copyright (c) 2023 Jacek Fedorynski
//
//   Permission is hereby granted, free of charge, to any person obtaining a copy
//   of this software and associated documentation files (the "Software"), to deal
//   in the Software without restriction, including without limitation the rights
//   to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
//   copies of the Software, and to permit persons to whom the Software is
//   furnished to do so, subject to the following conditions:
//
//   The above copyright notice and this permission notice shall be included in all
//   copies or substantial portions of the Software.
//
//   THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
//   IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
//   FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
//   AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
//   LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
//   OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
//   SOFTWARE.
//--------------------------------------------------------

#include <stdint.h>
#include "config_hid_desc.h"
#include "remap_usages.h"

// Our own format version, checked in every command packet and
// returned by GET_CONFIG. Independent of hid-remapper's (18).
#define CONFIG_VERSION 1

// Same values as hid-remapper's ConfigCommand.
enum class ConfigCommand : int8_t {
    NO_COMMAND = 0,
    RESET_INTO_BOOTSEL = 1,
    SET_CONFIG = 2,
    GET_CONFIG = 3,
    CLEAR_MAPPING = 4,
    ADD_MAPPING = 5,
    GET_MAPPING = 6,
    PERSIST_CONFIG = 7,
    GET_OUR_USAGES = 8,
    GET_THEIR_USAGES = 9,
    SUSPEND = 10,
    RESUME = 11,
    PAIR_NEW_DEVICE = 12,
    CLEAR_BONDS = 13,
    FLASH_B_SIDE = 14,
    CLEAR_MACROS = 15,
    APPEND_TO_MACRO = 16,
    GET_MACRO = 17,
    INVALID_COMMAND = 18,
    CLEAR_EXPRESSIONS = 19,
    APPEND_TO_EXPRESSION = 20,
    GET_EXPRESSION = 21,
    SET_MONITOR_ENABLED = 22,
    CLEAR_QUIRKS = 23,
    ADD_QUIRK = 24,
    GET_QUIRK = 25,
};

// PERSIST_CONFIG answer, as hid-remapper. WRITE_ERROR is ours: the
// file could not be written. UNKNOWN: the write is still in progress,
// read again (the command stays pending until a final code is read).
enum class PersistConfigReturnCode : int8_t {
    UNKNOWN = 0,
    SUCCESS = 1,
    CONFIG_TOO_BIG = 2,
    WRITE_ERROR = 3,
};

struct __attribute__((packed)) set_feature_t {
    uint8_t version;
    ConfigCommand command;
    uint8_t data[26];
    uint32_t crc32;
};

struct __attribute__((packed)) get_feature_t {
    uint8_t data[28];
    uint32_t crc32;
};

// Our layer masks are 16 bits (base layer + layers 1..9), where
// hid-remapper has 8 bits. Otherwise the same layouts, except that
// hid-remapper's partial_scroll_timeout (no scrolling here) carries
// our double_tap_window, and its gpio_debounce_time_ms and
// our_descriptor_number bytes (unused here) our
// unmapped_jog_passthrough_layer_mask.
struct __attribute__((packed)) get_config_t {
    uint8_t version;
    uint8_t flags;
    uint16_t unmapped_passthrough_layer_mask;
    uint32_t double_tap_window;
    uint16_t mapping_count;
    uint32_t our_usage_count;
    uint32_t their_usage_count;
    uint8_t interval_override;
    uint32_t tap_hold_threshold;
    uint16_t unmapped_jog_passthrough_layer_mask;
    uint8_t macro_entry_duration;
    uint16_t quirk_count;
};

struct __attribute__((packed)) set_config_t {
    uint8_t flags;
    uint16_t unmapped_passthrough_layer_mask;
    uint32_t double_tap_window;
    uint8_t interval_override;
    uint32_t tap_hold_threshold;
    uint16_t unmapped_jog_passthrough_layer_mask;
    uint8_t macro_entry_duration;
};

struct __attribute__((packed)) get_indexed_t {
    uint32_t requested_index;
};

// One mapping, as sent by ADD_MAPPING and returned by GET_MAPPING
// (hid-remapper's mapping_config11_t without its hub_ports byte).
struct __attribute__((packed)) mapping_config11_t {
    uint32_t target_usage;
    uint32_t source_usage;
    int32_t scaling;  // * 1000
    uint16_t layer_mask;  // bit 0 = base layer, bit n = layer n (1..9)
    uint8_t flags;
};

// mapping_config11_t.flags, as in hid-remapper's config tool.
#define CONFIG_MAPPING_FLAG_STICKY  (1 << 0)
#define CONFIG_MAPPING_FLAG_TAP     (1 << 1)
#define CONFIG_MAPPING_FLAG_HOLD    (1 << 2)
// Ours: active during the second press of a double tap (remap_engine.h).
#define CONFIG_MAPPING_FLAG_DOUBLE_TAP (1 << 3)

// Layers: the base layer (0, active when no other layer is) and layers
// 1..9, activated by mappings to 0xFFF1_0001..0009. Layer n goes with
// CAMn (LED blink, see CONFIG_FLAG_CAM_LED_BLINK).
#define CONFIG_NLAYERS              10
#define CONFIG_ALL_LAYERS           ((1u << CONFIG_NLAYERS) - 1)

// Macros, packet formats of hid-remapper.
#define MACRO_ITEMS_IN_PACKET 6

struct __attribute__((packed)) append_to_macro_t {
    uint8_t macro;
    uint8_t nitems;
    uint32_t usages[MACRO_ITEMS_IN_PACKET];
};

struct __attribute__((packed)) get_macro_t {
    uint32_t requested_macro;
    uint32_t requested_macro_item;
};

struct __attribute__((packed)) get_macro_response_t {
    uint8_t nitems;
    uint32_t usages[MACRO_ITEMS_IN_PACKET];
};

// A macro is a sequence of steps, each step a set of usages pressed
// together. It is stored flat, steps separated by a 0 usage, which is
// also how GET_MACRO returns it. 'started' tells an empty macro (no
// step) from a macro whose only step is empty.
#define CONFIG_MACRO_MAX_ITEMS 32     // usages + separators, per macro

typedef struct {
    uint8_t  len;
    uint8_t  started;
    uint32_t items[CONFIG_MACRO_MAX_ITEMS];
} config_macro_t;

// GET_OUR_USAGES / GET_THEIR_USAGES answer.
#define NUSAGES_IN_PACKET 3
struct __attribute__((packed)) usages_list_t {
    usage_rle_t usages[NUSAGES_IN_PACKET];
};
#define CONFIG_MAX_MAPPINGS         256

static_assert(sizeof(set_feature_t) == CONFIG_SIZE, "set_feature_t must be 32 bytes");
static_assert(sizeof(get_feature_t) == CONFIG_SIZE, "get_feature_t must be 32 bytes");
static_assert(sizeof(get_config_t) <= sizeof(get_feature_t::data), "get_config_t too big");
static_assert(sizeof(set_config_t) <= sizeof(set_feature_t::data), "set_config_t too big");
static_assert(sizeof(append_to_macro_t) <= sizeof(set_feature_t::data), "append_to_macro_t too big");
static_assert(sizeof(get_macro_response_t) <= sizeof(get_feature_t::data), "get_macro_response_t too big");
static_assert(sizeof(mapping_config11_t) == 15, "mapping_config11_t must be 15 bytes");
static_assert(sizeof(usages_list_t) <= sizeof(get_feature_t::data), "usages_list_t too big");

// Default values, as in hid-remapper's config tool (common.py).
#define DEFAULT_DOUBLE_TAP_WINDOW       250000    // us
#define DEFAULT_TAP_HOLD_THRESHOLD      200000    // us
#define DEFAULT_MACRO_ENTRY_DURATION    1
#define DEFAULT_UNMAPPED_PASSTHROUGH    CONFIG_ALL_LAYERS
#define DEFAULT_UNMAPPED_JOG_PASSTHROUGH CONFIG_ALL_LAYERS


// State of one configuration channel: the command whose answer
// the next read returns, and its parameter. The USB feature report
// and the CLI each have their own channel, so a CLI command never
// changes what a USB read returns, and the other way round.
typedef struct {
    ConfigCommand last_command;
    uint32_t      requested_index;
    uint32_t      requested_secondary_index;
} config_channel_t;

#define CONFIG_CHANNEL_INIT { ConfigCommand::NO_COMMAND, 0, 0 }


// Builds the usage lists. Call once at boot, before USB is attached.
void config_init(void);

// CRC32 of len bytes, same result as hid-remapper's crc32()
// (reflected, polynomial 0xEDB88320, init and final xor 0xFFFFFFFF).
uint32_t config_crc32(const uint8_t* buf, int len);

// Handles a 32-byte command packet (SET_REPORT feature 100,
// report ID already removed).
void config_handle_set(config_channel_t* ch, const uint8_t* buffer, uint16_t bufsize);

// Fills the answer to the last command (GET_REPORT feature 100,
// without report ID). Returns its length: CONFIG_SIZE, or 0 when
// there is nothing to return (the USB request is then STALLed).
uint16_t config_handle_get(config_channel_t* ch, uint8_t* buffer, uint16_t reqlen);

// SUSPEND / RESUME: while suspended, the remapping engine should
// leave the inputs alone (not used yet).
bool config_suspended(void);
// Link with the host cut: if a tool was writing the config, loads the saved
// one again and returns true. Changes that are complete are kept.
bool config_abort_write(void);

// Mapping table, in RAM only for now (CLEAR_MAPPING / ADD_MAPPING /
// GET_MAPPING). Safe to call from any task.
uint16_t config_mapping_count(void);
bool config_get_mapping(uint16_t index, mapping_config11_t* mapping);

// Editing of the config from the CLI (cfg clear, map, macro, set), in
// RAM: the saved config is not changed (cfg save does it).
void config_clear_mappings(void);
void config_clear_macros(void);
void config_reset_settings(void);     // default settings
void config_clear(void);              // the three above
// Inserts a mapping at index (0..count), the next ones move down; false
// if out of range or when the table is full.
bool config_insert_mapping(uint16_t index, const mapping_config11_t* mapping);
// Moves a mapping: it ends up at index to. False if out of range.
bool config_move_mapping(uint16_t from, uint16_t to);
// Removes mapping index, the next ones move up; false if out of range.
bool config_remove_mapping(uint16_t index);
// Replaces mapping index; false if out of range.
bool config_set_mapping(uint16_t index, const mapping_config11_t* mapping);

// Copies the whole table (up to max entries) in one go and returns the
// number of mappings. *generation receives the change counter of the
// copied table.
uint16_t config_copy_mappings(mapping_config11_t* dst, uint16_t max, uint32_t* generation);

// Copies the CONFIG_NMACROS macros (CLEAR_MACROS / APPEND_TO_MACRO /
// GET_MACRO).
void config_copy_macros(config_macro_t* dst);
bool config_get_macro(uint8_t index, config_macro_t* macro);

// Incremented on every change of the mappings, macros or settings: the engine
// reloads its copy when it differs (and the config is not suspended).
uint32_t config_generation(void);

// Layers on which a key with no mapping on that layer is sent to Resolve
// (unmapped_jog_passthrough_layer_mask: the same for the jog wheel).
uint16_t config_unmapped_passthrough_layer_mask(void);

// Global settings, written by SET_CONFIG (set_config_t) and returned by
// GET_CONFIG. Only flags, unmapped_passthrough_layer_mask,
// unmapped_jog_passthrough_layer_mask, double_tap_window,
// tap_hold_threshold and macro_entry_duration are used; the other
// fields are kept so that a config read back is the one written.
//
// flags: bits 4..6 are hid-remapper's and are only stored.
// Bit 7 is ours: CONFIG_FLAG_CAM_LED_BLINK, blink the CAMn LED for
// about 1 s when layer n (1..9) becomes active (led_overlay).
// Bit 3 is ours: CONFIG_FLAG_EXCLUSIVE_STICKY_LAYERS, a sticky layer
// mapping that turns on turns off the other sticky layer mappings
// (remap_engine.h).
#define CONFIG_FLAG_CAM_LED_BLINK_BIT   7
#define CONFIG_FLAG_CAM_LED_BLINK       (1 << CONFIG_FLAG_CAM_LED_BLINK_BIT)
#define CONFIG_FLAG_EXCLUSIVE_STICKY_LAYERS_BIT 3
#define CONFIG_FLAG_EXCLUSIVE_STICKY_LAYERS     (1 << CONFIG_FLAG_EXCLUSIVE_STICKY_LAYERS_BIT)

typedef struct {
    uint8_t  flags;
    uint16_t unmapped_passthrough_layer_mask;
    uint32_t double_tap_window;          // us, between the taps of a double tap
    uint8_t  interval_override;          // unused
    uint32_t tap_hold_threshold;         // us
    uint16_t unmapped_jog_passthrough_layer_mask;
    uint8_t  macro_entry_duration;       // extra 1 ms frames per macro step
} config_settings_t;

void config_get_settings(config_settings_t* settings);
void config_set_settings(const config_settings_t* settings);

// Replaces the whole config at once (used when loading /config.bin).
// macros: CONFIG_NMACROS macros, or nullptr to clear them (then set
// them with config_set_macro()).
void config_replace(const config_settings_t* settings,
                    const mapping_config11_t* mappings, uint16_t count,
                    const config_macro_t* macros);
void config_set_macro(uint8_t index, const config_macro_t* macro);

void config_default_settings(config_settings_t* settings);

//--------------------------------------------------------
// Persistence (remap_persist.cpp): /config.bin in InternalFS.
// Flash access: call from the loop task only.
//--------------------------------------------------------
#define CONFIG_FILE      "/config.bin"
#define CONFIG_FILE_TMP  "/config.tmp"

// Writes the current config. SUCCESS, CONFIG_TOO_BIG or WRITE_ERROR.
PersistConfigReturnCode config_persist(void);

// Loads /config.bin. False (config unchanged) if it is missing, of
// another version, truncated or with a bad CRC.
bool config_load(void);

// Removes /config.bin: the built-in config is used at the next boot.
bool config_erase(void);

// Runs a PERSIST_CONFIG requested over USB. Call from loop().
void config_task(void);

// Built-in config, loaded at boot (config_init()) when there is no
// valid /config.bin: same behaviour as
// the old hard-coded keymap. CAM1..9 -> Alt+1..9 (0x0007_041E..) on the base layer,
// every other key goes to Resolve, on every layer; default settings.
void config_load_defaults(void);
#endif
