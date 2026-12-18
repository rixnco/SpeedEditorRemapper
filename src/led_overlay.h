#ifndef __LED_OVERLAY_H__
#define __LED_OVERLAY_H__

//--------------------------------------------------------
// Speed Editor LEDs: Resolve's state with the remapper's overlay.
//
// Resolve sets the LEDs with output report 2 (uint32_t, one bit per
// LED, see SE_LED_* below) and report 4 (uint8_t, JOG/SHTL/SCRL). A
// copy of both is kept, and the Speed Editor (over BLE) gets
//
//     (resolve & ~overlay_mask) | overlay_value
//
// whenever either changes. The overlay comes from the mappings whose
// target is an LED (0xFF05_00bb = bit bb of report 2, 0xFF05_0100..0102
// = bits 0..2 of report 4): on the layers where such a mapping applies,
// the LED shows its source (a key, or "layer n active") instead of
// Resolve's state.
//
// With CONFIG_FLAG_CAM_LED_BLINK, the CAMn LED blinks for about a
// second when layer n (1..9) becomes active, then shows its normal
// state again.
//
// BLE writes are done from the loop task (led_task()), at most one per
// LED_MIN_WRITE_INTERVAL_MS, and coalesced: only the latest state is
// sent.
//--------------------------------------------------------

#include <stdint.h>

#define SE_LED_REPORT_ID        2    // output, uint32_t little-endian
#define SE_JOG_LED_REPORT_ID    4    // output, uint8_t

#define LED_MIN_WRITE_INTERVAL_MS   20
#define LED_BLINK_DURATION_MS       1000
#define LED_BLINK_HALF_PERIOD_MS    125

// Writes an output report to the Speed Editor. Returns true on success.
typedef bool (*led_write_fn)(uint8_t report_id, const uint8_t* data, uint16_t len);

void led_init(void);

// Output report from Resolve (USB task). Returns true when it is an LED
// report, kept here and sent by led_task(); false otherwise (forward it
// as before).
bool led_set_resolve(uint8_t report_id, const uint8_t* data, uint16_t len);

// Overlay computed by the mapping engine (loop task).
void led_set_overlay(uint32_t mask, uint32_t value,
                     uint8_t jog_mask, uint8_t jog_value,
                     uint16_t layer_mask);

// Sends what changed (loop task). now: millis().
void led_task(uint32_t now, led_write_fn write);

// Forget the overlay (e.g. the engine stops running).
void led_clear_overlay(void);

#endif
