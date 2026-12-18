#ifndef __REMAP_ENGINE_H__
#define __REMAP_ENGINE_H__

//--------------------------------------------------------
// Mapping engine: turns the Speed Editor keys into a keyboard
// report and the key report forwarded to Resolve, using the
// mappings of remap_config.
//
// Reduced port of hid-remapper's remapper.cc logic:
//   - a mapping applies when its layer_mask meets the active
//     layers;
//   - layer targets 0xFFF1_000n are momentary (the layer is active
//     while the key is held); with the sticky flag they toggle;
//   - layers: the base layer (bit 0 of the masks, active when no
//     other layer is) and layers 1..9;
//   - a key with no mapping on the active layers is sent to Resolve
//     if one of these layers is in unmapped_passthrough_layer_mask;
//   - sources 0xFFF6_000n ("layer n active") are evaluated
//     continuously;
//   - tap: the target is pressed briefly when the key is released
//     before tap_hold_threshold; hold: the target is active once the
//     key has been held for tap_hold_threshold. A key with a tap and a
//     hold mapping therefore produces only one of them;
//   - sticky: the mapping toggles on press (or on tap / on hold start)
//     and stays on whatever the active layers, until toggled again.
//     With CONFIG_FLAG_EXCLUSIVE_STICKY_LAYERS (ours), a sticky layer
//     mapping that turns on turns off the other sticky layer mappings:
//     one latched layer at a time (momentary layers still add to it).
//   - double tap (ours): on a key that has double tap mappings, a tap
//     (released before tap_hold_threshold) waits double_tap_window. If
//     the key is pressed again within it, its double tap mappings (those
//     that applied at the first press) are active while this second
//     press is held, sticky ones toggle and macros start; nothing else
//     happens on this press. Otherwise, at the end of the window, the
//     tap mappings fire. Plain and hold mappings of the first press work
//     as usual; keys without double tap mappings are not delayed.
// Difference with hid-remapper: what a key produces is decided when
// it is pressed and kept until it is released, so a layer change
// while the key is held neither releases nor changes its output
// (and a layer key does not need to be mapped on the layer it
// activates to keep it active).
//
// A tap is kept in the output until a report carrying it has been
// delivered (engine_delivered()), so it cannot be lost when the USB
// endpoint is busy.
//
//   - macros 0xFFF2_000n: queued on press (plain), on tap or when the
//     hold starts, then played step by step from the 1 ms tick, each
//     step for macro_entry_duration+1 delivered frames.
//   - LEDs 0xFF05_xxxx: led_mask holds the LEDs with a mapping that
//     applies on the active layers (or turned on by a sticky mapping),
//     led_value those of them that are on. See led_overlay.h.
//   - mouse buttons and consumer (media) keys work like keyboard keys.
//   - mouse axes (X, Y, wheel, AC Pan) are relative: while a mapping to
//     one is active it moves continuously, by scaling/1000 pixel per ms
//     for X / Y (as hid-remapper) and scaling/1000 wheel step per 50 ms
//     for the wheels; a tap moves once by scaling/1000, a macro step by
//     1. Fractions are kept from one report to the next.
//   - jog wheel (engine_jog()): its movement is counted in steps of
//     ENGINE_JOG_UNITS_PER_STEP jog units. Source 0xFF03_0001 (Jog) moves
//     a mouse axis by steps * scaling/1000; 0xFF03_0002 / 0003 (Jog + /
//     Jog -) only count the clockwise / counter-clockwise movement: to a
//     mouse axis they move it like Jog, to any other target they give
//     one brief press (press, then release) per step * scaling/1000
//     (macros: started once per press). Jog with another target than an
//     axis does nothing. When a jog mapping applies on the active layers,
//     the jog report is not sent to Resolve; otherwise it is if one of
//     these layers is in unmapped_jog_passthrough_layer_mask.
//--------------------------------------------------------

#include <stdint.h>
#include "remap_usages.h"

#define ENGINE_MAX_KEYS              6     // keys per report (SE and keyboard)
#define ENGINE_MAX_TARGETS_PER_KEY   8
#define ENGINE_MOUSE_AXES            4     // X, Y, wheel, pan
// Jog units per step. The absolute jog modes report about 8192 units
// per turn, so a step is about 1/32 of a turn.
#define ENGINE_JOG_UNITS_PER_STEP    256

typedef struct {
  uint8_t  kbd_mod;                    // keyboard modifiers (bit n = 0xE0+n)
  uint8_t  kbd_keys[ENGINE_MAX_KEYS];  // keyboard keys, 0 = none
  uint16_t se_keys[ENGINE_MAX_KEYS];   // Speed Editor keys sent to Resolve
  uint16_t layer_mask;                 // active layers (bit 0 = base)
  uint32_t led_mask;                   // LEDs of report 2 driven by mappings
  uint32_t led_value;                  // ... and on (subset of led_mask)
  uint8_t  jog_led_mask;               // same for the LEDs of report 4
  uint8_t  jog_led_value;
  uint8_t  mouse_buttons;              // bit n = button n+1
  int8_t   mouse_move[ENGINE_MOUSE_AXES];   // X, Y, wheel, pan to send
  uint16_t consumer[CONSUMER_MAX_KEYS];     // consumer usages, 0 = none
} engine_output_t;

void engine_init(void);

// New state of the Speed Editor keys (payload of input report 4:
// 6 little-endian 16-bit key codes, 0 = none).
void engine_set_keys(const uint16_t keys[ENGINE_MAX_KEYS]);

// Jog report (input report 3: mode, signed value). Relative modes (0,
// 2) give a movement, absolute ones (1, 3) a position whose change is
// the movement. Returns true when the report is to be sent to Resolve
// as is: no jog mapping applies on the active layers and one of them is
// in unmapped_jog_passthrough_layer_mask.
bool engine_jog(uint8_t mode, int32_t value);

// Evaluates the mappings and fills the outputs. Call after
// engine_set_keys() and every millisecond (timed features).
// now: millis().
void engine_run(uint32_t now, engine_output_t* out);

// Tells the engine whether the output of the last engine_run() reached
// the host: true when every report that changed was sent (or nothing
// changed), false when one is still waiting for a busy endpoint.
void engine_delivered(bool delivered);

// The movement of out->mouse_move has been sent: removes it from what
// is left to send. Not called while the mouse report waits, so the
// movement adds up meanwhile.
void engine_mouse_sent(const int8_t move[ENGINE_MOUSE_AXES]);

#endif
