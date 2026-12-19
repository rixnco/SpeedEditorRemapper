# Remapping engine

See [mapping.md](mapping.md) for the detail of layers, tap / hold / double tap and sticky, with an example.

The engine (`src/remap_engine.cpp`, `engine_run()`) runs every 1 ms, and at once when a key report arrives. Its layer, passthrough, sticky and tap/hold logic follows hid-remapper.

Taps, Jog+/Jog- presses and macro steps only advance once every changed report has been delivered, so a busy USB endpoint loses nothing.

## 1. One tick

```mermaid
flowchart TB
  IN["SE input<br/>keys report 4 · jog report 3"] --> CHG{"Keys changed?"}
  RL["Reload config if changed<br/>(snapshot of mappings, macros, settings)"] --> EXP
  EXP["Expire double tap windows<br/>window over → fire the single tap"] --> CHG
  CHG -->|yes| KEYS["Releases, then presses<br/>(see 2. Key life cycle)"]
  CHG -->|no| HOLD
  KEYS --> HOLD["Hold threshold reached?<br/>→ hold mappings start"]
  HOLD --> LAY["Active layers<br/>= layer targets of held mappings<br/>+ sticky layers that are on<br/>none → base layer 0"]
  LAY --> OUT

  subgraph OUT["Build the output"]
    direction TB
    O1["Jog: mouse axes, Jog+ / Jog- presses<br/>(see 3. Jog)"]
    O2["Held keys: active mappings<br/>+ passthrough SE keys"]
    O3["Sticky mappings that are on<br/>(whatever the layer)"]
    O4["Tap pulses (one delivered report)"]
    O5["Macro step being played"]
    O6["'Layer n active' sources"]
    O7["LED overlay mask / value"]
    O8["Mouse movement accumulated<br/>(1/1000 unit, time based)"]
  end

  OUT --> R1["Keyboard report 1<br/>(+ modifiers)"]
  OUT --> R2["Mouse report 2"]
  OUT --> R3["Consumer report 3"]
  OUT --> R4["SE report to Resolve<br/>(passthrough + mapped SE keys)"]
  OUT --> R5["LED overlay → SE"]
```

## 2. Key life cycle

The mappings of a key are latched when it is pressed, with the layers active **before** that press. A mapping applies if its layer mask meets the active layers, or if it is a sticky mapping that is on (so it can always be turned off).

```mermaid
stateDiagram-v2
  direction LR
  [*] --> Pressed: key down
  Pressed --> DoublePress: key was waiting<br/>for a double tap
  Pressed --> Held: latch mappings

  note right of Pressed
    On press:
    sticky plain → toggled now
    plain macro → played once
    passthrough = active layers ∩ passthrough mask
                  ∩ layers with no mapping for this key
  end note

  Held --> HoldStarted: held ≥ tap/hold threshold
  note right of HoldStarted
    hold mappings active while held
    sticky hold → toggled
    hold macro → played
  end note
  HoldStarted --> [*]: key up (no tap)

  Held --> WaitDouble: key up before threshold<br/>and has double tap mappings
  Held --> Taps: key up before threshold<br/>and no double tap mapping
  WaitDouble --> DoublePress: pressed again<br/>within double tap window
  WaitDouble --> Taps: window over

  DoublePress --> [*]: key up
  note right of DoublePress
    double tap mappings active while held
    sticky double → toggled, macro → played
  end note

  Taps --> [*]
  note right of Taps
    tap mappings:
    sticky → toggled
    others → brief press (one report)
    macro → played
  end note
```

Plain (non sticky) mappings are active as long as the key is held. A layer change while a key is held does not change what that key produces. Keys without double tap mappings are never delayed. The tap/hold threshold and the double tap window are settings (`tap_hold`, `double_tap`). With **exclusive sticky layers** on (default), turning a sticky layer on turns the other sticky layers off; momentary layers still stack. Several layers can be active at once and their outputs combine (no priority).

## 3. Jog

```mermaid
flowchart LR
  J["Jog report<br/>mode + value"] --> D["Delta<br/>modes 0, 2 relative: value<br/>modes 1, 3 absolute: change of position"]
  D --> M{"Jog mapping on an<br/>active layer?"}
  M -->|no| P{"Jog passthrough<br/>on active layer?"}
  P -->|yes| RES["Report sent to Resolve"]
  P -->|no| DROP["Dropped"]
  M -->|yes| ACC["Accumulated until next tick<br/>(not sent to Resolve)"]
  ACC --> JOG["Jog → mouse axis<br/>delta / 256 × scaling / 1000"]
  ACC --> PM["Jog+ / Jog- → mouse axis,<br/>or one brief press per step<br/>(256 units × 1000 / scaling)<br/>queued, one at a time"]
```

## 4. Macros

A macro (up to 32 items) is queued when triggered and played one step at a time. Each step is held for `macro_step` delivered reports, so no step is lost when USB is busy. `-` in a macro is a pause step.
