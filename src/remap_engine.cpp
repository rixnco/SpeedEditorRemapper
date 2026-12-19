// Mapping engine, see remap_engine.h.
//
// The layer, passthrough, sticky and tap/hold logic follows
// hid-remapper's remapper.cc (process_mapping(),
// set_mapping_from_config()), Copyright (c) 2023 Jacek Fedorynski,
// MIT License (full notice in remap_config.h).

#include <string.h>
#include "remap_engine.h"
#include "remap_config.h"
#include "remap_usages.h"
#include "debug.h"

// Kind of a mapping, from its flags.
enum {
  KIND_PLAIN = 0,     // active while the key is held
  KIND_TAP   = 1,     // brief press when released before the threshold
  KIND_HOLD  = 2,     // active once held past the threshold
  KIND_DOUBLE = 3,    // active during the second press of a double tap
};

// A mapping latched by a key when it was pressed.
typedef struct {
  uint32_t target;
  uint16_t mapping;   // index in the snapshot (for sticky state)
  uint8_t  kind;
  bool     sticky;
} latched_t;

// What a held key produces, decided when it was pressed.
typedef struct {
  uint16_t  code;                 // SE key code
  uint32_t  pressed_at;           // ms
  bool      hold_started;         // held past the tap/hold threshold
  bool      passthrough;          // sent to Resolve as is
  bool      has_double;           // has double tap mappings: its tap waits
  bool      double_press;         // second press of a double tap
  bool      acted;                // did something as soon as pressed (traces)
  uint8_t   n;
  latched_t items[ENGINE_MAX_TARGETS_PER_KEY];
} held_key_t;

// A key tapped once that has double tap mappings: its tap mappings
// wait for double_tap_window_ms. Pressed again before, it is a double
// tap (the double tap mappings latched here are used); otherwise the
// tap mappings fire when the window ends.
typedef struct {
  uint16_t  code;
  uint32_t  released_at;          // ms
  bool      acted;                // see held_key_t
  uint8_t   n;
  latched_t items[ENGINE_MAX_TARGETS_PER_KEY];
} waiting_tap_t;

// Brief press produced by a tap: kept in the output until a report
// carrying it has been delivered.
#define MAX_PULSES 8
typedef struct {
  uint32_t target;
  bool     shown;                 // part of the last output
} pulse_t;

// Copy of the config used by the engine.
static mapping_config11_t snapshot[CONFIG_MAX_MAPPINGS];
static uint16_t snapshot_count = 0;
static uint32_t snapshot_generation = 0;
static bool     snapshot_valid = false;
static uint16_t passthrough_mask = 0;
static uint16_t jog_passthrough_mask = 0;
static uint32_t tap_hold_threshold_ms = DEFAULT_TAP_HOLD_THRESHOLD / 1000;
static uint32_t double_tap_window_ms = DEFAULT_DOUBLE_TAP_WINDOW / 1000;

static uint16_t   input_keys[ENGINE_MAX_KEYS];
static bool       input_changed = false;

static held_key_t held[ENGINE_MAX_KEYS];
static uint8_t    nheld = 0;

static pulse_t    pulses[MAX_PULSES];
static uint8_t    npulses = 0;

static waiting_tap_t waiting[ENGINE_MAX_KEYS];
static uint8_t       nwaiting = 0;

// Sticky state, one bit per mapping of the snapshot, and how many are
// on: the per-tick scans of the sticky mappings are skipped when none.
static uint8_t  sticky_on[(CONFIG_MAX_MAPPINGS+7)/8];
static uint16_t sticky_count = 0;

// What the snapshot contains, so that the per-tick scans of the whole
// table are skipped when they have nothing to find.
static bool has_layer_state_sources = false;   // "Layer n active" inputs
static bool has_led_targets = false;

static bool has_jog_sources = false;

// Jog: movement received since the last run (jog units), last absolute
// position, and the Jog + / Jog - mappings that give presses.
static int32_t  jog_delta = 0;
static bool     jog_abs_valid = false;
static uint8_t  jog_abs_mode = 0;
static int32_t  jog_abs_last = 0;

#define MAX_JOG_KEYS     8
#define MAX_JOG_PENDING  16     // presses waiting, at most
enum { JOG_KEY_IDLE, JOG_KEY_PRESSED, JOG_KEY_RELEASED };
typedef struct {
  uint16_t mapping;
  int32_t  milli;             // 1/1000 press not given yet
  uint8_t  pending;           // presses to give
  uint8_t  state;
  bool     shown;             // pressed in the last output
} jog_key_t;
static jog_key_t jog_keys[MAX_JOG_KEYS];
static uint8_t   njog_keys = 0;

static uint16_t layer_state_mask = 1;    // active layers (bit 0 = base)
static bool     exclusive_sticky_layers = false;   // CONFIG_FLAG_EXCLUSIVE_STICKY_LAYERS

// Macros: copy of the config, queue of triggered macros, playback.
// As in hid-remapper, each step is output for macro_entry_duration+1
// frames; here a frame only counts once it has been delivered, so no
// step is skipped when the endpoint is busy.
#define MACRO_QUEUE_LEN 8
static config_macro_t macro_snapshot[CONFIG_NMACROS];
static uint8_t macro_entry_duration = DEFAULT_MACRO_ENTRY_DURATION;
static uint8_t macro_queue[MACRO_QUEUE_LEN];
static uint8_t macro_queue_head = 0;
static uint8_t macro_queue_count = 0;
static bool    macro_playing = false;
static uint8_t macro_current = 0;        // macro being played
static uint8_t macro_pos = 0;            // first item of the current step
static uint8_t macro_frames_left = 0;    // delivered frames left after this one
static bool    macro_shown = false;      // current step part of the last output
static bool    macro_step_moved = false; // mouse moves of the current step done

// Mouse movement left to send, per axis, in 1/1000 of a unit (pixel or
// wheel step), and the time of the last engine_run() (continuous moves
// are proportional to the time elapsed).
static int32_t  mouse_acc[ENGINE_MOUSE_AXES];
static uint32_t last_run_ms = 0;
static uint32_t run_dt_ms = 0;
// Longest time counted for one run: no jump after a pause.
#define MAX_RUN_DT_MS 20
// A wheel moves one step per 50 ms at scaling 1.
#define WHEEL_MS_PER_STEP 50
// Movement left to send at most, per axis (1/1000 unit).
#define MAX_MOUSE_ACC (4 * 127 * 1000)


static bool is_layer_target(uint32_t usage, uint8_t* layer);
static bool is_mouse_axis_target(uint32_t usage);

static bool sticky_get(uint16_t m)  { return sticky_on[m >> 3] & (1 << (m & 7)); }
static void sticky_flip(uint16_t m)
{
  sticky_on[m >> 3] ^= (1 << (m & 7));
  if(sticky_get(m)) sticky_count++;
  else              sticky_count--;
  DBG_DEBUG(APP_MAP, "#%u sticky %s\n", m, sticky_get(m) ? "on" : "off");
}
static void sticky_toggle(uint16_t m)
{
  sticky_flip(m);
  uint8_t layer;
  if(!exclusive_sticky_layers || !sticky_get(m) || !is_layer_target(snapshot[m].target_usage, &layer)) return;
  // Exclusive sticky layers: this one alone.
  for(uint16_t i = 0; sticky_count > 1 && i < snapshot_count; i++)
  {
    if(i != m && sticky_get(i) && is_layer_target(snapshot[i].target_usage, &layer)) sticky_flip(i);
  }
}
static void sticky_clear(void)
{
  memset(sticky_on, 0, sizeof(sticky_on));
  sticky_count = 0;
}

void engine_init(void)
{
  memset(input_keys, 0, sizeof(input_keys));
  input_changed = false;
  nheld = 0;
  npulses = 0;
  nwaiting = 0;
  sticky_clear();
  layer_state_mask = 1;
  macro_queue_count = 0;
  macro_playing = false;
  snapshot_valid = false;
  memset(mouse_acc, 0, sizeof(mouse_acc));
  last_run_ms = 0;
  jog_delta = 0;
  jog_abs_valid = false;
  njog_keys = 0;
}

void engine_set_keys(const uint16_t keys[ENGINE_MAX_KEYS])
{
  memcpy(input_keys, keys, sizeof(input_keys));
  input_changed = true;
}

static void reload_config(void)
{
  if(config_suspended()) return;   // being written: keep the old one
  if(snapshot_valid && config_generation() == snapshot_generation) return;

  snapshot_count = config_copy_mappings(snapshot, CONFIG_MAX_MAPPINGS, &snapshot_generation);
  config_settings_t s;
  config_get_settings(&s);
  passthrough_mask = s.unmapped_passthrough_layer_mask;
  jog_passthrough_mask = s.unmapped_jog_passthrough_layer_mask;
  exclusive_sticky_layers = (s.flags & CONFIG_FLAG_EXCLUSIVE_STICKY_LAYERS) != 0;
  tap_hold_threshold_ms = s.tap_hold_threshold / 1000;
  double_tap_window_ms = s.double_tap_window / 1000;
  macro_entry_duration = s.macro_entry_duration;
  config_copy_macros(macro_snapshot);
  macro_queue_count = 0;
  macro_playing = false;

  // The latched mappings refer to the old table: forget them. Held
  // keys produce nothing more until they are pressed again.
  for(uint8_t h = 0; h < nheld; h++)
  {
    held[h].n = 0;
    held[h].passthrough = false;
  }
  npulses = 0;
  nwaiting = 0;
  sticky_clear();
  has_layer_state_sources = false;
  has_led_targets = false;
  has_jog_sources = false;
  njog_keys = 0;
  jog_delta = 0;
  for(uint16_t i = 0; i < snapshot_count; i++)
  {
    uint32_t source = snapshot[i].source_usage;
    uint32_t target = snapshot[i].target_usage;
    if((source & USAGE_PAGE_MASK) == USAGE_PAGE_LAYER_STATE) has_layer_state_sources = true;
    if((target & USAGE_PAGE_MASK) == USAGE_PAGE_SE_LED)      has_led_targets = true;
    if((source & USAGE_PAGE_MASK) == USAGE_PAGE_JOG)         has_jog_sources = true;
    // Jog + / Jog - to a key-like target: presses, counted here.
    if((source == USAGE_JOG_PLUS || source == USAGE_JOG_MINUS) && !is_mouse_axis_target(target))
    {
      if(njog_keys < MAX_JOG_KEYS)
      {
        jog_key_t* j = &jog_keys[njog_keys++];
        memset(j, 0, sizeof(*j));
        j->mapping = i;
      }
      else
      {
        DBG_ERROR(APP_MAP, "more than %d Jog +/- key mappings, #%u ignored\n", MAX_JOG_KEYS, i);
      }
    }
  }
  snapshot_valid = true;
  DBG_INFO(APP_MAP, "Config loaded: %u mappings, passthrough 0x%03X, tap/hold %lu ms, double tap %lu ms\n",
             snapshot_count, passthrough_mask, (unsigned long) tap_hold_threshold_ms,
             (unsigned long) double_tap_window_ms);
}

// A mapping that acts, and the gesture that started it.
static void trace_gesture(uint16_t code, const char* gesture, uint16_t mapping)
{
  if(APP_DEBUG_LEVEL_APP_MAP < DEBUG_LEVEL_DEBUG) return;
  char target[USAGE_TEXT_LEN];
  DBG_DEBUG(APP_MAP, "sed:%02X %s -> #%u %s\n", code, gesture, mapping,
             usage_text(snapshot[mapping].target_usage, target, sizeof(target)));
}

// A key with mappings, released without any of them acting, e.g. a short
// press when there is only a hold mapping.
static void trace_nothing(uint16_t code)
{
  DBG_DEBUG(APP_MAP, "sed:%02X released, nothing done\n", code);
}

static bool is_layer_target(uint32_t usage, uint8_t* layer)
{
  if((usage & USAGE_PAGE_MASK) != USAGE_PAGE_LAYER) return false;
  uint32_t n = usage & 0xFFFF;
  if(n < 1 || n >= CONFIG_NLAYERS) return false;
  *layer = (uint8_t) n;
  return true;
}

// Layers on which a mapping applies. As in hid-remapper, a non-sticky
// layer mapping is also present on the layer it activates.
static uint16_t effective_layer_mask(const mapping_config11_t* m)
{
  uint8_t layer;
  if(!(m->flags & CONFIG_MAPPING_FLAG_STICKY) && is_layer_target(m->target_usage, &layer))
  {
    return m->layer_mask | (1 << layer);
  }
  return m->layer_mask;
}

static uint8_t mapping_kind(const mapping_config11_t* m)
{
  // As in hid-remapper, a mapping with both flags is a tap mapping
  // for the tap test and a hold mapping for the hold test; tap wins
  // here, which hid-remapper's config tool never produces anyway.
  // Double tap is ours and wins over both.
  if(m->flags & CONFIG_MAPPING_FLAG_DOUBLE_TAP) return KIND_DOUBLE;
  if(m->flags & CONFIG_MAPPING_FLAG_TAP)  return KIND_TAP;
  if(m->flags & CONFIG_MAPPING_FLAG_HOLD) return KIND_HOLD;
  return KIND_PLAIN;
}

static bool is_macro_target(uint32_t usage)
{
  return (usage & USAGE_PAGE_MASK) == USAGE_PAGE_MACRO;
}

// Queues macro 0xFFF2_000n (n = 1..CONFIG_NMACROS).
static void trigger_macro(uint32_t target)
{
  uint32_t n = target & 0xFFFF;
  if(n < 1 || n > CONFIG_NMACROS) return;
  if(!macro_snapshot[n-1].started) return;   // empty macro
  if(macro_queue_count >= MACRO_QUEUE_LEN)
  {
    DBG_ERROR(APP_MAP, "macro queue full, macro %lu dropped\n", (unsigned long) n);
    return;
  }
  macro_queue[(macro_queue_head + macro_queue_count) % MACRO_QUEUE_LEN] = (uint8_t)(n-1);
  macro_queue_count++;
}

// Mouse axis of a target: 0 X, 1 Y, 2 wheel, 3 pan; -1 if none.
static int8_t mouse_axis(uint32_t target)
{
  switch(target)
  {
    case USAGE_MOUSE_X:     return 0;
    case USAGE_MOUSE_Y:     return 1;
    case USAGE_MOUSE_WHEEL: return 2;
    case USAGE_MOUSE_PAN:   return 3;
  }
  return -1;
}

static bool is_mouse_axis_target(uint32_t usage)
{
  return mouse_axis(usage) >= 0;
}

// One move of scaling/1000 unit (tap, macro step).
static void mouse_move_once(int8_t axis, int32_t scaling)
{
  mouse_acc[axis] += scaling;
}

// Continuous move while a mapping is active, for the time of this run.
static void mouse_move_continuous(int8_t axis, int32_t scaling)
{
  int32_t v = scaling * (int32_t) run_dt_ms;
  if(axis >= 2) v /= WHEEL_MS_PER_STEP;
  mouse_acc[axis] += v;
}

// As hid-remapper, a mapping whose value (scaling, rounded toward 0)
// is 0 does nothing; for the mouse axes the scaling is a speed, and any
// non-zero one moves.
static bool mapping_off(const mapping_config11_t* m)
{
  if(mouse_axis(m->target_usage) >= 0) return m->scaling == 0;
  if((m->source_usage & USAGE_PAGE_MASK) == USAGE_PAGE_JOG) return m->scaling == 0;   // presses per step
  return m->scaling / 1000 == 0;
}

static void add_pulse(uint32_t target, int32_t scaling)
{
  if(is_macro_target(target)) { trigger_macro(target); return; }
  int8_t axis = mouse_axis(target);
  if(axis >= 0) { mouse_move_once(axis, scaling); return; }
  uint8_t layer;
  if(is_layer_target(target, &layer)) return;   // a one-frame layer is meaningless
  if(npulses >= MAX_PULSES) return;
  pulses[npulses].target = target;
  pulses[npulses].shown = false;
  npulses++;
}

// Second press of a double tap: the double tap mappings latched by the
// first press (with the layers active then) are pressed while the key
// is held; sticky ones toggle and macros start now.
static void press_double(held_key_t* k, const waiting_tap_t* w)
{
  k->double_press = true;
  for(uint8_t t = 0; t < w->n; t++)
  {
    const latched_t* l = &w->items[t];
    if(l->kind != KIND_DOUBLE) continue;
    trace_gesture(k->code, "double tap", l->mapping);
    if(l->sticky)                         sticky_toggle(l->mapping);
    else if(is_macro_target(l->target))   trigger_macro(l->target);
    else                                  k->items[k->n++] = *l;
  }
}

static void remove_waiting(uint8_t w)
{
  for(uint8_t t = w + 1; t < nwaiting; t++) waiting[t-1] = waiting[t];
  nwaiting--;
}

// The tap mappings of a key: sticky ones toggle, the others give a
// brief press (macros start). acted: the key has already done something.
static void fire_taps(uint16_t code, const latched_t* items, uint8_t n, bool acted)
{
  for(uint8_t t = 0; t < n; t++)
  {
    const latched_t* l = &items[t];
    if(l->kind != KIND_TAP) continue;
    trace_gesture(code, "tap", l->mapping);
    acted = true;
    if(l->sticky) sticky_toggle(l->mapping);
    else          add_pulse(l->target, snapshot[l->mapping].scaling);
  }
  if(n && !acted) trace_nothing(code);   // n = 0: "ignored" when pressed
}

// Taps whose double tap window has ended: single taps.
static void expire_waiting(uint32_t now)
{
  for(uint8_t w = 0; w < nwaiting; )
  {
    if(now - waiting[w].released_at >= double_tap_window_ms)
    {
      fire_taps(waiting[w].code, waiting[w].items, waiting[w].n, waiting[w].acted);
      remove_waiting(w);
    }
    else
    {
      w++;
    }
  }
}

// A key has just been pressed: latch the mappings that apply, with
// the layers active before this press (as hid-remapper).
static void press_key(uint16_t code, uint32_t now)
{
  if(nheld >= ENGINE_MAX_KEYS) return;
  held_key_t* k = &held[nheld++];
  k->code = code;
  k->pressed_at = now;
  k->hold_started = false;
  k->passthrough = false;
  k->has_double = false;
  k->double_press = false;
  k->acted = false;
  k->n = 0;

  for(uint8_t w = 0; w < nwaiting; w++)
  {
    if(waiting[w].code != code) continue;
    press_double(k, &waiting[w]);
    remove_waiting(w);
    return;
  }

  uint32_t source = USAGE_PAGE_SE_KEY | code;
  uint16_t mapped_layers = 0;
  bool used = false;                   // by a mapping, now or later (traces)

  for(uint16_t i = 0; i < snapshot_count; i++)
  {
    const mapping_config11_t* m = &snapshot[i];
    if(m->source_usage != source) continue;

    uint16_t mask = effective_layer_mask(m);
    uint8_t layer;
    bool layer_target = is_layer_target(m->target_usage, &layer);
    // Sticky does not apply to macros (as hid-remapper).
    bool sticky = (m->flags & CONFIG_MAPPING_FLAG_STICKY) != 0 && !is_macro_target(m->target_usage);
    uint8_t kind = mapping_kind(m);

    mapped_layers |= mask;
    // A sticky layer mapping also counts as mapped on its own layer.
    if(sticky && layer_target) mapped_layers |= (1 << layer);

    // A sticky mapping that is on can always be turned off, from any
    // layer (hid-remapper does this for layers).
    bool applies = (mask & layer_state_mask) || (sticky && sticky_get(i));
    if(!applies) continue;
    if(!layer_target && mapping_off(m)) continue;
    used = true;
    if(kind == KIND_PLAIN)
    {
      k->acted = true;
      trace_gesture(code, "press", i);
    }

    if(sticky && kind == KIND_PLAIN)
    {
      sticky_toggle(i);                // toggled on press, nothing held
      continue;
    }
    if(kind == KIND_PLAIN && is_macro_target(m->target_usage))
    {
      trigger_macro(m->target_usage);  // played once per press
      continue;
    }

    if(k->n < ENGINE_MAX_TARGETS_PER_KEY)
    {
      latched_t* l = &k->items[k->n++];
      l->target = m->target_usage;
      l->mapping = i;
      l->kind = kind;
      l->sticky = sticky;
      if(kind == KIND_DOUBLE) k->has_double = true;
    }
    else
    {
      char target[USAGE_TEXT_LEN];
      DBG_ERROR(APP_MAP, "sed:%02X more than %d mappings, #%u %s ignored\n",
                 code, ENGINE_MAX_TARGETS_PER_KEY, i, usage_text(m->target_usage, target, sizeof(target)));
    }
  }

  k->passthrough = (layer_state_mask & passthrough_mask & ~mapped_layers) != 0;
  if(k->passthrough) k->acted = true;
  if(k->passthrough) DBG_DEBUG(APP_MAP, "sed:%02X to Resolve\n", code);
  else if(!used)     DBG_DEBUG(APP_MAP, "sed:%02X ignored\n", code);
}

static void release_key(const held_key_t* k, uint32_t now)
{
  if(k->double_press) return;          // end of a double tap
  if(k->hold_started)                  // held too long for a tap
  {
    if(k->n && !k->acted) trace_nothing(k->code);
    return;
  }
  if(k->has_double && nwaiting < ENGINE_MAX_KEYS)
  {
    // Maybe the first tap of a double tap: wait for the second one.
    waiting_tap_t* w = &waiting[nwaiting++];
    w->code = k->code;
    w->released_at = now;
    w->acted = k->acted;
    w->n = k->n;
    memcpy(w->items, k->items, k->n * sizeof(latched_t));
    return;
  }
  fire_taps(k->code, k->items, k->n, k->acted);
}

static void update_held_keys(uint32_t now)
{
  // Releases
  uint8_t kept = 0;
  for(uint8_t h = 0; h < nheld; h++)
  {
    bool still = false;
    for(uint8_t t = 0; t < ENGINE_MAX_KEYS; t++)
    {
      if(input_keys[t] == held[h].code) { still = true; break; }
    }
    if(still)
    {
      if(kept != h) held[kept] = held[h];
      kept++;
    }
    else
    {
      release_key(&held[h], now);
    }
  }
  nheld = kept;

  // Presses, in report order
  for(uint8_t t = 0; t < ENGINE_MAX_KEYS; t++)
  {
    uint16_t code = input_keys[t];
    if(code == 0) continue;
    bool known = false;
    for(uint8_t h = 0; h < nheld; h++)
    {
      if(held[h].code == code) { known = true; break; }
    }
    if(!known) press_key(code, now);
  }
}

static void update_holds(uint32_t now)
{
  for(uint8_t h = 0; h < nheld; h++)
  {
    held_key_t* k = &held[h];
    if(k->hold_started || (now - k->pressed_at) < tap_hold_threshold_ms) continue;
    k->hold_started = true;
    for(uint8_t t = 0; t < k->n; t++)
    {
      if(k->items[t].kind != KIND_HOLD) continue;
      k->acted = true;
      trace_gesture(k->code, "hold", k->items[t].mapping);
      if(k->items[t].sticky) sticky_toggle(k->items[t].mapping);
      else if(is_macro_target(k->items[t].target)) trigger_macro(k->items[t].target);
    }
  }
}

// Is this latched mapping producing its target right now?
static bool latched_active(const held_key_t* k, const latched_t* l)
{
  if(l->sticky) return false;          // sticky targets come from sticky_on
  if(l->kind == KIND_PLAIN) return true;
  if(l->kind == KIND_HOLD)  return k->hold_started;
  if(l->kind == KIND_DOUBLE) return k->double_press;
  return false;                        // tap: see pulses
}

static void compute_layers(void)
{
  uint16_t mask = 0;
  uint8_t layer;
  for(uint8_t h = 0; h < nheld; h++)
  {
    for(uint8_t t = 0; t < held[h].n; t++)
    {
      const latched_t* l = &held[h].items[t];
      if(latched_active(&held[h], l) && is_layer_target(l->target, &layer)) mask |= (1 << layer);
    }
  }
  for(uint16_t i = 0; sticky_count && i < snapshot_count; i++)
  {
    if(sticky_get(i) && is_layer_target(snapshot[i].target_usage, &layer)) mask |= (1 << layer);
  }
  // If no layer is active then the base layer (0) is active.
  if(mask == 0) mask = 1;
  if(mask != layer_state_mask) DBG_DEBUG(APP_MAP, "layers %03X -> %03X\n", layer_state_mask, mask);
  layer_state_mask = mask;
}

static void add_key(uint8_t* keys, uint8_t key)
{
  for(uint8_t t = 0; t < ENGINE_MAX_KEYS; t++)
  {
    if(keys[t] == key) return;
    if(keys[t] == 0) { keys[t] = key; return; }
  }
}

static void add_se_key(uint16_t* keys, uint16_t code)
{
  for(uint8_t t = 0; t < ENGINE_MAX_KEYS; t++)
  {
    if(keys[t] == code) return;
    if(keys[t] == 0) { keys[t] = code; return; }
  }
}

// LED target 0xFF05_00bb (bit bb of report 2) or 0xFF05_0100..0102
// (bits 0..2 of report 4).
static bool led_target_bits(uint32_t target, uint32_t* bits, uint8_t* jog_bits)
{
  *bits = 0;
  *jog_bits = 0;
  if((target & USAGE_PAGE_MASK) != USAGE_PAGE_SE_LED) return false;
  uint16_t id = target & 0xFFFF;
  if(id < SE_LED_REPORT2_BITS)                              *bits = 1ul << id;
  else if(id >= 0x100 && id < 0x100 + SE_LED_JOG_COUNT)     *jog_bits = 1 << (id - 0x100);
  else return false;
  return true;
}

static void add_consumer(uint16_t* keys, uint16_t usage)
{
  for(uint8_t t = 0; t < CONSUMER_MAX_KEYS; t++)
  {
    if(keys[t] == usage) return;
    if(keys[t] == 0) { keys[t] = usage; return; }
  }
}

// Adds a target to the output. scaling: of the mapping, for the mouse
// axes (continuous move); 0 for a macro step (moves done once, see
// engine_run()).
static void apply_target(engine_output_t* out, uint32_t target, int32_t scaling)
{
  uint32_t page = target & USAGE_PAGE_MASK;
  uint16_t id = target & 0xFFFF;

  int8_t axis = mouse_axis(target);
  if(axis >= 0)
  {
    if(scaling) mouse_move_continuous(axis, scaling);
    return;
  }
  if(page == USAGE_PAGE_KEYBOARD)
  {
    // 0x0007_MMkk: key kk with the modifiers MM.
    uint8_t key = id & 0xFF;
    out->kbd_mod |= (uint8_t)(id >> 8);
    if(key >= 0xE0 && key <= 0xE7) out->kbd_mod |= (1 << (key - 0xE0));
    else if(key > 0)               add_key(out->kbd_keys, key);
  }
  else if(page == USAGE_PAGE_BUTTON)
  {
    if(id >= 1 && id <= MOUSE_BUTTON_COUNT) out->mouse_buttons |= (1 << (id - 1));
  }
  else if(page == USAGE_PAGE_CONSUMER)
  {
    if(id) add_consumer(out->consumer, id);
  }
  else if(page == USAGE_PAGE_SE_KEY)
  {
    if(id) add_se_key(out->se_keys, id);
  }
  else if(page == USAGE_PAGE_SE_LED)
  {
    uint32_t bits;
    uint8_t jog_bits;
    if(led_target_bits(target, &bits, &jog_bits))
    {
      out->led_value |= bits;
      out->jog_led_value |= jog_bits;
    }
  }
  // Layers: compute_layers(); macros: trigger_macro().
}

// Does this jog mapping apply on the active layers?
static bool jog_mapping_applies(const mapping_config11_t* m)
{
  if((m->source_usage & USAGE_PAGE_MASK) != USAGE_PAGE_JOG) return false;
  if(!(effective_layer_mask(m) & layer_state_mask)) return false;
  return !mapping_off(m);
}

bool engine_jog(uint8_t mode, int32_t value)
{
  int32_t delta;
  if(mode == 0 || mode == 2)
  {
    delta = value;
    jog_abs_valid = false;
  }
  else
  {
    delta = (jog_abs_valid && jog_abs_mode == mode) ? value - jog_abs_last : 0;
    jog_abs_valid = true;
    jog_abs_mode = mode;
    jog_abs_last = value;
  }
  if(!snapshot_valid) return true;     // config not loaded yet: as before
  bool mapped = false;
  for(uint16_t i = 0; has_jog_sources && !mapped && i < snapshot_count; i++) mapped = jog_mapping_applies(&snapshot[i]);
  if(!mapped) return (layer_state_mask & jog_passthrough_mask) != 0;
  jog_delta += delta;
  return false;
}

// Applies the jog movement received since the last run.
static void process_jog(int32_t delta)
{
  for(uint16_t i = 0; i < snapshot_count; i++)
  {
    const mapping_config11_t* m = &snapshot[i];
    if(!jog_mapping_applies(m)) continue;
    int32_t units = delta;
    if(m->source_usage == USAGE_JOG_PLUS)  units = delta > 0 ? delta : 0;
    if(m->source_usage == USAGE_JOG_MINUS) units = delta < 0 ? delta : 0;
    if(units == 0) continue;

    // In 1/1000 unit of the target.
    int32_t v = (int32_t) (((int64_t) units * m->scaling) / ENGINE_JOG_UNITS_PER_STEP);
    int8_t axis = mouse_axis(m->target_usage);
    if(axis >= 0)
    {
      mouse_move_once(axis, v);
      continue;
    }
    if(m->source_usage == USAGE_JOG) continue;   // Jog: mouse axes only

    // Jog + / Jog -: presses.
    for(uint8_t j = 0; j < njog_keys; j++)
    {
      jog_key_t* k = &jog_keys[j];
      if(k->mapping != i) continue;
      k->milli += v < 0 ? -v : v;
      int32_t presses = k->milli / 1000;
      k->milli -= presses * 1000;
      uint8_t layer;
      if(is_layer_target(m->target_usage, &layer)) break;   // a one-frame layer is meaningless
      if(is_macro_target(m->target_usage))
      {
        for(int32_t p = 0; p < presses && p < MAX_JOG_PENDING; p++) trigger_macro(m->target_usage);
        break;
      }
      int32_t pending = k->pending + presses;
      k->pending = (uint8_t) (pending > MAX_JOG_PENDING ? MAX_JOG_PENDING : pending);
      break;
    }
  }
}

void engine_run(uint32_t now, engine_output_t* out)
{
  reload_config();

  run_dt_ms = now - last_run_ms;
  if(run_dt_ms > MAX_RUN_DT_MS) run_dt_ms = MAX_RUN_DT_MS;
  last_run_ms = now;

  expire_waiting(now);
  if(input_changed)
  {
    update_held_keys(now);
    input_changed = false;
  }
  update_holds(now);
  compute_layers();

  memset(out, 0, sizeof(*out));
  out->layer_mask = layer_state_mask;

  if(jog_delta)
  {
    process_jog(jog_delta);
    jog_delta = 0;
  }
  // Jog + / Jog - presses: one at a time, each released (one report
  // without it) before the next.
  for(uint8_t j = 0; j < njog_keys; j++)
  {
    jog_key_t* k = &jog_keys[j];
    if(k->state == JOG_KEY_IDLE && k->pending)
    {
      k->pending--;
      k->state = JOG_KEY_PRESSED;
      k->shown = false;
    }
    if(k->state == JOG_KEY_PRESSED)
    {
      apply_target(out, snapshot[k->mapping].target_usage, 0);
      k->shown = true;
    }
  }

  for(uint8_t h = 0; h < nheld; h++)
  {
    const held_key_t* k = &held[h];
    for(uint8_t t = 0; t < k->n; t++)
    {
      if(latched_active(k, &k->items[t])) apply_target(out, k->items[t].target, snapshot[k->items[t].mapping].scaling);
    }
    if(k->passthrough) add_se_key(out->se_keys, k->code);
  }

  // Sticky mappings that are on (whatever the active layers, as in
  // hid-remapper).
  for(uint16_t i = 0; sticky_count && i < snapshot_count; i++)
  {
    if(sticky_get(i)) apply_target(out, snapshot[i].target_usage, snapshot[i].scaling);
  }

  // Taps
  for(uint8_t p = 0; p < npulses; p++)
  {
    apply_target(out, pulses[p].target, 0);
    pulses[p].shown = true;
  }

  // Macro being played
  if(!macro_playing && macro_queue_count)
  {
    macro_current = macro_queue[macro_queue_head];
    macro_queue_head = (macro_queue_head + 1) % MACRO_QUEUE_LEN;
    macro_queue_count--;
    macro_pos = 0;
    macro_frames_left = macro_entry_duration;
    macro_playing = true;
    DBG_DEBUG(APP_MAP, "macro %u start\n", macro_current + 1);
    macro_step_moved = false;
  }
  if(macro_playing)
  {
    const config_macro_t* m = &macro_snapshot[macro_current];
    for(uint8_t t = macro_pos; t < m->len && m->items[t] != 0; t++)
    {
      int8_t axis = mouse_axis(m->items[t]);
      if(axis >= 0 && !macro_step_moved) mouse_move_once(axis, 1000);
      apply_target(out, m->items[t], 0);
    }
    macro_step_moved = true;
    macro_shown = true;
  }

  // "Layer n active" sources, evaluated continuously.
  for(uint16_t i = 0; has_layer_state_sources && i < snapshot_count; i++)
  {
    const mapping_config11_t* m = &snapshot[i];
    if((m->source_usage & USAGE_PAGE_MASK) != USAGE_PAGE_LAYER_STATE) continue;
    uint32_t n = m->source_usage & 0xFFFF;
    if(n >= CONFIG_NLAYERS || !(layer_state_mask & (1 << n))) continue;
    if(!(m->layer_mask & layer_state_mask)) continue;
    uint8_t layer;
    if(is_layer_target(m->target_usage, &layer)) continue;   // no layer loops
    if(mapping_off(m)) continue;
    apply_target(out, m->target_usage, m->scaling);
  }

  // LED overlay: an LED with a mapping that applies on the active
  // layers shows that mapping's state instead of Resolve's; so does
  // one turned on by a sticky mapping from another layer.
  for(uint16_t i = 0; has_led_targets && i < snapshot_count; i++)
  {
    uint32_t bits;
    uint8_t jog_bits;
    if(!led_target_bits(snapshot[i].target_usage, &bits, &jog_bits)) continue;
    if(!(effective_layer_mask(&snapshot[i]) & layer_state_mask)) continue;
    out->led_mask |= bits;
    out->jog_led_mask |= jog_bits;
  }
  out->led_mask |= out->led_value;
  out->jog_led_mask |= out->jog_led_value;

  // Whole units of the movement left, within the report's range. What
  // is left is bounded, so a report that cannot be sent (no host) does
  // not pile up a long movement.
  for(uint8_t a = 0; a < ENGINE_MOUSE_AXES; a++)
  {
    if(mouse_acc[a] > MAX_MOUSE_ACC)  mouse_acc[a] = MAX_MOUSE_ACC;
    if(mouse_acc[a] < -MAX_MOUSE_ACC) mouse_acc[a] = -MAX_MOUSE_ACC;
    int32_t v = mouse_acc[a] / 1000;
    if(v > 127)  v = 127;
    if(v < -127) v = -127;
    out->mouse_move[a] = (int8_t) v;
  }
}

void engine_mouse_sent(const int8_t move[ENGINE_MOUSE_AXES])
{
  for(uint8_t a = 0; a < ENGINE_MOUSE_AXES; a++) mouse_acc[a] -= (int32_t) move[a] * 1000;
}

static void macro_next_frame(void)
{
  if(!macro_playing || !macro_shown) return;
  macro_shown = false;
  if(macro_frames_left > 0) { macro_frames_left--; return; }

  // Next step: after the next separator.
  const config_macro_t* m = &macro_snapshot[macro_current];
  uint8_t pos = macro_pos;
  while(pos < m->len && m->items[pos] != 0) pos++;
  if(pos < m->len)
  {
    macro_pos = pos + 1;
    macro_frames_left = macro_entry_duration;
    macro_step_moved = false;
  }
  else
  {
    macro_playing = false;
    DBG_DEBUG(APP_MAP, "macro %u end\n", macro_current + 1);
  }
}

void engine_delivered(bool delivered)
{
  if(!delivered) return;
  macro_next_frame();
  for(uint8_t j = 0; j < njog_keys; j++)
  {
    jog_key_t* k = &jog_keys[j];
    if(k->state == JOG_KEY_PRESSED && k->shown) k->state = JOG_KEY_RELEASED;
    else if(k->state == JOG_KEY_RELEASED)       k->state = JOG_KEY_IDLE;
  }
  // The taps have been seen by the host: release them.
  uint8_t kept = 0;
  for(uint8_t p = 0; p < npulses; p++)
  {
    if(pulses[p].shown) continue;
    pulses[kept++] = pulses[p];
  }
  npulses = kept;
}
