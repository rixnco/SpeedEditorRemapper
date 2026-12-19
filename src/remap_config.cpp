// Configuration protocol, compatible with hid-remapper.
//
// handle_set/handle_get follow hid-remapper's handle_set_report1()
// and handle_get_report1() (firmware/src/config.cc), Copyright (c)
// 2023 Jacek Fedorynski, MIT License: see remap_config.h for the
// full notice.

#include <Arduino.h>
#include <string.h>
#include "remap_config.h"
#include "debug.h"

static volatile bool suspended = false;

// PERSIST_CONFIG: requested from the USB task, done by config_task()
// in the loop task (flash writes), result returned by the next read.
static volatile bool persist_requested = false;
static volatile PersistConfigReturnCode persist_result = PersistConfigReturnCode::UNKNOWN;

// Mapping table. Written from the USB task (feature report) and the
// loop task (CLI), read by both: every access goes through a short
// critical section.
static mapping_config11_t mappings[CONFIG_MAX_MAPPINGS];
static uint16_t mapping_count = 0;
static volatile uint32_t generation = 0;
static config_macro_t macros[CONFIG_NMACROS];

static volatile config_settings_t settings = {
    0,                                  // flags
    DEFAULT_UNMAPPED_PASSTHROUGH,
    DEFAULT_DOUBLE_TAP_WINDOW,
    0,                                  // interval_override
    DEFAULT_TAP_HOLD_THRESHOLD,
    DEFAULT_UNMAPPED_JOG_PASSTHROUGH,
    DEFAULT_MACRO_ENTRY_DURATION,
};

uint16_t config_mapping_count(void)
{
    return mapping_count;
}

bool config_get_mapping(uint16_t index, mapping_config11_t* mapping)
{
    bool ok = false;
    taskENTER_CRITICAL();
    if(index < mapping_count)
    {
        *mapping = mappings[index];
        ok = true;
    }
    taskEXIT_CRITICAL();
    return ok;
}

static void clear_mappings(void)
{
    taskENTER_CRITICAL();
    mapping_count = 0;
    generation++;
    taskEXIT_CRITICAL();
}

static bool add_mapping(const mapping_config11_t* mapping)
{
    bool ok = false;
    taskENTER_CRITICAL();
    if(mapping_count < CONFIG_MAX_MAPPINGS)
    {
        mappings[mapping_count++] = *mapping;
        generation++;
        ok = true;
    }
    taskEXIT_CRITICAL();
    return ok;
}

static void clear_macros(void);

void config_clear_mappings(void)
{
    clear_mappings();
}

void config_clear_macros(void)
{
    clear_macros();
}

void config_reset_settings(void)
{
    config_settings_t s;
    config_default_settings(&s);
    config_set_settings(&s);
}

void config_clear(void)
{
    clear_mappings();
    clear_macros();
    config_reset_settings();
}

bool config_insert_mapping(uint16_t index, const mapping_config11_t* mapping)
{
    bool ok = false;
    taskENTER_CRITICAL();
    if(index <= mapping_count && mapping_count < CONFIG_MAX_MAPPINGS)
    {
        memmove(&mappings[index + 1], &mappings[index],
                (mapping_count - index) * sizeof(mapping_config11_t));
        mappings[index] = *mapping;
        mapping_count++;
        generation++;
        ok = true;
    }
    taskEXIT_CRITICAL();
    return ok;
}

bool config_move_mapping(uint16_t from, uint16_t to)
{
    bool ok = false;
    taskENTER_CRITICAL();
    if(from < mapping_count && to < mapping_count)
    {
        mapping_config11_t m = mappings[from];
        if(from < to)
        {
            memmove(&mappings[from], &mappings[from + 1],
                    (to - from) * sizeof(mapping_config11_t));
        }
        else
        {
            memmove(&mappings[to + 1], &mappings[to],
                    (from - to) * sizeof(mapping_config11_t));
        }
        mappings[to] = m;
        generation++;
        ok = true;
    }
    taskEXIT_CRITICAL();
    return ok;
}

bool config_set_mapping(uint16_t index, const mapping_config11_t* mapping)
{
    bool ok = false;
    taskENTER_CRITICAL();
    if(index < mapping_count)
    {
        mappings[index] = *mapping;
        generation++;
        ok = true;
    }
    taskEXIT_CRITICAL();
    return ok;
}

bool config_remove_mapping(uint16_t index)
{
    bool ok = false;
    taskENTER_CRITICAL();
    if(index < mapping_count)
    {
        memmove(&mappings[index], &mappings[index + 1],
                (mapping_count - index - 1) * sizeof(mapping_config11_t));
        mapping_count--;
        generation++;
        ok = true;
    }
    taskEXIT_CRITICAL();
    return ok;
}

uint16_t config_copy_mappings(mapping_config11_t* dst, uint16_t max, uint32_t* gen)
{
    taskENTER_CRITICAL();
    uint16_t count = (mapping_count < max) ? mapping_count : max;
    memcpy(dst, mappings, count * sizeof(mapping_config11_t));
    if(gen) *gen = generation;
    taskEXIT_CRITICAL();
    return count;
}

void config_copy_macros(config_macro_t* dst)
{
    taskENTER_CRITICAL();
    memcpy(dst, macros, sizeof(macros));
    taskEXIT_CRITICAL();
}

bool config_get_macro(uint8_t index, config_macro_t* macro)
{
    if(index >= CONFIG_NMACROS) return false;
    taskENTER_CRITICAL();
    *macro = macros[index];
    taskEXIT_CRITICAL();
    return true;
}

static void clear_macros(void)
{
    taskENTER_CRITICAL();
    memset(macros, 0, sizeof(macros));
    generation++;
    taskEXIT_CRITICAL();
}

// As hid-remapper's APPEND_TO_MACRO: a 0 usage starts a new step, the
// others are added to the last step. Returns false when the macro
// number is out of range or the macro is full (what fits is kept).
static bool append_to_macro(const append_to_macro_t* a)
{
    if(a->macro >= CONFIG_NMACROS) return false;
    bool ok = true;
    taskENTER_CRITICAL();
    config_macro_t* m = &macros[a->macro];
    m->started = 1;
    for(int i = 0; (i < MACRO_ITEMS_IN_PACKET) && (i < a->nitems); i++)
    {
        if(m->len >= CONFIG_MACRO_MAX_ITEMS) { ok = false; break; }
        m->items[m->len++] = a->usages[i];
    }
    generation++;
    taskEXIT_CRITICAL();
    return ok;
}

static void get_macro(uint32_t macro, uint32_t item, get_macro_response_t* r)
{
    r->nitems = 0;
    if(macro >= CONFIG_NMACROS) return;
    taskENTER_CRITICAL();
    const config_macro_t* m = &macros[macro];
    while(r->nitems < MACRO_ITEMS_IN_PACKET && item + r->nitems < m->len)
    {
        r->usages[r->nitems] = m->items[item + r->nitems];
        r->nitems++;
    }
    taskEXIT_CRITICAL();
}

uint32_t config_generation(void)
{
    return generation;
}

uint16_t config_unmapped_passthrough_layer_mask(void)
{
    return settings.unmapped_passthrough_layer_mask;
}

void config_get_settings(config_settings_t* s)
{
    taskENTER_CRITICAL();
    memcpy(s, (const void*) &settings, sizeof(*s));
    taskEXIT_CRITICAL();
}

void config_set_settings(const config_settings_t* s)
{
    taskENTER_CRITICAL();
    memcpy((void*) &settings, s, sizeof(*s));
    generation++;
    taskEXIT_CRITICAL();
}



void config_replace(const config_settings_t* s,
                    const mapping_config11_t* new_mappings, uint16_t count,
                    const config_macro_t* new_macros)
{
    if(count > CONFIG_MAX_MAPPINGS) count = CONFIG_MAX_MAPPINGS;
    taskENTER_CRITICAL();
    memcpy((void*) &settings, s, sizeof(settings));
    memcpy(mappings, new_mappings, count * sizeof(mapping_config11_t));
    mapping_count = count;
    if(new_macros) memcpy(macros, new_macros, sizeof(macros));
    else           memset(macros, 0, sizeof(macros));
    generation++;
    taskEXIT_CRITICAL();
}

void config_set_macro(uint8_t index, const config_macro_t* macro)
{
    if(index >= CONFIG_NMACROS) return;
    taskENTER_CRITICAL();
    macros[index] = *macro;
    generation++;
    taskEXIT_CRITICAL();
}

void config_default_settings(config_settings_t* s)
{
    s->flags = CONFIG_FLAG_EXCLUSIVE_STICKY_LAYERS;
    s->unmapped_passthrough_layer_mask = DEFAULT_UNMAPPED_PASSTHROUGH;   // every layer
    s->double_tap_window = DEFAULT_DOUBLE_TAP_WINDOW;
    s->interval_override = 0;
    s->tap_hold_threshold = DEFAULT_TAP_HOLD_THRESHOLD;
    s->unmapped_jog_passthrough_layer_mask = DEFAULT_UNMAPPED_JOG_PASSTHROUGH;
    s->macro_entry_duration = DEFAULT_MACRO_ENTRY_DURATION;
}

void config_load_defaults(void)
{
    config_clear();
    for(uint8_t n = 0; n < 9; n++)
    {
        uint32_t cam = USAGE_PAGE_SE_KEY | (0x33 + n);     // KEY_SE_CAM1..9
        mapping_config11_t m;
        m.source_usage = cam;
        m.scaling = 1000;
        m.layer_mask = 0x0001;                            // base layer
        m.flags = 0;
        m.target_usage = USAGE_KEYBOARD_MOD_LALT | (USAGE_KEYBOARD_1 + n);   // Alt+'1'..'9'
        add_mapping(&m);
    }
}

void config_init(void)
{
    usages_init();
    // Saved config (/config.bin), or the built-in one.
    if(!config_load()) config_load_defaults();
}

// A tool suspends the engine, writes the whole config, then resumes it.
// When it is cut in between, what it wrote is incomplete: the saved config
// is loaded again. Returns false when there was nothing to do.
bool config_abort_write(void)
{
    if(!suspended) return false;
    if(!config_load()) config_load_defaults();
    suspended = false;
    generation++;
    return true;
}

uint32_t config_crc32(const uint8_t* buf, int len)
{
    // Bitwise form of the table-driven crc32() of hid-remapper's
    // crc.cc: same polynomial, same init/final values, same result.
    uint32_t c = 0xFFFFFFFFu;
    for(int n = 0; n < len; n++)
    {
        c ^= buf[n];
        for(int k = 0; k < 8; k++)
        {
            c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
        }
    }
    return c ^ 0xFFFFFFFFu;
}

static bool checksum_ok(const uint8_t* buffer, uint16_t data_size)
{
    uint32_t crc;
    memcpy(&crc, buffer + data_size - 4, sizeof(crc));
    return config_crc32(buffer, data_size - 4) == crc;
}

static bool command_version_ok(const uint8_t* buffer)
{
    return ((const set_feature_t*) buffer)->version == CONFIG_VERSION;
}

bool config_suspended(void)
{
    return suspended;
}

static void fill_get_config(get_config_t* config)
{
    config_settings_t s;
    config_get_settings(&s);
    config->version = CONFIG_VERSION;
    config->flags = s.flags;
    config->unmapped_passthrough_layer_mask = s.unmapped_passthrough_layer_mask;
    config->double_tap_window = s.double_tap_window;
    config->mapping_count = mapping_count;
    config->our_usage_count = usages_our_count();
    config->their_usage_count = usages_their_count();
    config->interval_override = s.interval_override;
    config->tap_hold_threshold = s.tap_hold_threshold;
    config->unmapped_jog_passthrough_layer_mask = s.unmapped_jog_passthrough_layer_mask;
    config->macro_entry_duration = s.macro_entry_duration;
    config->quirk_count = 0;
}

void config_handle_set(config_channel_t* ch, const uint8_t* buffer, uint16_t bufsize)
{
    if(bufsize < CONFIG_SIZE) return;

    if(!checksum_ok(buffer, CONFIG_SIZE) || !command_version_ok(buffer))
    {
        ch->last_command = ConfigCommand::INVALID_COMMAND;
        return;
    }

    const set_feature_t* config_buffer = (const set_feature_t*) buffer;
    ch->last_command = config_buffer->command;
    switch(config_buffer->command)
    {
        case ConfigCommand::NO_COMMAND:
            break;
        case ConfigCommand::SET_CONFIG: {
            // Every field is stored and returned by GET_CONFIG; only
            // interval_override is not used.
            set_config_t config;
            memcpy(&config, config_buffer->data, sizeof(config));
            config_settings_t s;
            s.flags = config.flags;
            s.unmapped_passthrough_layer_mask = config.unmapped_passthrough_layer_mask;
            s.double_tap_window = config.double_tap_window;
            s.interval_override = config.interval_override;
            s.tap_hold_threshold = config.tap_hold_threshold;
            s.unmapped_jog_passthrough_layer_mask = config.unmapped_jog_passthrough_layer_mask;
            s.macro_entry_duration = config.macro_entry_duration;
            config_set_settings(&s);
            break;
        }
        case ConfigCommand::GET_CONFIG:
            break;
        case ConfigCommand::SUSPEND:
            suspended = true;
            break;
        case ConfigCommand::RESUME:
            suspended = false;
            generation++;   // the engine reloads the config
            break;
        case ConfigCommand::CLEAR_MAPPING:
            clear_mappings();
            break;
        case ConfigCommand::ADD_MAPPING: {
            mapping_config11_t mapping;
            memcpy(&mapping, config_buffer->data, sizeof(mapping));
            if(!add_mapping(&mapping))
            {
                // Table full. hid-remapper has no limit; here the
                // next read tells the host it failed.
                ch->last_command = ConfigCommand::INVALID_COMMAND;
            }
            break;
        }
        case ConfigCommand::PERSIST_CONFIG:
            persist_result = PersistConfigReturnCode::UNKNOWN;
            persist_requested = true;
            break;
        case ConfigCommand::CLEAR_MACROS:
            clear_macros();
            break;
        case ConfigCommand::APPEND_TO_MACRO: {
            append_to_macro_t a;
            memcpy(&a, config_buffer->data, sizeof(a));
            if(!append_to_macro(&a))
            {
                // Bad macro number or macro full (hid-remapper has no
                // limit): the next read tells the host it failed.
                ch->last_command = ConfigCommand::INVALID_COMMAND;
            }
            break;
        }
        case ConfigCommand::GET_MACRO: {
            get_macro_t g;
            memcpy(&g, config_buffer->data, sizeof(g));
            ch->requested_index = g.requested_macro;
            ch->requested_secondary_index = g.requested_macro_item;
            break;
        }
        case ConfigCommand::GET_MAPPING:
        case ConfigCommand::GET_OUR_USAGES:
        case ConfigCommand::GET_THEIR_USAGES: {
            get_indexed_t get_indexed;
            memcpy(&get_indexed, config_buffer->data, sizeof(get_indexed));
            ch->requested_index = get_indexed.requested_index;
            break;
        }
        default:
            // Not implemented (yet): reported like an unknown command.
            ch->last_command = ConfigCommand::INVALID_COMMAND;
            break;
    }
}

uint16_t config_handle_get(config_channel_t* ch, uint8_t* buffer, uint16_t reqlen)
{
    if(reqlen < CONFIG_SIZE) return 0;

    get_feature_t* config_buffer = (get_feature_t*) buffer;
    memset(config_buffer, 0, sizeof(get_feature_t));
    switch(ch->last_command)
    {
        case ConfigCommand::INVALID_COMMAND:
            memset(config_buffer, 0xFF, sizeof(get_feature_t));
            break;
        case ConfigCommand::GET_CONFIG:
            fill_get_config((get_config_t*) config_buffer);
            break;
        case ConfigCommand::GET_MAPPING: {
            // Out of range: all zeros, as in hid-remapper.
            mapping_config11_t mapping;
            if(ch->requested_index < CONFIG_MAX_MAPPINGS &&
               config_get_mapping((uint16_t) ch->requested_index, &mapping))
            {
                memcpy(config_buffer->data, &mapping, sizeof(mapping));
            }
            break;
        }
        case ConfigCommand::PERSIST_CONFIG:
            // The flash write is done by config_task() from the loop and
            // can take a while: until it is done, answer UNKNOWN (0, "in
            // progress") and keep the command, so the host reads again
            // until it gets the result. (A STALL here was given up by the
            // tools before a real write was over.)
            config_buffer->data[0] = (uint8_t) persist_result;
            if(persist_result == PersistConfigReturnCode::UNKNOWN)
            {
                uint32_t crc = config_crc32((const uint8_t*) config_buffer, CONFIG_SIZE - 4);
                memcpy(&config_buffer->crc32, &crc, sizeof(crc));
                return CONFIG_SIZE;
            }
            break;
        case ConfigCommand::GET_MACRO: {
            get_macro_response_t r;
            memset(&r, 0, sizeof(r));
            get_macro(ch->requested_index, ch->requested_secondary_index, &r);
            memcpy(config_buffer->data, &r, sizeof(r));
            break;
        }
        case ConfigCommand::GET_OUR_USAGES:
        case ConfigCommand::GET_THEIR_USAGES: {
            bool ours = (ch->last_command == ConfigCommand::GET_OUR_USAGES);
            const usage_rle_t* list = ours ? usages_our() : usages_their();
            uint32_t count = ours ? usages_our_count() : usages_their_count();
            usages_list_t* returned = (usages_list_t*) config_buffer;
            for(uint32_t i = 0; (i < NUSAGES_IN_PACKET) && (ch->requested_index + i < count); i++)
            {
                returned->usages[i] = list[ch->requested_index + i];
            }
            break;
        }
        default:
            return 0;
    }
    uint32_t crc = config_crc32((const uint8_t*) config_buffer, CONFIG_SIZE - 4);
    memcpy(&config_buffer->crc32, &crc, sizeof(crc));
    ch->last_command = ConfigCommand::NO_COMMAND;
    return CONFIG_SIZE;
}

void config_task(void)
{
    if(!persist_requested) return;
    persist_requested = false;
    uint32_t start = millis();
    persist_result = config_persist();
    DBG_DEBUG(APP_CFG, "persist over USB: result %d in %lu ms\n",
               (int) persist_result, (unsigned long) (millis() - start));
}