// Speed Editor remapper configuration (WebHID).
//
// Fork of hid-remapper's config-tool-web (code.js),
// Copyright (c) 2023 Jacek Fedorynski, MIT License (see LICENSE).
//
// Differences: the device is found by its config collection (usage page
// 0xFF00, usage 0x30), mappings without hub ports, only the commands the firmware
// implements (no expressions, quirks, monitor, Bluetooth pairing,
// firmware flashing or descriptor selection), Speed Editor usages, the
// CAM LED blink flag (bit 7), and JSON files compatible with
// tools/config-tool (readable names accepted on import, "_comment"
// fields on export).

import crc32 from './crc.js';
import usages, { name_to_usage, usage_to_name, LAYOUTS, get_layout, set_layout } from './usages.js';
import examples from './examples.js';
import kbd_layouts from './kbd_layouts.js';
import { KEYBOARD_ANSI, KEYBOARD_ISO, KEYBOARD_WIDTH, KEYBOARD_HEIGHT, KEYBOARD_LABELS, SPEED_EDITOR,
    SPEED_EDITOR_WHEEL, SPEED_EDITOR_WIDTH, SPEED_EDITOR_HEIGHT, SPEED_EDITOR_LEDS } from './key_layouts.js';

const REPORT_ID_CONFIG = 100;
const STICKY_FLAG = 1 << 0;
const TAP_FLAG = 1 << 1;
const HOLD_FLAG = 1 << 2;
const DOUBLE_TAP_FLAG = 1 << 3;     // ours
const CONFIG_SIZE = 32;
// Our format: 16-bit layer masks, base layer + layers 1..9 (hid-remapper:
// 8 bits).
const CONFIG_VERSION = 1;
const CONFIG_USAGE_PAGE = 0xFF00;
const CONFIG_USAGE = 0x0030;

// Built-in values of the firmware (src/remap_config.cpp).
const DEFAULT_DOUBLE_TAP_WINDOW = 250000;     // us; in hid-remapper's partial_scroll_timeout field
const DEFAULT_TAP_HOLD_THRESHOLD = 200000;
const DEFAULT_SCALING = 1000;
const DEFAULT_MACRO_ENTRY_DURATION = 2;

// Layers: 0 = the base layer (active when no other layer is), 1..9.
const NLAYERS = 10;
const NMACROS = 32;
const MACRO_ITEMS_IN_PACKET = 6;
const CAM_LED_BLINK_FLAG = 1 << 7;
const EXCLUSIVE_STICKY_LAYERS_FLAG = 1 << 3;     // ours

const LAYERS_USAGE_PAGE = 0xFFF10000;
const MACRO_USAGE_PAGE = 0xFFF20000;

const SET_CONFIG = 2;
const GET_CONFIG = 3;
const CLEAR_MAPPING = 4;
const ADD_MAPPING = 5;
const GET_MAPPING = 6;
const PERSIST_CONFIG = 7;
const GET_OUR_USAGES = 8;
const GET_THEIR_USAGES = 9;
const SUSPEND = 10;
const RESUME = 11;
const CLEAR_MACROS = 15;
const APPEND_TO_MACRO = 16;
const GET_MACRO = 17;

const PERSIST_CONFIG_IN_PROGRESS = 0;   // hid-remapper's UNKNOWN: read again
const PERSIST_CONFIG_SUCCESS = 1;
const PERSIST_TIMEOUT_MS = 10000;
const PERSIST_CONFIG_CONFIG_TOO_BIG = 2;
const PERSIST_CONFIG_WRITE_ERROR = 3;

const UINT8 = Symbol('uint8');
const UINT16 = Symbol('uint16');
const UINT32 = Symbol('uint32');
const INT32 = Symbol('int32');

let device = null;
let source_modal = null;
let target_modal = null;
let extra_usages = { 'source': [], 'target': [] };

function empty_macros() {
    return Array.from({ length: NMACROS }, () => []);
}

function default_config() {
    return {
        'version': CONFIG_VERSION,
        'unmapped_passthrough_layers': [0, 1, 2, 3, 4, 5, 6, 7, 8, 9],
        'unmapped_jog_passthrough_layers': [0, 1, 2, 3, 4, 5, 6, 7, 8, 9],
        'tap_hold_threshold': DEFAULT_TAP_HOLD_THRESHOLD,
        'double_tap_window': DEFAULT_DOUBLE_TAP_WINDOW,
        'macro_entry_duration': DEFAULT_MACRO_ENTRY_DURATION,
        'cam_led_blink': false,
        'exclusive_sticky_layers': true,
        // Stored by the firmware, unused.
        'interval_override': 0,
        'mappings': [],
        'macros': empty_macros(),
    };
}

let config = default_config();
let save_to_device_checkmark_timeout_id = null;
let busy = false;
let modal_return_mapping = null;
let modal_return_element = null;

document.addEventListener("DOMContentLoaded", function () {
    document.getElementById("open_device").addEventListener("click", open_device);
    document.getElementById("load_from_device").addEventListener("click", load_from_device);
    document.getElementById("save_to_device").addEventListener("click", save_to_device);
    document.getElementById("add_mapping").addEventListener("click", add_mapping_onclick);
    document.getElementById("download_json").addEventListener("click", download_json);
    document.getElementById("upload_json").addEventListener("click", upload_json);
    document.getElementById("file_input").addEventListener("change", file_uploaded);

    device_buttons_set_disabled_state(true);

    document.getElementById("tap_hold_threshold_input").addEventListener("change", tap_hold_threshold_onchange);
    document.getElementById("double_tap_window_input").addEventListener("change", double_tap_window_onchange);
    document.getElementById("macro_entry_duration_input").addEventListener("change", macro_entry_duration_onchange);
    document.getElementById("cam_led_blink_checkbox").addEventListener("change", cam_led_blink_onchange);
    document.getElementById("exclusive_sticky_layers_checkbox").addEventListener("change", exclusive_sticky_layers_onchange);
    setup_kbd_layout();
    setup_unmapped_passthrough('unmapped_passthrough', 'unmapped_passthrough_layers');
    setup_unmapped_passthrough('unmapped_jog_passthrough', 'unmapped_jog_passthrough_layers');

    document.getElementById("input-column-header").addEventListener("click", sort_by(['source_usage', 'target_usage', 'layers']));
    document.getElementById("output-column-header").addEventListener("click", sort_by(['target_usage', 'source_usage', 'layers']));
    document.getElementById("layer-column-header").addEventListener("click", sort_by(['layers', 'source_usage', 'target_usage']));
    document.getElementById("mappings").addEventListener("dragover", mappings_dragover);
    document.getElementById("mappings").addEventListener("drop", (e) => e.preventDefault());

    if ("hid" in navigator) {
        navigator.hid.addEventListener('disconnect', hid_on_disconnect);
    } else {
        display_error("Your browser doesn't support WebHID. Try Chrome or Edge (desktop version).");
    }

    setup_examples();
    source_modal = new bootstrap.Modal(document.getElementById('source_usage_modal'), {});
    target_modal = new bootstrap.Modal(document.getElementById('target_usage_modal'), {});
    setup_macros();
    setup_usages_modals();
    set_ui_state();
});

async function open_device() {
    if (busy) {
        return;
    }
    busy = true;

    clear_error();
    let success = false;

    try {
        const devices = await navigator.hid.requestDevice({
            filters: [{ usagePage: CONFIG_USAGE_PAGE, usage: CONFIG_USAGE }]
        });
        const config_interface = devices?.find(d => d.collections.some(
            c => c.usagePage == CONFIG_USAGE_PAGE && c.usage == CONFIG_USAGE));
        if (config_interface !== undefined) {
            device = config_interface;
            if (!device.opened) {
                await device.open().catch((err) => { display_error(err + "\nIf you're on Linux, you might need to give yourself permissions to the appropriate /dev/hidraw* device."); });
            }
            success = device.opened;
            success &&= await check_device_version();
            if (success) {
                await get_usages_from_device();
                setup_usages_modals();
            }
        }
    } catch (e) {
        display_error(e);
    }

    device_buttons_set_disabled_state(!success);

    if (!success) {
        device = null;
    }

    busy = false;
}

async function read_device_config_header() {
    await send_feature_command(GET_CONFIG);
    const [config_version, flags, unmapped_passthrough_layer_mask, double_tap_window, mapping_count, our_usage_count, their_usage_count, interval_override, tap_hold_threshold, unmapped_jog_passthrough_layer_mask, macro_entry_duration] =
        await read_config_feature([UINT8, UINT8, UINT16, UINT32, UINT16, UINT32, UINT32, UINT8, UINT32, UINT16, UINT8]);
    check_received_version(config_version);
    return {
        config_version, flags, unmapped_passthrough_layer_mask, double_tap_window, mapping_count,
        our_usage_count, their_usage_count, interval_override, tap_hold_threshold,
        unmapped_jog_passthrough_layer_mask, macro_entry_duration
    };
}

async function load_from_device() {
    if (device == null) {
        return;
    }

    if (busy) {
        return;
    }
    busy = true;

    clear_error();

    document.getElementById('load_from_device').disabled = true;

    try {
        const h = await read_device_config_header();
        let new_config = default_config();

        new_config['version'] = h.config_version;
        new_config['unmapped_passthrough_layers'] = mask_to_layer_list(h.unmapped_passthrough_layer_mask);
        new_config['unmapped_jog_passthrough_layers'] = mask_to_layer_list(h.unmapped_jog_passthrough_layer_mask);
        new_config['tap_hold_threshold'] = h.tap_hold_threshold;
        new_config['macro_entry_duration'] = h.macro_entry_duration + 1;
        new_config['cam_led_blink'] = !!(h.flags & CAM_LED_BLINK_FLAG);
        new_config['exclusive_sticky_layers'] = !!(h.flags & EXCLUSIVE_STICKY_LAYERS_FLAG);
        new_config['double_tap_window'] = h.double_tap_window;
        new_config['interval_override'] = h.interval_override;

        for (let i = 0; i < h.mapping_count; i++) {
            await send_feature_command(GET_MAPPING, [[UINT32, i]]);
            const [target_usage, source_usage, scaling, layer_mask, mapping_flags] =
                await read_config_feature([UINT32, UINT32, INT32, UINT16, UINT8]);
            new_config['mappings'].push({
                'source_usage': '0x' + source_usage.toString(16).padStart(8, '0'),
                'target_usage': '0x' + target_usage.toString(16).padStart(8, '0'),
                'layers': mask_to_layer_list(layer_mask),
                'sticky': (mapping_flags & STICKY_FLAG) != 0,
                'tap': (mapping_flags & TAP_FLAG) != 0,
                'hold': (mapping_flags & HOLD_FLAG) != 0,
                'double_tap': (mapping_flags & DOUBLE_TAP_FLAG) != 0,
                'scaling': scaling,
            });
        }

        new_config['macros'] = [];

        for (let macro_i = 0; macro_i < NMACROS; macro_i++) {
            let macro = [];
            let i = 0;
            let keep_going = true;
            while (keep_going) {
                await send_feature_command(GET_MACRO, [[UINT32, macro_i], [UINT32, i]]);
                const fields = await read_config_feature([UINT8, UINT32, UINT32, UINT32, UINT32, UINT32, UINT32]);
                const nitems = fields[0];
                const usages_ = fields.slice(1);
                if (nitems < MACRO_ITEMS_IN_PACKET) {
                    keep_going = false;
                }
                if ((macro.length == 0) && (nitems > 0)) {
                    macro = [[]];
                }
                for (const usage of usages_.slice(0, nitems)) {
                    if (usage == 0) {
                        macro.push([]);
                    } else {
                        macro.at(-1).push('0x' + usage.toString(16).padStart(8, '0'));
                    }
                }
                i += MACRO_ITEMS_IN_PACKET;
            }

            new_config['macros'].push(macro);
        }

        config = new_config;
        set_ui_state();
    } catch (e) {
        display_error(e);
    }

    if (device != null) {
        document.getElementById('load_from_device').disabled = false;
    }

    busy = false;
}

async function save_to_device() {
    if (device == null) {
        return;
    }

    if (busy) {
        return;
    }
    busy = true;

    clear_error();

    document.getElementById('save_to_device').disabled = true;
    if (save_to_device_checkmark_timeout_id != null) {
        clearTimeout(save_to_device_checkmark_timeout_id);
    }
    document.getElementById('save_to_device_checkmark').classList.add('d-none');

    let suspended = false;
    try {
        await send_feature_command(SUSPEND);
        suspended = true;
        const flags = (config['cam_led_blink'] ? CAM_LED_BLINK_FLAG : 0)
            | (config['exclusive_sticky_layers'] ? EXCLUSIVE_STICKY_LAYERS_FLAG : 0);
        await send_feature_command(SET_CONFIG, [
            [UINT8, flags],
            [UINT16, layer_list_to_mask(config['unmapped_passthrough_layers'])],
            [UINT32, config['double_tap_window']],
            [UINT8, config['interval_override']],
            [UINT32, config['tap_hold_threshold']],
            [UINT16, layer_list_to_mask(config['unmapped_jog_passthrough_layers'])],
            [UINT8, config['macro_entry_duration'] - 1],
        ]);
        await send_feature_command(CLEAR_MAPPING);

        for (const mapping of config['mappings']) {
            await send_feature_command(ADD_MAPPING, [
                [UINT32, parseInt(mapping['target_usage'], 16)],
                [UINT32, parseInt(mapping['source_usage'], 16)],
                [INT32, mapping['scaling']],
                [UINT16, layer_list_to_mask(mapping['layers'])],
                [UINT8, (mapping['sticky'] ? STICKY_FLAG : 0)
                    | (mapping['tap'] ? TAP_FLAG : 0)
                    | (mapping['hold'] ? HOLD_FLAG : 0)
                    | (mapping['double_tap'] ? DOUBLE_TAP_FLAG : 0)],
            ]);
        }

        await send_feature_command(CLEAR_MACROS);
        let macro_i = 0;
        for (const macro of config['macros']) {
            if (macro_i >= NMACROS) {
                break;
            }

            const flat_zero_separated = macro.map((x) => x.concat(["0x00"])).flat().slice(0, -1);

            for (let i = 0; i < flat_zero_separated.length; i += MACRO_ITEMS_IN_PACKET) {
                const chunk_size = i + MACRO_ITEMS_IN_PACKET > flat_zero_separated.length
                    ? flat_zero_separated.length - i
                    : MACRO_ITEMS_IN_PACKET;
                await send_feature_command(APPEND_TO_MACRO,
                    [[UINT8, macro_i], [UINT8, chunk_size]].concat(
                        flat_zero_separated
                            .slice(i, i + chunk_size)
                            .map((x) => [UINT32, parseInt(x, 16)])));
            }

            macro_i++;
        }

        // Every mapping taken? (the firmware holds 256)
        const h = await read_device_config_header();
        if (h.mapping_count != config['mappings'].length) {
            throw new Error('The device took ' + h.mapping_count + ' of the ' +
                config['mappings'].length + ' mappings. Nothing was saved to flash.');
        }

        await send_feature_command(PERSIST_CONFIG);

        // 0 = the flash write is still in progress: read again.
        let [persist_config_return_code] = await read_config_feature([UINT8]);
        const deadline = Date.now() + PERSIST_TIMEOUT_MS;
        while (persist_config_return_code == PERSIST_CONFIG_IN_PROGRESS && Date.now() < deadline) {
            await new Promise(resolve => setTimeout(resolve, 50));
            [persist_config_return_code] = await read_config_feature([UINT8]);
        }
        if (persist_config_return_code == PERSIST_CONFIG_IN_PROGRESS) {
            throw new Error('The device did not finish writing the flash in ' + PERSIST_TIMEOUT_MS / 1000 + ' s.');
        }

        await send_feature_command(RESUME);
        suspended = false;

        switch (persist_config_return_code) {
            case PERSIST_CONFIG_SUCCESS:
                document.getElementById('save_to_device_checkmark').classList.remove('d-none');
                save_to_device_checkmark_timeout_id = setTimeout(() => {
                    document.getElementById('save_to_device_checkmark').classList.add('d-none');
                    save_to_device_checkmark_timeout_id = null;
                }, 3000);
                break;
            case PERSIST_CONFIG_CONFIG_TOO_BIG:
                display_error('Configuration too big to persist.');
                break;
            case PERSIST_CONFIG_WRITE_ERROR:
                display_error('Flash write error: the configuration is active but not saved.');
                break;
            default:
                throw new Error('Unknown PERSIST_CONFIG return code (' + persist_config_return_code + ').');
        }
    } catch (e) {
        display_error(e);
        if (suspended && device != null) {
            try { await send_feature_command(RESUME); } catch (e2) { }
        }
    }

    if (device != null) {
        document.getElementById('save_to_device').disabled = false;
    }

    busy = false;
}

async function do_get_usages_from_device(command, rle_count) {
    const extra_usage_set = new Set();
    let i = 0;
    while (i < rle_count) {
        await send_feature_command(command, [[UINT32, i]]);
        const fields = await read_config_feature([UINT32, UINT32, UINT32, UINT32, UINT32, UINT32]);

        for (let j = 0; j < 3; j++) {
            const usage = fields[2 * j];
            const count = fields[2 * j + 1];
            if (usage != 0) {
                for (let k = 0; k < count; k++) {
                    extra_usage_set.add('0x' + (usage + k).toString(16).padStart(8, '0'));
                }
            }
        }

        i += 3;
    }

    const extra_usages_ = Array.from(extra_usage_set);
    extra_usages_.sort();
    return extra_usages_;
}

async function get_usages_from_device() {
    const h = await read_device_config_header();
    extra_usages['target'] = await do_get_usages_from_device(GET_OUR_USAGES, h.our_usage_count);
    extra_usages['source'] = await do_get_usages_from_device(GET_THEIR_USAGES, h.their_usage_count);
}

function set_config_ui_state() {
    document.getElementById('tap_hold_threshold_input').value = Math.round(config['tap_hold_threshold'] / 1000);
    document.getElementById('double_tap_window_input').value = Math.round(config['double_tap_window'] / 1000);
    for (let i = 0; i < NLAYERS; i++) {
        document.getElementById('unmapped_passthrough_checkbox' + i).checked =
            config['unmapped_passthrough_layers'].includes(i);
        document.getElementById('unmapped_jog_passthrough_checkbox' + i).checked =
            config['unmapped_jog_passthrough_layers'].includes(i);
    }
    document.getElementById('macro_entry_duration_input').value = config['macro_entry_duration'];
    document.getElementById('cam_led_blink_checkbox').checked = config['cam_led_blink'];
    document.getElementById('exclusive_sticky_layers_checkbox').checked = config['exclusive_sticky_layers'];
}

function set_mappings_ui_state() {
    clear_children(document.getElementById('mappings'));
    for (const mapping of config['mappings']) {
        add_mapping(mapping);
    }
}

function set_macros_ui_state() {
    let macro_i = 0;
    for (const macro of config['macros']) {
        if (macro_i >= NMACROS) {
            break;
        }

        const macro_element = document.getElementById('macro_' + macro_i);
        const macro_entries = macro_element.querySelector('.macro_entries');
        clear_children(macro_entries);
        for (const entry of macro) {
            const entry_element = add_macro_entry(macro_element);
            for (const item of entry) {
                const item_element = add_macro_item(entry_element);
                const usage_button_element = item_element.querySelector('.macro_item_usage');
                usage_button_element.querySelector('.button_label').innerText = readable_target_usage_name(item);
                usage_button_element.title = item;
                usage_button_element.setAttribute('data-hid-usage', item);
            }
            if (entry.length == 0) {
                add_macro_item(entry_element);
            }
        }

        macro_i++;
    }
    set_macro_previews();
}

function set_macro_previews() {
    for (let i = 0; i < NMACROS; i++) {
        const macro_element = document.getElementById('macro_' + i);
        const preview = Array.from(macro_element.querySelectorAll('.macro_entry'),
            (entry_element) => Array.from(entry_element.querySelectorAll('.macro_item_usage .button_label'),
                (item_element) => item_element.innerText == "Nothing" ? "∅" : item_element.innerText
            ).join('+')).join(', ');
        macro_element.querySelector('.macro_preview').innerText = preview;
    }
}

// Keyboard layout of the key names: remembered by the browser, set by an
// imported JSON's "kbd_layout", written to the export. Only names
// change; the usages (key positions) and the device config don't.
const KBD_LAYOUT_STORAGE_KEY = 'speed-editor-remapper.kbd_layout';

function setup_kbd_layout() {
    const select = document.getElementById('kbd_layout_select');
    for (const [id, description] of Object.entries(LAYOUTS)) {
        const option = document.createElement('option');
        option.value = id;
        option.innerText = description;
        select.appendChild(option);
    }
    let saved = null;
    try { saved = localStorage.getItem(KBD_LAYOUT_STORAGE_KEY); } catch (e) { }
    apply_kbd_layout((saved !== null && saved in LAYOUTS) ? saved : 'us', false);
    select.addEventListener('change', () => apply_kbd_layout(select.value, true));
}

// refresh: rebuild what shows key names (dialogs, rows, macros).
function apply_kbd_layout(name, refresh) {
    set_layout(name);
    document.getElementById('kbd_layout_select').value = name;
    try { localStorage.setItem(KBD_LAYOUT_STORAGE_KEY, name); } catch (e) { }
    setup_usages_modals();
    if (refresh) {
        set_mappings_ui_state();
        set_macros_ui_state();
    }
}

function set_ui_state() {
    set_config_ui_state();
    set_mappings_ui_state();
    set_macros_ui_state();
}

// A configuration from a JSON file or an example, in the format of
// tools/config-tool: readable names are turned into hex usages, missing
// fields get the firmware's defaults.
// Key names are read in the file's "kbd_layout" (default us, as
// set_config.py); a file that has one also sets the page's layout.
function normalize_config(json) {
    const page_layout = get_layout();
    set_layout(json['kbd_layout'] ?? 'us');
    let c;
    try {
        c = normalize_config_names(json);
    } catch (e) {
        set_layout(page_layout);
        throw e;
    }
    if ('kbd_layout' in json) {
        apply_kbd_layout(json['kbd_layout'], false);   // rows: caller's set_ui_state()
    } else {
        set_layout(page_layout);
    }
    return c;
}

function normalize_config_names(json) {
    const version = json['version'] ?? CONFIG_VERSION;
    if (version != CONFIG_VERSION) {
        throw new Error('Incompatible version (' + version + ', expected ' + CONFIG_VERSION + ').');
    }
    const c = default_config();
    for (const field of ['unmapped_passthrough_layers', 'unmapped_jog_passthrough_layers', 'tap_hold_threshold',
        'double_tap_window', 'macro_entry_duration', 'cam_led_blink', 'exclusive_sticky_layers',
        'interval_override']) {
        if (field in json) {
            c[field] = json[field];
        }
    }
    c['unmapped_passthrough_layers'] = layer_numbers(c['unmapped_passthrough_layers']);
    c['unmapped_jog_passthrough_layers'] = layer_numbers(c['unmapped_jog_passthrough_layers']);
    if (c['macro_entry_duration'] < 1 || c['macro_entry_duration'] > 256) {
        throw new Error('macro_entry_duration must be 1..256.');
    }

    const usage_field = (m, name) => {
        if (name in m) {
            return name_to_usage(m[name], name);
        }
        if ((name + '_usage') in m) {
            return name_to_usage(m[name + '_usage'], name);
        }
        throw new Error('Mapping without ' + name + ': ' + JSON.stringify(m));
    };

    c['mappings'] = (json['mappings'] ?? []).map((m) => ({
        'source_usage': usage_field(m, 'source'),
        'target_usage': usage_field(m, 'target'),
        'layers': layer_numbers(('layers' in m) ? m['layers'] : [m['layer'] ?? 0]),
        'sticky': !!m['sticky'],
        'tap': !!m['tap'],
        'hold': !!m['hold'],
        'double_tap': !!m['double_tap'],
        'scaling': m['scaling'] ?? DEFAULT_SCALING,
    }));

    const macros = json['macros'] ?? [];
    if (macros.length > NMACROS) {
        throw new Error('Too many macros (max ' + NMACROS + ').');
    }
    c['macros'] = macros.map((macro) => macro.map((step) => step.map((item) => name_to_usage(item, 'target'))));
    while (c['macros'].length < NMACROS) {
        c['macros'].push([]);
    }
    return c;
}

function add_mapping(mapping) {
    const template = document.getElementById("mapping_template");
    const container = document.getElementById("mappings");
    const clone = template.content.cloneNode(true).firstElementChild;
    clone.querySelector(".delete_button").addEventListener("click", delete_mapping(mapping, clone));
    setup_mapping_reorder(mapping, clone);
    const sticky_checkbox = clone.querySelector(".sticky_checkbox");
    sticky_checkbox.checked = mapping['sticky'];
    sticky_checkbox.addEventListener("change", sticky_onclick(mapping, sticky_checkbox));
    const tap_checkbox = clone.querySelector(".tap_checkbox");
    tap_checkbox.checked = mapping['tap'];
    tap_checkbox.addEventListener("change", tap_onclick(mapping, tap_checkbox));
    const hold_checkbox = clone.querySelector(".hold_checkbox");
    hold_checkbox.checked = mapping['hold'];
    hold_checkbox.addEventListener("change", hold_onclick(mapping, hold_checkbox));
    const double_tap_checkbox = clone.querySelector(".double_tap_checkbox");
    double_tap_checkbox.checked = mapping['double_tap'];
    double_tap_checkbox.addEventListener("change", double_tap_onclick(mapping, double_tap_checkbox));
    const scaling_input = clone.querySelector(".scaling_input");
    if (!scaling_matters(mapping)) {
        mapping['scaling'] = DEFAULT_SCALING;
    }
    scaling_input.value = mapping['scaling'] / 1000;
    scaling_input.addEventListener("input", scaling_onchange(mapping, scaling_input));
    update_scaling_cell(mapping, clone);
    const layer_template = document.getElementById("layer_checkbox_template");
    const layer_container = clone.querySelector(".layer_checkboxes");
    for (let i = 0; i < NLAYERS; i++) {
        const layer_element = layer_template.content.cloneNode(true).firstElementChild;
        const layer_checkbox = layer_element.querySelector("input");
        layer_checkbox.classList.add("layer_checkbox" + i);
        layer_element.querySelector("span").innerText = layer_label(i);
    layer_element.title = (i == 0) ? 'Base layer' : 'Layer ' + i;
        layer_checkbox.checked = mapping['layers'].includes(i);
        layer_checkbox.addEventListener("change", layer_checkbox_onchange(mapping, layer_checkbox, i));
        layer_container.appendChild(layer_element);
    }
    const source_button = clone.querySelector(".source_button");
    source_button.querySelector('.button_label').innerText = readable_usage_name(mapping['source_usage']);
    source_button.setAttribute('data-hid-usage', mapping['source_usage']);
    source_button.title = mapping['source_usage'];
    source_button.addEventListener("click", show_usage_modal(mapping, 'source', clone));
    const target_button = clone.querySelector(".target_button");
    target_button.querySelector('.button_label').innerText = readable_target_usage_name(mapping['target_usage']);
    target_button.setAttribute('data-hid-usage', mapping['target_usage']);
    target_button.title = mapping['target_usage'];
    target_button.addEventListener("click", show_usage_modal(mapping, 'target', clone));
    container.appendChild(clone);
    set_forced_layers(mapping, clone);
    if (modal_return_mapping === mapping) {
        modal_return_element = clone;
    }
}

// JSON in the format of tools/config-tool's get_config.py: hex usages,
// a "_comment" per mapping, trailing empty macros dropped.
function config_for_export() {
    const out = { 'version': CONFIG_VERSION, 'kbd_layout': get_layout() };
    Object.assign(out, structuredClone(config));
    out['version'] = CONFIG_VERSION;
    out['mappings'] = config['mappings'].map((m) => {
        const options = ['sticky', 'tap', 'hold', 'double_tap'].filter((o) => m[o]);
        const comment = usage_to_name(m['source_usage']) + ' -> ' + usage_to_name(m['target_usage']) +
            ' (layer' + (m['layers'].length != 1 ? 's' : '') + ' ' + layers_text(m['layers']) + ')' +
            options.map((o) => ', ' + o.replace('_', ' ')).join('');
        return Object.assign({ '_comment': comment }, structuredClone(m));
    });
    const macros = structuredClone(config['macros']);
    while (macros.length > 0 && macros.at(-1).length == 0) {
        macros.pop();
    }
    out['macros'] = macros;
    return out;
}

function download_json() {
    clear_error();
    let element = document.createElement('a');
    element.setAttribute('href', 'data:application/json,' + encodeURIComponent(JSON.stringify(config_for_export(), null, 4)));
    element.setAttribute('download', 'speed-editor-remapper-config.json');

    element.style.display = 'none';
    document.body.appendChild(element);

    element.click();

    document.body.removeChild(element);
}

function upload_json() {
    clear_error();
    document.getElementById("file_input").click();
}

function file_uploaded() {
    const reader = new FileReader();
    reader.onload = function (e) {
        try {
            config = normalize_config(JSON.parse(e.target.result));
            set_ui_state();
            switch_to_mappings_tab();
        } catch (e) {
            display_error(e);
        }
    };

    const file = document.getElementById("file_input").files[0];
    if (file !== undefined) {
        reader.readAsText(file);
    }

    document.getElementById("file_input").value = '';
}

async function send_feature_command(command, fields = [], version = CONFIG_VERSION) {
    let buffer = new ArrayBuffer(CONFIG_SIZE);
    let dataview = new DataView(buffer);
    dataview.setUint8(0, version);
    dataview.setUint8(1, command);
    let pos = 2;
    for (const [type, value] of fields) {
        switch (type) {
            case UINT8:
                dataview.setUint8(pos, value);
                pos += 1;
                break;
            case UINT16:
                dataview.setUint16(pos, value, true);
                pos += 2;
                break;
            case UINT32:
                dataview.setUint32(pos, value, true);
                pos += 4;
                break;
            case INT32:
                dataview.setInt32(pos, value, true);
                pos += 4;
                break;
        }
    }
    add_crc(dataview);

    await device.sendFeatureReport(REPORT_ID_CONFIG, buffer);
}

async function read_config_feature(fields = []) {
    // A read that fails (STALL, USB hiccup) is retried a few times.
    // PERSIST_CONFIG in progress is not a failure: it answers 0.
    let attempts_left = 10;
    let delay = 2;
    let data;
    while (true) {
        let data_with_report_id = null;
        try {
            data_with_report_id = await device.receiveFeatureReport(REPORT_ID_CONFIG);
        } catch (e) {
            data_with_report_id = null;
        }
        if (data_with_report_id !== null) {
            data = new DataView(data_with_report_id.buffer, 1);
            if (data.byteLength > 0) {
                break;
            }
        }
        if ((--attempts_left) > 0) {
            await (new Promise(resolve => setTimeout(resolve, delay)));
            delay *= 2;
            continue;
        }
        throw new Error('Error in read_config_feature (given up retrying).');
    }
    check_crc(data);
    check_not_invalid(data);
    let ret = [];
    let pos = 0;
    for (const type of fields) {
        switch (type) {
            case UINT8:
                ret.push(data.getUint8(pos));
                pos += 1;
                break;
            case UINT16:
                ret.push(data.getUint16(pos, true));
                pos += 2;
                break;
            case UINT32:
                ret.push(data.getUint32(pos, true));
                pos += 4;
                break;
            case INT32:
                ret.push(data.getInt32(pos, true));
                pos += 4;
                break;
        }
    }
    return ret;
}

function clear_error() {
    document.getElementById("error").classList.add("d-none");
}

function display_error(message) {
    document.getElementById("error").innerText = message;
    document.getElementById("error").classList.remove("d-none");
}

function check_crc(data) {
    if (data.getUint32(CONFIG_SIZE - 4, true) != crc32(data, CONFIG_SIZE - 4)) {
        throw new Error('CRC error.');
    }
}

function add_crc(data) {
    data.setUint32(CONFIG_SIZE - 4, crc32(data, CONFIG_SIZE - 4), true);
}

// INVALID_COMMAND answer: 28 bytes of 0xFF.
function check_not_invalid(data) {
    for (let i = 0; i < CONFIG_SIZE - 4; i++) {
        if (data.getUint8(i) != 0xFF) {
            return;
        }
    }
    throw new Error('The device answered INVALID_COMMAND.');
}

function check_received_version(config_version) {
    if (config_version != CONFIG_VERSION) {
        throw new Error("Incompatible version (device: " + config_version + ", this tool: " + CONFIG_VERSION + ").");
    }
}

async function check_device_version() {
    try {
        await send_feature_command(GET_CONFIG);
        const [received_version] = await read_config_feature([UINT8]);
        if (received_version == CONFIG_VERSION) {
            return true;
        }
        display_error("Incompatible version (device: " + received_version + ", this tool: " + CONFIG_VERSION + "). Use the configuration tool from the same firmware version.");
    } catch (e) {
        display_error("The device didn't answer GET_CONFIG (" + e + "). Is it a Speed Editor remapper with a matching firmware?");
    }
    return false;
}

function clear_children(element) {
    while (element.firstChild) {
        element.removeChild(element.firstChild);
    }
}

// Reordering: drag a row by its handle. The
// order of config['mappings'] follows the rows, so it is what Save to
// device and the JSON export use. (The firmware doesn't depend on the
// order, except which keys are kept when more than 6 are pressed at
// once.)
let dragged_row = null;

function sync_mappings_order() {
    config['mappings'] = [...document.getElementById('mappings').children].map((row) => row.mapping);
}

function setup_mapping_reorder(mapping, row) {
    row.mapping = mapping;
    const handle = row.querySelector('.drag_handle');
    // Only the handle starts a drag (the buttons and inputs stay usable).
    handle.addEventListener('mousedown', () => { row.draggable = true; });
    handle.addEventListener('mouseup', () => { row.draggable = false; });
    row.addEventListener('dragstart', (e) => {
        dragged_row = row;
        row.classList.add('dragging');
        e.dataTransfer.effectAllowed = 'move';
        e.dataTransfer.setData('text/plain', '');
    });
    row.addEventListener('dragend', () => {
        row.classList.remove('dragging');
        row.draggable = false;
        dragged_row = null;
        sync_mappings_order();
    });
}

function mappings_dragover(e) {
    if (dragged_row === null) {
        return;
    }
    e.preventDefault();
    const container = document.getElementById('mappings');
    const target = e.target.closest('.mapping_container');
    if (target === null || target === dragged_row || target.parentNode !== container) {
        return;
    }
    const box = target.getBoundingClientRect();
    const after = e.clientY > box.top + box.height / 2;
    container.insertBefore(dragged_row, after ? target.nextElementSibling : target);
}

function delete_mapping(mapping, element) {
    return function () {
        config['mappings'] = config['mappings'].filter(x => x !== mapping);
        document.getElementById("mappings").removeChild(element);
    };
}

function sticky_onclick(mapping, element) {
    return function () {
        mapping['sticky'] = element.checked;
        set_forced_layers(mapping, element.closest(".mapping_container"));
    };
}

function tap_onclick(mapping, element) {
    return function () {
        mapping['tap'] = element.checked;
    };
}

function hold_onclick(mapping, element) {
    return function () {
        mapping['hold'] = element.checked;
    };
}

function double_tap_onclick(mapping, element) {
    return function () {
        mapping['double_tap'] = element.checked;
    };
}

// Is the scale of this mapping a speed (shown and editable)? Jog wheel
// inputs and mouse axis outputs.
const MOUSE_AXES = ['0x00010030', '0x00010031', '0x00010038', '0x000c0238'];

function scaling_matters(mapping) {
    return ((parseInt(mapping['source_usage'], 16) & 0xFFFF0000) >>> 0) == 0xFF030000 ||
        MOUSE_AXES.includes(mapping['target_usage']);
}

// Shows the Scale input of a row where it matters; elsewhere hides it
// and sets the scale to 1.
function update_scaling_cell(mapping, row) {
    const matters = scaling_matters(mapping);
    const input = row.querySelector('.scaling_input');
    input.classList.toggle('invisible', !matters);
    if (!matters) {
        mapping['scaling'] = DEFAULT_SCALING;
        input.value = 1;
    }
}

function scaling_onchange(mapping, element) {
    return function () {
        mapping['scaling'] = element.value === '' ? DEFAULT_SCALING : Math.round(parseFloat(element.value) * 1000);
    };
}

function layer_checkbox_onchange(mapping, element, layer) {
    return function () {
        if (element.checked) {
            if (!mapping['layers'].includes(layer)) {
                mapping['layers'].push(layer)
                mapping['layers'].sort();
            }
        } else {
            mapping['layers'] = mapping['layers'].filter((x) => x != layer);
        }
    };
}

function show_usage_modal(mapping_, source_or_target, element_) {
    return function () {
        // When set_mappings_ui_state() recreates the elements, it will update modal_return_element to
        // the correct element for the mapping we save in modal_return_mapping here.
        modal_return_mapping = mapping_;
        modal_return_element = element_;
        // XXX it would be better not to do this every time we show the modal
        const modal_element = document.getElementById(
            (source_or_target == 'source' ? 'source' : 'target') + '_usage_modal');
        const modal_ = source_or_target == 'source' ? source_modal : target_modal;
        modal_element.querySelectorAll('.usage_button').forEach((button) => {
            let clone = button.cloneNode(true);
            button.parentNode.replaceChild(clone, button); // to clear existing event listeners
            clone.addEventListener("click", function () {
                const mapping = modal_return_mapping;
                const element = (source_or_target == 'macro_item') ? modal_return_element :
                    modal_return_element.querySelector('.' + source_or_target + '_button');
                let usage = clone.getAttribute('data-hid-usage');
                // A keyboard key gets the modifiers ticked in the Keyboard tab.
                const mods = modifier_boxes_value(modal_element);
                if (mods && ((parseInt(usage, 16) & 0xFFFFFF00) >>> 0) == 0x00070000) {
                    usage = hex_usage(0, (parseInt(usage, 16) | (mods << 8)) >>> 0);
                }
                if (mapping !== null) {
                    mapping[source_or_target + '_usage'] = usage;
                }
                element.querySelector('.button_label').innerText =
                    source_or_target == "source" ? readable_usage_name(usage) : readable_target_usage_name(usage);

                element.title = usage;

                if (source_or_target == "target") {
                    set_forced_layers(mapping, element.closest(".mapping_container"));
                }
                if (mapping !== null && source_or_target != "macro_item") {
                    update_scaling_cell(mapping, element.closest(".mapping_container"));
                }

                if (source_or_target == "macro_item") {
                    element.setAttribute('data-hid-usage', usage);
                    set_macros_config_from_ui_state();
                }

                modal_.hide();
            });
        });
        const current_usage = (source_or_target == 'macro_item') ?
            (element_.getAttribute('data-hid-usage') || '0x00000000') : mapping_[source_or_target + '_usage'];
        update_macros_view(modal_element);
        set_modifier_boxes(modal_element, key_modifiers(current_usage));
        mark_usage_choices(modal_element, without_modifiers(current_usage), source_or_target == 'source' ? 'source' : 'target');
        show_usage_view(modal_element, default_usage_view(modal_element, without_modifiers(current_usage)));
        modal_.show();
    };
}

function add_empty_mapping(source_usage = '0x00000000') {
    let new_mapping = {
        'source_usage': source_usage,
        'target_usage': '0x00000000',
        'layers': [0],
        'sticky': false,
        'tap': false,
        'hold': false,
        'double_tap': false,
        'scaling': DEFAULT_SCALING,
    };
    config['mappings'].push(new_mapping);
    add_mapping(new_mapping);
}

function add_mapping_onclick() {
    add_empty_mapping();
}

// Order of the choices in the input / output dialogs. Keyboard keys
// are grouped (modifiers, letters, digits, F keys, editing and
// navigation, keypad, punctuation, the rest), then sorted by name. For
// the character keys the group follows the displayed name, which
// depends on the keyboard layout: in French, "M" (US ';' position) is a
// letter and "," (US 'M' position) punctuation;
// other sections by name. Names compare "naturally": F2 before F10,
// CAM2 before CAM10, Macro 9 before Macro 10.
const natural_collator = new Intl.Collator('en', { numeric: true, sensitivity: 'base' });

function keyboard_group(usage, name) {
    const u = parseInt(usage, 16);
    if (u == 0) {
        return -1;                                               // Nothing: first
    }
    if (((u & 0xFFFF0000) >>> 0) != 0x00070000) {
        return 9;
    }
    const id = u & 0xFFFF;
    if (id >= 0xE0 && id <= 0xE7) return 0;                      // modifiers
    if (id >= 0x1E && id <= 0x27) return 2;                      // 1..0
    if ((id >= 0x04 && id <= 0x38 && !(id >= 0x28 && id <= 0x2C)) || id == 0x64) {   // other character keys
        return /^[A-Z]$/i.test(name) ? 1 : 6;                    // letters / punctuation
    }
    if ((id >= 0x3A && id <= 0x45) || (id >= 0x68 && id <= 0x73)) return 3;   // F1..F24
    if ((id >= 0x28 && id <= 0x2C) || (id >= 0x49 && id <= 0x52) || id == 0x39 || (id >= 0x46 && id <= 0x48)) return 4;
    if ((id >= 0x53 && id <= 0x63) || id == 0x67) return 5;      // keypad
    return 7;
}

function compare_usage_choices(usage_a, name_a, usage_b, name_b) {
    const group = keyboard_group(usage_a, name_a);
    const group_b = keyboard_group(usage_b, name_b);
    if (group == 0 && group_b == 0) {
        // Modifiers in HID order: Left Control, Shift, Alt, GUI, then Right.
        return parseInt(usage_a, 16) - parseInt(usage_b, 16);
    }
    return (group - group_b) ||
        natural_collator.compare(name_a, name_b) ||
        (parseInt(usage_a, 16) - parseInt(usage_b, 16));
}

// Keyboard and Speed Editor drawn in the input / output dialogs
// (key_layouts.js). Their keys are usage buttons like the list's, with
// the 'visual_key' class; the search only filters the list.
// The size of a key unit follows the dialog's width (size_visual_views).
const KEYBOARD_UNIT = { min: 28, max: 44 };   // px
const SE_UNIT = { min: 56, max: 84 };

const hex_usage = (page, id) => '0x' + ((page | id) >>> 0).toString(16).padStart(8, '0');

function keycap_label(id, name) {
    if (id in KEYBOARD_LABELS) {
        return KEYBOARD_LABELS[id];
    }
    if (id == 0xE6) {
        return name == 'Right Alt' ? 'Alt' : name;          // AltGr in French
    }
    name = name.replace(/^Non-US /, '');
    const shift = (kbd_layouts[get_layout()]['shift'] || {})['0x' + id.toString(16).padStart(2, '0')];
    if (shift !== undefined) {
        return shift + '\n' + name;                         // Shift character above, as on the keycap
    }
    let m = name.match(/^(.+) \((.+)\)$/);                 // French "1 (&)": 1 above, & below
    if (m) {
        return m[1] + '\n' + m[2];
    }
    m = name.match(/^(\S+) (\S+)$/);                       // US "- _": _ above, - below
    if (m) {
        return m[2] + '\n' + m[1];
    }
    return name;
}

// Positions in key units, scaled by the board's --u (px per unit).
const units = (n, px = 0) => `calc(var(--u) * ${n} + ${px}px)`;

function place_key(board, element, x, y, w, h) {
    element.style.left = units(x, 2);
    element.style.top = units(y, 2);
    element.style.width = units(w, -4);
    element.style.height = units(h, -4);
    board.appendChild(element);
}

function visual_key(usage, label, title, known) {
    const element = document.createElement(known ? 'button' : 'span');
    element.className = 'visual_key' + (known ? ' usage_button' : '');
    if (known) {
        element.type = 'button';
        element.setAttribute('data-hid-usage', usage);
    }
    element.innerText = label;
    element.title = title;
    return element;
}

function setup_board(board, width, height, unit) {
    clear_children(board);
    board.setAttribute('data-units', width);
    board.setAttribute('data-min-unit', unit.min);
    board.setAttribute('data-max-unit', unit.max);
    board.style.width = units(width);
    board.style.height = units(height);
}

// Sets the key unit of a drawing so that it fills the width it has (the
// dialog is as wide as the window, up to 1140 px: see .usage_modal in
// index.html), within limits; below the minimum it scrolls sideways.
// Called whenever that width changes (shown, view switched, window
// resized).
function size_visual_board(container) {
    const width = container.clientWidth;
    const board = container.querySelector('.visual_board');
    if (width == 0 || board === null) {
        return;                                         // hidden
    }
    const unit = Math.floor(width / parseFloat(board.getAttribute('data-units')));
    board.style.setProperty('--u', Math.max(parseInt(board.getAttribute('data-min-unit')),
        Math.min(parseInt(board.getAttribute('data-max-unit')), unit)) + 'px');
}

const visual_resize_observer = new ResizeObserver((entries) =>
    entries.forEach((entry) => size_visual_board(entry.target)));

function setup_keyboard_view(modal_element) {
    const board = modal_element.querySelector('.visual_keyboard');
    if (board === null) {
        return;
    }
    const iso = get_layout() != 'us';
    const keys = iso ? KEYBOARD_ISO : KEYBOARD_ANSI;
    setup_board(board, KEYBOARD_WIDTH, KEYBOARD_HEIGHT, KEYBOARD_UNIT);
    for (const [id, x, y, w = 1, h = 1, shape] of keys) {
        const usage = hex_usage(0x00070000, id);
        const def = usages['target'][usage];
        const name = def ? def['name'] : usage;
        const element = visual_key(usage, keycap_label(id, name), name + ' (' + usage + ')', def !== undefined);
        if (shape == 'iso_enter') {
            const notch = units(0.25);
            element.style.clipPath = `polygon(0 0, 100% 0, 100% 100%, ${notch} 100%, ${notch} 50%, 0 50%)`;
            element.style.paddingLeft = notch;
        }
        place_key(board, element, x, y, w, h);
    }
}

function setup_speed_editor_view(modal_element, source_or_target, leds) {
    const board = modal_element.querySelector(leds ? '.visual_leds' : '.visual_se');
    if (board === null) {
        return;
    }
    setup_board(board, SPEED_EDITOR_WIDTH, SPEED_EDITOR_HEIGHT, SE_UNIT);
    for (const [code, x, y, w, h, label] of SPEED_EDITOR) {
        let usage = hex_usage(0xFF020000, code);
        let title = label;
        if (leds) {
            usage = (code in SPEED_EDITOR_LEDS) ? hex_usage(0xFF050000, SPEED_EDITOR_LEDS[code]) : null;
            title = (usage === null) ? label + ': no LED' : 'LED ' + label;
        }
        const known = usage !== null && usage in usages[source_or_target];
        place_key(board, visual_key(usage, label, known ? title + ' (' + usage + ')' : title, known), x, y, w, h);
    }
    const { x, y, d } = SPEED_EDITOR_WHEEL;
    if (!leds && JOG_WHEEL_USAGE in usages[source_or_target]) {
        // Input dialog: the wheel is "Jog wheel", with two curved buttons
        // along its edge for "Jog wheel +" (clockwise, left) and
        // "Jog wheel -" (counter-clockwise, right).
        const wheel = visual_key(JOG_WHEEL_USAGE, 'Jog wheel', 'Jog wheel (' + JOG_WHEEL_USAGE + ')', true);
        wheel.classList.add('round');
        place_key(board, wheel, x - d / 2, y - d / 2, d, d);
        for (const [usage, side] of [[JOG_CW_USAGE, -1], [JOG_CCW_USAGE, 1]]) {
            const known = usage in usages[source_or_target];
            const name = known ? usages[source_or_target][usage]['name'] : usage;
            const button = visual_key(usage, '', name + ' (' + usage + ')', known);
            button.setAttribute('aria-label', name);
            button.classList.add('jog_turn');
            draw_jog_turn(button, side);
            place_key(board, button, x - d / 2, y - d / 2, d, d);
        }
        return;
    }
    const wheel = document.createElement('div');
    wheel.className = 'visual_wheel';
    wheel.innerText = 'jog wheel';
    wheel.style.left = units(x - d / 2);
    wheel.style.top = units(y - d / 2);
    wheel.style.width = wheel.style.height = units(d);
    board.appendChild(wheel);
}

// Bean-shaped button: an arc along the edge of the wheel, drawn as a thick
// line with round ends, with an arrow that follows it. Seen from above,
// both turns go up on their side of the wheel: clockwise on the left,
// counter-clockwise on the right. The wheel is 100 x 100; side: -1 left,
// 1 right.
function draw_jog_turn(button, side) {
    const radius = 39;
    // Point of the wheel at this distance from its centre; angle in
    // degrees from the horizontal, positive downwards.
    const point = (angle, r = radius) => {
        const a = angle * Math.PI / 180;
        return (50 + side * r * Math.cos(a)).toFixed(2) + ' ' + (50 + r * Math.sin(a)).toFixed(2);
    };
    const arc = (from, to) => `M ${point(from)} A ${radius} ${radius} 0 0 ${side > 0 ? 1 : 0} ${point(to)}`;
    const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
    svg.setAttribute('viewBox', '0 0 100 100');
    svg.setAttribute('aria-hidden', 'true');
    for (const [name, d] of [
        ['edge', arc(-42, 42)],
        ['face', arc(-42, 42)],
        ['arrow', arc(-14, 25)],
        ['arrow_head', `M ${point(-12, radius - 5)} L ${point(-25)} L ${point(-12, radius + 5)} Z`],
    ]) {
        const path = document.createElementNS('http://www.w3.org/2000/svg', 'path');
        path.setAttribute('class', name);
        path.setAttribute('d', d);
        svg.appendChild(path);
    }
    button.appendChild(svg);
    button.style.setProperty('--dot-x', point(-42).split(' ')[0] + '%');   // "used" dot, at the upper end
}

const JOG_WHEEL_USAGE = '0xff030001';
const JOG_CW_USAGE = '0xff030002';
const JOG_CCW_USAGE = '0xff030003';

// Input dialog: "Base active", "Layer 1 active" .. "Layer 9 active" in a row.
// Output dialog: "Layer 1" .. "Layer 9".
function setup_layers_view(modal_element, source_or_target) {
    const board = modal_element.querySelector('.visual_layers');
    if (board === null) {
        return;
    }
    const [page, first] = (source_or_target == 'source') ? [0xFFF60000, 0] : [LAYERS_USAGE_PAGE, 1];
    setup_board(board, NLAYERS - first, 1, SE_UNIT);
    for (let i = first; i < NLAYERS; i++) {
        const usage = hex_usage(page, i);
        const def = usages[source_or_target][usage];
        const label = def ? def['name'] : usage;
        place_key(board, visual_key(usage, label, label + ' (' + usage + ')', def !== undefined), i - first, 0, 1, 1);
    }
}

// Output dialog: the 32 macros, 8 per row, each with a preview of its
// steps (update_macros_view()).
const MACROS_PER_ROW = 8;

function setup_macros_view(modal_element, source_or_target) {
    const board = modal_element.querySelector('.visual_macros');
    if (board === null) {
        return;
    }
    setup_board(board, MACROS_PER_ROW, Math.ceil(NMACROS / MACROS_PER_ROW) * 1.4, SE_UNIT);
    for (let i = 0; i < NMACROS; i++) {
        const usage = hex_usage(MACRO_USAGE_PAGE, i + 1);
        const def = usages[source_or_target][usage];
        const label = def ? def['name'] : usage;
        const key = visual_key(usage, '', label + ' (' + usage + ')', def !== undefined);
        const name = document.createElement('span');
        name.className = 'macro_key_name';
        name.innerText = label;
        const preview = document.createElement('span');
        preview.className = 'macro_key_preview';
        key.append(name, preview);
        key.setAttribute('data-macro', i);
        place_key(board, key, i % MACROS_PER_ROW, Math.floor(i / MACROS_PER_ROW) * 1.4, 1, 1.4);
    }
}

// The steps of macro i, as in the Macros tab ("LCtrl+C, LCtrl+V").
function macro_preview_text(i) {
    const macro = (config['macros'] || [])[i] || [];
    return macro.map((step) => step.length ?
        step.map((usage) => usage_to_name(usage)).join('+') : '\u2205').join(', ');
}

function update_macros_view(modal_element) {
    modal_element.querySelectorAll('.visual_macros .visual_key[data-macro]').forEach((key) => {
        const i = parseInt(key.getAttribute('data-macro'), 10);
        const text = macro_preview_text(i);
        const empty = ((config['macros'] || [])[i] || []).length == 0;
        key.querySelector('.macro_key_preview').innerText = empty ? 'empty' : text;
        key.classList.toggle('empty', empty);
        const name = key.querySelector('.macro_key_name').innerText;
        key.title = name + ' (' + key.getAttribute('data-hid-usage') + ')' + (empty ? ': empty' : ': ' + text);
    });
}

// A row of buttons per line, for the mouse and the media keys (output
// dialog).
const MOUSE_VIEW = [
    [0x00090001, 0x00090003, 0x00090002, 0x00090004, 0x00090005],
    [0x00010030, 0x00010031, 0x00010038, 0x000C0238],
];
const MEDIA_VIEW = [
    [0x000C00CD, 0x000C00B7, 0x000C00B6, 0x000C00B5, 0x000C00B4, 0x000C00B3],
    [0x000C00E2, 0x000C00EA, 0x000C00E9, 0x000C0070, 0x000C006F],
];

function setup_rows_view(modal_element, selector, source_or_target, rows) {
    const board = modal_element.querySelector(selector);
    if (board === null) {
        return;
    }
    setup_board(board, Math.max(...rows.map((row) => row.length)), rows.length, SE_UNIT);
    rows.forEach((row, y) => row.forEach((id, x) => {
        const usage = hex_usage(0, id);
        const def = usages[source_or_target][usage];
        const label = def ? def['name'] : usage;
        place_key(board, visual_key(usage, label, label + ' (' + usage + ')', def !== undefined), x, y, 1, 1);
    }));
}

function setup_visual_views(modal_element, source_or_target) {
    setup_modifier_boxes(modal_element);
    setup_rows_view(modal_element, '.visual_mouse', source_or_target, MOUSE_VIEW);
    setup_rows_view(modal_element, '.visual_media', source_or_target, MEDIA_VIEW);
    setup_layers_view(modal_element, source_or_target);
    setup_macros_view(modal_element, source_or_target);
    setup_keyboard_view(modal_element);
    setup_speed_editor_view(modal_element, source_or_target, false);
    setup_speed_editor_view(modal_element, source_or_target, true);
}

function show_usage_view(modal_element, view) {
    modal_element.querySelectorAll('.usage_view').forEach((element) =>
        element.classList.toggle('d-none', element.getAttribute('data-view') != view));
    modal_element.querySelectorAll('.usage_view_tabs .nav-link').forEach((element) =>
        element.classList.toggle('active', element.getAttribute('data-view') == view));
    modal_element.querySelectorAll('.visual_scroll').forEach(size_visual_board);
}

// The view a dialog opens on: the one where the current choice is drawn.
function default_usage_view(modal_element, usage) {
    const has = (view) => modal_element.querySelector('.usage_view[data-view="' + view + '"]') !== null;
    const drawn = modal_element.querySelector('.visual_key[data-hid-usage="' + usage + '"]');
    if (drawn !== null) {
        return drawn.closest('.usage_view').getAttribute('data-view');
    }
    if (parseInt(usage, 16) == 0) {
        return has('keyboard') ? 'keyboard' : 'se';
    }
    return 'list';
}

// Highlights the current choice and marks the choices other mappings
// already use (as input in the input dialog, as output in the output one).
function mark_usage_choices(modal_element, current_usage, role) {
    const used = {};
    for (const mapping of config['mappings']) {
        const usage = without_modifiers(mapping[role + '_usage']);
        used[usage] = (used[usage] || 0) + 1;
    }
    modal_element.querySelectorAll('.visual_key.usage_button').forEach((element) => {
        const usage = element.getAttribute('data-hid-usage');
        element.classList.toggle('selected', usage == current_usage);
        element.classList.toggle('used', usage in used);
        const title = element.title.replace(/ - used by \d+ mappings?$/, '');
        element.title = (usage in used) ?
            title + ' - used by ' + used[usage] + (used[usage] == 1 ? ' mapping' : ' mappings') : title;
    });
}

function setup_usages_modals() {
    setup_usage_modal('source');
    setup_usage_modal('target');
}

function setup_usage_modal(source_or_target) {
    const modal_element = document.getElementById(source_or_target + '_usage_modal');
    let usage_classes = {};
    for (const usage_class of ['keyboard', 'speededitor', 'jog', 'mouse', 'media', 'leds', 'other', 'extra']) {
        const element = modal_element.querySelector('.' + usage_class + '_usages');
        if (element !== null) {
            usage_classes[usage_class] = element;
            clear_children(element);
        }
    }
    let template = document.getElementById('usage_button_template');
    const known_usages = usages[source_or_target];
    const sorted_usages = Object.entries(known_usages).sort(
        ([usage_a, def_a], [usage_b, def_b]) => compare_usage_choices(usage_a, def_a['name'], usage_b, def_b['name']));
    for (const [usage, usage_def] of sorted_usages) {
        let clone = template.content.cloneNode(true).firstElementChild;
        clone.innerText = usage_def['name'];
        clone.title = usage;
        clone.setAttribute('data-hid-usage', usage);
        usage_classes[usage_def['class']].appendChild(clone);
    }

    // Usages the device reports that this tool doesn't know.
    for (const usage_ of [...extra_usages[source_or_target]].sort()) {
        if (!(usage_ in known_usages)) {
            let clone = template.content.cloneNode(true).firstElementChild;
            clone.innerText = usage_;
            clone.title = usage_;
            clone.setAttribute('data-hid-usage', usage_);
            usage_classes['extra'].appendChild(clone);
        }
    }

    setup_visual_views(modal_element, source_or_target);

    const search_box = modal_element.querySelector('.usage_search_box');
    if (!search_box.hasAttribute('data-listeners')) {
        search_box.setAttribute('data-listeners', '1');
        modal_element.querySelectorAll('.usage_view_tabs .nav-link').forEach((tab) =>
            tab.addEventListener('click', () => show_usage_view(modal_element, tab.getAttribute('data-view'))));
        modal_element.querySelectorAll('.visual_scroll').forEach((element) => visual_resize_observer.observe(element));
        modal_element.querySelectorAll('.show_list_view').forEach((link) =>
            link.addEventListener('click', (e) => { e.preventDefault(); show_usage_view(modal_element, 'list'); }));
        search_box.addEventListener("input", usage_search_onchange(search_box));
        search_box.addEventListener("keydown", (e) => {
            if (e.key == 'Enter') {
                modal_element.querySelectorAll('.usage_button:not(.visual_key)').forEach((usage_button) => {
                    if (usage_button.hasAttribute('data-preferred-result')) {
                        usage_button.click();
                    }
                });
            }
        });
        modal_element.addEventListener('show.bs.modal', () => {
            search_box.value = "";
            usage_search_onchange(search_box)();
        });
        modal_element.addEventListener('shown.bs.modal', () => {
            search_box.focus();
        });
    }
}

// Layer checkboxes of a passthrough setting: <prefix>_container holds
// <prefix>_checkbox0..9, which set config[field].
function setup_unmapped_passthrough(prefix, field) {
    const container = document.getElementById(prefix + '_container');
    for (let i = 0; i < NLAYERS; i++) {
        const div = document.createElement('div');
        div.className = 'form-check form-check-inline';
        const input = document.createElement('input');
        input.type = 'checkbox';
        input.id = prefix + '_checkbox' + i;
        input.className = 'form-check-input';
        input.addEventListener("change", unmapped_passthrough_onchange(prefix, field));
        const label = document.createElement('label');
        label.htmlFor = input.id;
        label.className = 'form-check-label';
        label.innerText = (i == 0) ? 'Base' : i;
        div.appendChild(input);
        div.appendChild(label);
        container.appendChild(div);
    }
}

function setup_macros() {
    const macros_container = document.getElementById('macros_container');
    let template = document.getElementById('macro_template');
    for (let i = 0; i < NMACROS; i++) {
        let clone = template.content.cloneNode(true).firstElementChild;
        clone.id = 'macro_' + i;
        clone.querySelector('.accordion-button').setAttribute('data-bs-target', '#collapse_' + i);
        clone.querySelector('.accordion-button').querySelector('.macro_name').innerText = 'Macro ' + (i + 1);
        clone.querySelector('.accordion-collapse').id = 'collapse_' + i;
        clone.querySelector('.add_macro_entry').addEventListener("click", () => {
            const entry_element = add_macro_entry(clone);
            add_macro_item(entry_element);
            set_macros_config_from_ui_state();
        });
        macros_container.appendChild(clone);
    }
}

function add_macro_entry(element) {
    const template = document.getElementById('macro_entry_template');
    const clone = template.content.cloneNode(true).firstElementChild;
    clone.querySelector('.add_macro_item').addEventListener("click", () => {
        add_macro_item(clone);
        set_macros_config_from_ui_state();
    });
    element.querySelector('.macro_entries').appendChild(clone);
    return clone;
}

function add_macro_item(element) {
    const template = document.getElementById('macro_item_template');
    const clone = template.content.cloneNode(true).firstElementChild;
    const button = clone.querySelector('.macro_item_usage');
    button.addEventListener("click", show_usage_modal(null, 'macro_item', button));
    clone.querySelector('.delete_macro_item').addEventListener("click", () => {
        delete_macro_item(clone);
        set_macros_config_from_ui_state();
    });
    element.insertBefore(clone, element.querySelector(".add_item_container"));
    return clone;
}

function delete_macro_item(element) {
    const parent = element.parentNode;
    parent.removeChild(element);
    if (parent.querySelectorAll('.macro_item').length == 0) {
        const macro_entry = parent.closest('.macro_entry');
        macro_entry.parentNode.removeChild(macro_entry);
    }
}

function set_macros_config_from_ui_state() {
    config['macros'] = [];
    for (let i = 0; i < NMACROS; i++) {
        let macro = [];
        const macro_element = document.querySelector('#macro_' + i);
        for (const entry_element of macro_element.querySelectorAll('.macro_entry')) {
            let entry = [];
            for (const item_element of entry_element.querySelectorAll('.macro_item_usage')) {
                const usage = item_element.getAttribute('data-hid-usage');
                if (usage != '0x00000000') {
                    entry.push(usage);
                }
            }
            macro.push(entry);
        }
        config['macros'].push(macro);
    }

    set_macro_previews();
}

function tap_hold_threshold_onchange() {
    let value = document.getElementById('tap_hold_threshold_input').value;
    if (value === '') {
        value = DEFAULT_TAP_HOLD_THRESHOLD;
    } else {
        value = Math.round(value * 1000);
    }
    config['tap_hold_threshold'] = value;
}

function double_tap_window_onchange() {
    let value = document.getElementById('double_tap_window_input').value;
    if (value === '') {
        value = DEFAULT_DOUBLE_TAP_WINDOW;
    } else {
        value = Math.round(value * 1000);
    }
    config['double_tap_window'] = value;
}

function unmapped_passthrough_onchange(prefix, field) {
    return function () {
        config[field] = [];
        for (let i = 0; i < NLAYERS; i++) {
            if (document.getElementById(prefix + '_checkbox' + i).checked) {
                config[field].push(i);
            }
        }
    };
}

function macro_entry_duration_onchange() {
    let value = parseInt(document.getElementById("macro_entry_duration_input").value, 10);
    if (isNaN(value)) {
        value = DEFAULT_MACRO_ENTRY_DURATION;
    }
    if (value < 1) {
        value = 1;
    }
    if (value > 256) {
        value = 256;
    }
    config['macro_entry_duration'] = value;
}

function exclusive_sticky_layers_onchange() {
    config['exclusive_sticky_layers'] = document.getElementById("exclusive_sticky_layers_checkbox").checked;
}

function cam_led_blink_onchange() {
    config['cam_led_blink'] = document.getElementById("cam_led_blink_checkbox").checked;
}

function load_example(n) {
    clear_error();
    try {
        config = normalize_config(structuredClone(examples[n]['config']));
        set_ui_state();
        switch_to_mappings_tab();
    } catch (e) {
        display_error(e);
    }
}

function setup_examples() {
    const element = document.getElementById("examples");
    const template = document.getElementById("example_template");
    for (let i = 0; i < examples.length; i++) {
        const clone = template.content.cloneNode(true).firstElementChild;
        const link = clone.querySelector('a');
        link.innerText = examples[i]['description'];
        link.addEventListener("click", () => load_example(i));
        element.appendChild(clone);
    }
}

function hid_on_disconnect(event) {
    if (event.device === device) {
        device = null;
        device_buttons_set_disabled_state(true);
    }
}

function device_buttons_set_disabled_state(state) {
    document.getElementById("load_from_device").disabled = state;
    document.getElementById("save_to_device").disabled = state;
}

function mask_to_layer_list(layer_mask) {
    let layers = [];
    for (let i = 0; i < NLAYERS; i++) {
        if ((layer_mask & (1 << i)) != 0) {
            layers.push(i);
        }
    }
    return layers;
}

// 0 or "base" = the base layer, 1..9 = layers 1..9.
function layer_numbers(layers) {
    const out = layers.map((l) => {
        const n = (typeof l === 'string' && l.trim().toLowerCase() == 'base') ? 0 : Number(l);
        if (!Number.isInteger(n) || n < 0 || n >= NLAYERS) {
            throw new Error('Invalid layer ' + JSON.stringify(l) + ' (0 or "base", or 1..9).');
        }
        return n;
    });
    return [...new Set(out)].sort((a, b) => a - b);
}

function layer_label(layer) {
    return (layer == 0) ? 'B' : String(layer);
}

function layers_text(layers) {
    return layers.map((l) => (l == 0) ? 'base' : String(l)).join(',') || 'none';
}

function layer_list_to_mask(layers) {
    let layer_mask = 0;

    for (const layer of layers) {
        layer_mask |= (1 << layer);
    }

    return layer_mask;
}

function readable_usage_name(usage) {
    if (usage in usages['source']) {
        return usages['source'][usage]['name'];
    }
    if (usage == '0x00000000') {
        return 'Nothing';
    }
    return usage;
}

function readable_target_usage_name(usage) {
    return (usage in usages['target']) ? usages['target'][usage]['name'] : usage_to_name(usage);
}

// Keyboard target with modifiers 0x0007_MMkk (see usages.js): the
// modifiers, and the plain key.
function key_modifiers(usage) {
    const u = parseInt(usage, 16) >>> 0;
    return (((u & 0xFFFF0000) >>> 0) == 0x00070000) ? (u >> 8) & 0xFF : 0;
}

function without_modifiers(usage) {
    return key_modifiers(usage) ? hex_usage(0, (parseInt(usage, 16) & ~0xFF00) >>> 0) : usage;
}

// Modifier boxes of the output dialog's Keyboard tab: bit of MM.
const MODIFIER_BOXES = [['Ctrl', 0], ['Shift', 1], ['Alt', 2], ['AltGr', 6], ['Win', 3]];

function setup_modifier_boxes(modal_element) {
    const container = modal_element.querySelector('.kbd_modifiers');
    if (container === null || container.childElementCount) {
        return;
    }
    for (const [name, bit] of MODIFIER_BOXES) {
        const div = document.createElement('div');
        div.className = 'form-check form-check-inline';
        const input = document.createElement('input');
        input.type = 'checkbox';
        input.className = 'form-check-input kbd_modifier';
        input.id = 'kbd_modifier_' + bit;
        input.setAttribute('data-bit', bit);
        const label = document.createElement('label');
        label.className = 'form-check-label';
        label.htmlFor = input.id;
        label.innerText = name;
        div.append(input, label);
        container.appendChild(div);
    }
}

function modifier_boxes_value(modal_element) {
    let mods = 0;
    modal_element.querySelectorAll('.kbd_modifier').forEach((box) => {
        if (box.checked) mods |= 1 << parseInt(box.getAttribute('data-bit'), 10);
    });
    return mods;
}

function set_modifier_boxes(modal_element, mods) {
    modal_element.querySelectorAll('.kbd_modifier').forEach((box) => {
        box.checked = !!(mods & (1 << parseInt(box.getAttribute('data-bit'), 10)));
    });
}

// As in hid-remapper: a non-sticky layer mapping is always present on the
// layer it activates, a sticky one never.
function set_forced_layers(mapping, mapping_container) {
    for (let i = 0; i < NLAYERS; i++) {
        mapping_container.querySelector(".layer_checkbox" + i).disabled = false;
    }
    const usage_int = parseInt(mapping['target_usage'], 16);
    if (((usage_int & 0xFFFF0000) >>> 0) == LAYERS_USAGE_PAGE) {
        const layer = usage_int & 0xFFFF;
        if (layer < 1 || layer >= NLAYERS) {
            return;
        }
        const layer_checkbox = mapping_container.querySelector(".layer_checkbox" + layer);
        if (mapping['sticky']) {
            mapping['layers'] = mapping['layers'].filter((x) => x != layer);
            layer_checkbox.checked = false;
        } else {
            if (!mapping['layers'].includes(layer)) {
                mapping['layers'].push(layer)
                mapping['layers'].sort();
            }
            layer_checkbox.checked = true;
        }
        layer_checkbox.disabled = true;
    }
}

function switch_to_mappings_tab() {
    bootstrap.Tab.getOrCreateInstance(document.getElementById("nav-mappings-tab")).show();
}

function comparison_function(fields) {
    return (a, b) => {
        for (const field of fields) {
            if (a[field] < b[field]) {
                return -1;
            }
            if (a[field] > b[field]) {
                return 1;
            }
        }
        return 0;
    };
}

function sort_by(fields) {
    return (e) => {
        e.preventDefault();
        config['mappings'].sort(comparison_function(fields));
        set_mappings_ui_state();
    };
}

function usage_search_onchange(element) {
    return () => {
        const query = element.value.toLowerCase().replaceAll(" ", "");
        const modal_element = element.closest('.modal');
        let exact_match = null;
        let last_match = null;
        let hits = 0;
        if (query != '') {
            show_usage_view(modal_element, 'list');
        }
        modal_element.querySelectorAll('.usage_button:not(.visual_key)').forEach((usage_button) => {
            const label = usage_button.innerText.toLowerCase().replaceAll(" ", "");
            usage_button.classList.toggle('d-none', !label.includes(query));
            usage_button.removeAttribute('data-preferred-result');
            if (label.includes(query)) {
                hits++;
                last_match = usage_button;
            }
            if (label == query) {
                exact_match = usage_button;
            }
        });
        let have_preferred_result = false;
        if (exact_match) {
            exact_match.setAttribute('data-preferred-result', "1");
            have_preferred_result = true;
        } else {
            if (hits == 1) {
                last_match.setAttribute('data-preferred-result', "1");
                have_preferred_result = true;
            }
        }
        element.closest('div').querySelector('.have_preferred_result_checkmark').classList.toggle('d-none', !have_preferred_result);
    }
}
