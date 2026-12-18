// Persistence of the remapping config in InternalFS (/config.bin).
//
// File format (little-endian, packed), version PERSIST_VERSION:
//   persist_header_t   magic "SERC", then our fields of hid-remapper's
//                      persist_config_v12_t (version, flags,
//                      unmapped_passthrough_layer_mask, mapping_count,
//                      tap_hold_threshold, macro_entry_duration)
//                      + macro_count + double_tap_window
//                      + unmapped_jog_passthrough_layer_mask (version 2;
//                      a version 1 file, without it, is still read)
//   mapping_config11_t[mapping_count]
//   macro_count times:  uint8 started, uint8 len, uint32 items[len]
//   uint32 crc32       of everything before it
//
// The file is written to /config.tmp, then renamed over /config.bin
// (LittleFS replaces the destination atomically), so a reset at any
// point leaves either the previous or the new /config.bin. At boot, a
// valid /config.tmp is used if /config.bin is missing (a save
// interrupted by an older firmware, which removed /config.bin first).
//
// The file is built in, and read from, a single buffer: no other copy
// of the config.

#include <Arduino.h>
#include <Adafruit_LittleFS.h>
#include <InternalFileSystem.h>
#include "remap_config.h"
#include "debug.h"

using namespace Adafruit_LittleFS_Namespace;

// Any other file (wrong magic, version, size or CRC, e.g. one written by
// an earlier development build) is rejected: built-in config.
#define PERSIST_MAGIC   0x43524553u     // "SERC"
#define PERSIST_VERSION 2

struct __attribute__((packed)) persist_header_v1_t {
    uint32_t magic;
    uint8_t  version;
    uint8_t  flags;
    uint16_t unmapped_passthrough_layer_mask;
    uint16_t mapping_count;
    uint32_t tap_hold_threshold;
    uint8_t  macro_entry_duration;
    uint8_t  macro_count;
    uint32_t double_tap_window;
};

struct __attribute__((packed)) persist_header_t {
    uint32_t magic;
    uint8_t  version;
    uint8_t  flags;
    uint16_t unmapped_passthrough_layer_mask;
    uint16_t mapping_count;
    uint32_t tap_hold_threshold;
    uint8_t  macro_entry_duration;
    uint8_t  macro_count;
    uint32_t double_tap_window;
    uint16_t unmapped_jog_passthrough_layer_mask;
};

#define PERSIST_MAX_SIZE (sizeof(persist_header_t) \
                          + CONFIG_MAX_MAPPINGS * sizeof(mapping_config11_t) \
                          + CONFIG_NMACROS * (2 + CONFIG_MACRO_MAX_ITEMS * sizeof(uint32_t)) \
                          + sizeof(uint32_t))

// Work buffer (loop task only).
static uint8_t            buffer[PERSIST_MAX_SIZE];

static bool put(uint32_t* pos, const void* data, uint32_t len)
{
    if(*pos + len > sizeof(buffer)) return false;
    memcpy(buffer + *pos, data, len);
    *pos += len;
    return true;
}

static bool get(uint32_t* pos, uint32_t size, void* data, uint32_t len)
{
    if(*pos + len > size) return false;
    memcpy(data, buffer + *pos, len);
    *pos += len;
    return true;
}

PersistConfigReturnCode config_persist(void)
{
    config_settings_t s;
    config_get_settings(&s);
    // The mappings go straight to their place in the buffer, after the
    // header (filled once their number is known).
    uint16_t count = config_copy_mappings((mapping_config11_t*) (buffer + sizeof(persist_header_t)),
                                          CONFIG_MAX_MAPPINGS, nullptr);

    persist_header_t h;
    h.magic = PERSIST_MAGIC;
    h.version = PERSIST_VERSION;
    h.flags = s.flags;
    h.unmapped_passthrough_layer_mask = s.unmapped_passthrough_layer_mask;
    h.mapping_count = count;
    h.tap_hold_threshold = s.tap_hold_threshold;
    h.macro_entry_duration = s.macro_entry_duration;
    h.macro_count = CONFIG_NMACROS;
    h.double_tap_window = s.double_tap_window;
    h.unmapped_jog_passthrough_layer_mask = s.unmapped_jog_passthrough_layer_mask;

    memcpy(buffer, &h, sizeof(h));
    uint32_t pos = sizeof(h) + count * sizeof(mapping_config11_t);
    bool ok = true;
    for(uint8_t n = 0; ok && n < CONFIG_NMACROS; n++)
    {
        config_macro_t m;
        config_get_macro(n, &m);
        ok = put(&pos, &m.started, 1) && put(&pos, &m.len, 1) &&
             put(&pos, m.items, m.len * sizeof(uint32_t));
    }
    uint32_t crc = config_crc32(buffer, pos);
    ok = ok && put(&pos, &crc, sizeof(crc));
    if(!ok)
    {
        DBG_PRINTF("[CFG] persist: config too big\n");
        return PersistConfigReturnCode::CONFIG_TOO_BIG;
    }

    InternalFS.remove(CONFIG_FILE_TMP);   // FILE_O_WRITE appends
    File f(InternalFS);
    if(!f.open(CONFIG_FILE_TMP, FILE_O_WRITE))
    {
        DBG_PRINTF("[CFG] persist: cannot create %s\n", CONFIG_FILE_TMP);
        return PersistConfigReturnCode::WRITE_ERROR;
    }
    size_t written = f.write(buffer, pos);
    f.close();
    if(written != pos)
    {
        DBG_PRINTF("[CFG] persist: write error (%u/%lu)\n", (unsigned) written, (unsigned long) pos);
        InternalFS.remove(CONFIG_FILE_TMP);
        return PersistConfigReturnCode::WRITE_ERROR;
    }
    if(!InternalFS.rename(CONFIG_FILE_TMP, CONFIG_FILE))
    {
        DBG_PRINTF("[CFG] persist: rename failed\n");
        return PersistConfigReturnCode::WRITE_ERROR;
    }
    DBG_PRINTF("[CFG] persist: %lu bytes, %u mappings\n", (unsigned long) pos, count);
    return PersistConfigReturnCode::SUCCESS;
}

// Reads and checks a config file, then applies it.
static bool load_file(const char* path)
{
    File f(InternalFS);
    if(!f.open(path, FILE_O_READ))
    {
        DBG_PRINTF("[CFG] %s not found\n", path);
        return false;
    }
    uint32_t size = f.size();
    uint32_t got = 0;
    if(size >= sizeof(persist_header_v1_t) + sizeof(uint32_t) && size <= sizeof(buffer))
    {
        got = f.read(buffer, size);
    }
    f.close();
    if(got != size || got == 0)
    {
        DBG_PRINTF("[CFG] %s: bad size %lu\n", path, (unsigned long) size);
        return false;
    }

    uint32_t crc;
    memcpy(&crc, buffer + size - sizeof(crc), sizeof(crc));
    if(config_crc32(buffer, size - sizeof(crc)) != crc)
    {
        DBG_PRINTF("[CFG] %s: bad CRC\n", path);
        return false;
    }
    size -= sizeof(crc);

    // Version 1: the same header without its last field.
    persist_header_t h;
    uint32_t pos = 0;
    get(&pos, size, &h, sizeof(persist_header_v1_t));
    h.unmapped_jog_passthrough_layer_mask = DEFAULT_UNMAPPED_JOG_PASSTHROUGH;
    if(h.version == PERSIST_VERSION && !get(&pos, size, &h.unmapped_jog_passthrough_layer_mask,
                                            sizeof(h.unmapped_jog_passthrough_layer_mask)))
    {
        DBG_PRINTF("[CFG] %s: truncated\n", path);
        return false;
    }
    if(h.magic != PERSIST_MAGIC || (h.version != PERSIST_VERSION && h.version != 1) ||
       h.mapping_count > CONFIG_MAX_MAPPINGS || h.macro_count > CONFIG_NMACROS)
    {
        DBG_PRINTF("[CFG] %s: version %u / %u mappings / %u macros not supported\n",
                   path, h.version, h.mapping_count, h.macro_count);
        return false;
    }

    // Checked first, applied once known to be valid: the mappings are
    // used where they are in the buffer, the macros read again.
    const uint32_t mappings_pos = pos;
    pos += h.mapping_count * sizeof(mapping_config11_t);
    bool ok = pos <= size;
    const uint32_t macros_pos = pos;
    for(uint8_t n = 0; ok && n < h.macro_count; n++)
    {
        config_macro_t m;
        ok = get(&pos, size, &m.started, 1) && get(&pos, size, &m.len, 1) &&
             m.len <= CONFIG_MACRO_MAX_ITEMS &&
             get(&pos, size, m.items, m.len * sizeof(uint32_t));
    }
    if(!ok || pos != size)
    {
        DBG_PRINTF("[CFG] %s: inconsistent content\n", path);
        return false;
    }

    config_settings_t s;
    config_default_settings(&s);          // fields not saved
    s.flags = h.flags;
    s.unmapped_passthrough_layer_mask = h.unmapped_passthrough_layer_mask;
    s.tap_hold_threshold = h.tap_hold_threshold;
    s.macro_entry_duration = h.macro_entry_duration;
    s.double_tap_window = h.double_tap_window;
    s.unmapped_jog_passthrough_layer_mask = h.unmapped_jog_passthrough_layer_mask;
    config_replace(&s, (const mapping_config11_t*) (buffer + mappings_pos), h.mapping_count, nullptr);
    pos = macros_pos;
    for(uint8_t n = 0; n < h.macro_count; n++)
    {
        config_macro_t m;
        memset(&m, 0, sizeof(m));
        get(&pos, size, &m.started, 1);
        get(&pos, size, &m.len, 1);
        get(&pos, size, m.items, m.len * sizeof(uint32_t));
        config_set_macro(n, &m);
    }
    DBG_PRINTF("[CFG] %s loaded: %u mappings\n", path, h.mapping_count);
    return true;
}

bool config_load(void)
{
    if(load_file(CONFIG_FILE)) return true;
    if(!InternalFS.exists(CONFIG_FILE) && load_file(CONFIG_FILE_TMP))
    {
        // Save interrupted between the removal of /config.bin and the
        // rename (older firmware): finish it.
        InternalFS.rename(CONFIG_FILE_TMP, CONFIG_FILE);
        DBG_PRINTF("[CFG] %s recovered\n", CONFIG_FILE_TMP);
        return true;
    }
    DBG_PRINTF("[CFG] built-in config\n");
    return false;
}

bool config_erase(void)
{
    InternalFS.remove(CONFIG_FILE_TMP);
    if(!InternalFS.exists(CONFIG_FILE)) return true;
    return InternalFS.remove(CONFIG_FILE);
}
