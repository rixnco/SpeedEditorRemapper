// Lists of the usages understood by the remapper, run-length encoded
// as hid-remapper's GET_OUR_USAGES / GET_THEIR_USAGES expect.
//
// rle_add() follows rlencode() of hid-remapper's remapper.cc,
// Copyright (c) 2023 Jacek Fedorynski, MIT License (full notice in
// remap_config.h).

#include <string.h>
#include "remap_usages.h"
#include "remap_config.h"     // CONFIG_NLAYERS
#include "sed_key.h"

// Every key code of sed_key.h, in increasing order.
static const uint8_t SE_KEY_CODES[] = {
    KEY_SE_SMART_INSRT, KEY_SE_APPND, KEY_SE_RIPL_OWR, KEY_SE_CLOSE_UP,
    KEY_SE_PLACE_ON_TOP, KEY_SE_SRC_OWR, KEY_SE_IN, KEY_SE_OUT,
    KEY_SE_TRIM_IN, KEY_SE_TRIM_OUT, KEY_SE_ROLL, KEY_SE_SLIP_SRC,
    KEY_SE_SLIP_DEST, KEY_SE_TRANS_DUR, KEY_SE_CUT, KEY_SE_DIS,
    KEY_SE_SMTH_CUT,                                            // 0x01..0x11
    KEY_SE_SOURCE, KEY_SE_TIMELINE, KEY_SE_SHTL, KEY_SE_JOG,
    KEY_SE_SCRL, KEY_SE_SYNC_BIN,                               // 0x1a..0x1f
    KEY_SE_TRANS,                                               // 0x22
    KEY_SE_VIDEO_ONLY, KEY_SE_AUDIO_ONLY,                       // 0x25..0x26
    KEY_SE_RIPL_DEL, KEY_SE_AUDIO_LEVEL, KEY_SE_FULL_VIEW,
    KEY_SE_SNAP, KEY_SE_SPLIT, KEY_SE_LIVE_OWR, KEY_SE_ESC,     // 0x2b..0x31
    KEY_SE_CAM1, KEY_SE_CAM2, KEY_SE_CAM3, KEY_SE_CAM4,
    KEY_SE_CAM5, KEY_SE_CAM6, KEY_SE_CAM7, KEY_SE_CAM8,
    KEY_SE_CAM9, KEY_SE_STOP_PLAY,                              // 0x33..0x3c
};
#define SE_KEY_CODE_COUNT (sizeof(SE_KEY_CODES)/sizeof(SE_KEY_CODES[0]))

#define MAX_RLE 24

typedef struct {
    usage_rle_t items[MAX_RLE];
    uint16_t    count;
} rle_list_t;

static rle_list_t our_usages;
static rle_list_t their_usages;

// Adds the range [first, first+count-1]. Ranges must come in
// increasing order; overlapping or adjacent ranges are merged.
static void rle_add(rle_list_t* list, uint32_t first, uint32_t count)
{
    if(count == 0) return;
    if(list->count > 0)
    {
        usage_rle_t* last = &list->items[list->count-1];
        if(first <= last->usage + last->count)
        {
            uint32_t end = first + count;
            if(end > last->usage + last->count) last->count = end - last->usage;
            return;
        }
    }
    if(list->count >= MAX_RLE) return;
    list->items[list->count].usage = first;
    list->items[list->count].count = count;
    list->count++;
}

static void rle_add_se_keys(rle_list_t* list)
{
    for(uint8_t t=0; t<SE_KEY_CODE_COUNT; ++t)
    {
        rle_add(list, USAGE_PAGE_SE_KEY | SE_KEY_CODES[t], 1);
    }
}

void usages_init(void)
{
    memset(&our_usages, 0, sizeof(our_usages));
    memset(&their_usages, 0, sizeof(their_usages));

    // Inputs: Speed Editor keys, "layer n active".
    rle_add_se_keys(&their_usages);
    rle_add(&their_usages, USAGE_PAGE_LAYER_STATE | 0, CONFIG_NLAYERS);

    // Outputs, in increasing order.
    rle_add(&our_usages, USAGE_PAGE_KEYBOARD | 0x04, 0x65 - 0x04 + 1);
    rle_add(&our_usages, USAGE_PAGE_KEYBOARD | 0xE0, 8);
    rle_add_se_keys(&our_usages);
    rle_add(&our_usages, USAGE_PAGE_SE_LED | 0x0000, SE_LED_REPORT2_BITS);
    rle_add(&our_usages, USAGE_PAGE_SE_LED | 0x0100, SE_LED_JOG_COUNT);
    rle_add(&our_usages, USAGE_PAGE_LAYER | 1, CONFIG_NLAYERS - 1);
    rle_add(&our_usages, USAGE_PAGE_MACRO | 1, CONFIG_NMACROS);
}

uint16_t usages_our_count(void)          { return our_usages.count; }
const usage_rle_t* usages_our(void)      { return our_usages.items; }
uint16_t usages_their_count(void)        { return their_usages.count; }
const usage_rle_t* usages_their(void)    { return their_usages.items; }

uint8_t se_key_code_count(void)          { return SE_KEY_CODE_COUNT; }
const uint8_t* se_key_codes(void)        { return SE_KEY_CODES; }
