// Speed Editor LEDs: Resolve's state with the remapper's overlay,
// see led_overlay.h.

#include <Arduino.h>
#include <string.h>
#include "led_overlay.h"
#include "remap_config.h"
#include "debug.h"

// Bit of each CAMn LED in report 2 (bmd.py by Sylvain Munaut, SpeedEditorLed).
static const uint8_t CAM_LED_BIT[9] = { 14, 15, 16, 10, 11, 12, 6, 7, 8 };

// Written by the USB task (led_set_resolve()), read by the loop task.
static volatile uint32_t resolve_leds = 0;
static volatile uint8_t  resolve_jog_leds = 0;
static volatile bool     resolve_leds_dirty = false;
static volatile bool     resolve_jog_leds_dirty = false;

// Loop task only.
static uint32_t overlay_mask = 0;
static uint32_t overlay_value = 0;
static uint8_t  overlay_jog_mask = 0;
static uint8_t  overlay_jog_value = 0;
static uint16_t layer_mask = 1;
static uint16_t prev_layer_mask = 1;

static uint32_t blink_bit = 0;          // CAMn LED blinking, 0 = none
static uint32_t blink_start = 0;

// What the Speed Editor shows (as far as we know: off at connection).
static uint32_t sent_leds = 0;
static uint8_t  sent_jog_leds = 0;
static uint32_t last_write_ms = 0;
static bool     written_once = false;

// Last state traced, without the blinking.
static uint32_t traced_leds = 0;
static uint8_t  traced_jog_leds = 0;

void led_init(void)
{
  taskENTER_CRITICAL();
  resolve_leds = 0;
  resolve_jog_leds = 0;
  resolve_leds_dirty = false;
  resolve_jog_leds_dirty = false;
  taskEXIT_CRITICAL();
  led_clear_overlay();
  layer_mask = prev_layer_mask = 1;
  blink_bit = 0;
  sent_leds = 0;
  sent_jog_leds = 0;
  traced_leds = 0;
  traced_jog_leds = 0;
  written_once = false;
}

bool led_set_resolve(uint8_t report_id, const uint8_t* data, uint16_t len)
{
  // The host may pad an output report to its longest one (Windows does):
  // only the first bytes count.
  if(report_id == SE_LED_REPORT_ID && len >= sizeof(uint32_t))
  {
    uint32_t v;
    memcpy(&v, data, sizeof(v));
    taskENTER_CRITICAL();
    resolve_leds = v;
    resolve_leds_dirty = true;     // sent even when unchanged, as before
    taskEXIT_CRITICAL();
    return true;
  }
  if(report_id == SE_JOG_LED_REPORT_ID && len >= sizeof(uint8_t))
  {
    taskENTER_CRITICAL();
    resolve_jog_leds = data[0];
    resolve_jog_leds_dirty = true;
    taskEXIT_CRITICAL();
    return true;
  }
  return false;
}

void led_set_overlay(uint32_t mask, uint32_t value,
                     uint8_t jog_mask, uint8_t jog_value,
                     uint16_t layers)
{
  overlay_mask = mask;
  overlay_value = value & mask;
  overlay_jog_mask = jog_mask;
  overlay_jog_value = jog_value & jog_mask;
  layer_mask = layers;
}

void led_clear_overlay(void)
{
  overlay_mask = overlay_value = 0;
  overlay_jog_mask = overlay_jog_value = 0;
}

static void update_blink(uint32_t now)
{
  // Layers 1..9 that have just become active (not the base layer).
  uint16_t started = layer_mask & ~prev_layer_mask & (CONFIG_ALL_LAYERS & ~1u);
  prev_layer_mask = layer_mask;
  if(started)
  {
    config_settings_t s;
    config_get_settings(&s);
    if(s.flags & CONFIG_FLAG_CAM_LED_BLINK)
    {
      uint8_t n = 1;
      while(!(started & (1 << n))) n++;     // lowest new layer
      blink_bit = 1ul << CAM_LED_BIT[n-1];
      blink_start = now;
    }
  }
  if(blink_bit && (now - blink_start) >= LED_BLINK_DURATION_MS) blink_bit = 0;
}

void led_task(uint32_t now, led_write_fn write)
{
  update_blink(now);

  taskENTER_CRITICAL();
  uint32_t resolve = resolve_leds;
  uint8_t  resolve_jog = resolve_jog_leds;
  bool     dirty = resolve_leds_dirty;
  bool     jog_dirty = resolve_jog_leds_dirty;
  taskEXIT_CRITICAL();

  uint32_t leds = (resolve & ~overlay_mask) | overlay_value;
  uint8_t  jog_leds = (resolve_jog & ~overlay_jog_mask) | overlay_jog_value;

  const uint32_t steady_leds = leds;     // without the blinking, for the traces

  // Blink: inverted during the even half-periods, so it is seen
  // whether the LED is normally on or off, and ends as it should be.
  if(blink_bit && (((now - blink_start) / LED_BLINK_HALF_PERIOD_MS) & 1) == 0)
  {
    leds ^= blink_bit;
  }

  if(written_once && (now - last_write_ms) < LED_MIN_WRITE_INTERVAL_MS) return;

  if(leds != sent_leds || dirty)
  {
    taskENTER_CRITICAL();
    if(resolve_leds == resolve) resolve_leds_dirty = false;   // else: newer one
    taskEXIT_CRITICAL();
    if(write(SE_LED_REPORT_ID, (const uint8_t*) &leds, sizeof(leds)))
    {
      sent_leds = leds;
      // DEBUG: real changes only. TRACE: also the blinking and the same
      // state written again.
      bool changed = steady_leds != traced_leds;
      traced_leds = steady_leds;
      if(changed)
      {
        DBG_DEBUG(APP_LED, "0x%05lX (Resolve 0x%05lX, overlay 0x%05lX/0x%05lX)\n",
                   (unsigned long) steady_leds, (unsigned long) resolve,
                   (unsigned long) overlay_value, (unsigned long) overlay_mask);
      }
      if(!changed || leds != steady_leds)
      {
        DBG_TRACE(APP_LED, "write 0x%05lX%s\n", (unsigned long) leds, leds != steady_leds ? " (blink)" : "");
      }
    }
    else if(dirty)
    {
      resolve_leds_dirty = true;   // retried at the next write slot
    }
    last_write_ms = now;
    written_once = true;
    return;      // one write per slot
  }

  if(jog_leds != sent_jog_leds || jog_dirty)
  {
    taskENTER_CRITICAL();
    if(resolve_jog_leds == resolve_jog) resolve_jog_leds_dirty = false;
    taskEXIT_CRITICAL();
    if(write(SE_JOG_LED_REPORT_ID, &jog_leds, sizeof(jog_leds)))
    {
      sent_jog_leds = jog_leds;
      if(jog_leds != traced_jog_leds) DBG_DEBUG(APP_LED, "jog 0x%02X\n", jog_leds);
      else                            DBG_TRACE(APP_LED, "write jog 0x%02X\n", jog_leds);
      traced_jog_leds = jog_leds;
    }
    else if(jog_dirty)
    {
      resolve_jog_leds_dirty = true;
    }
    last_write_ms = now;
    written_once = true;
  }
}
