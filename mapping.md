# Mappings in detail: layers and modifiers

How one mapping is chosen and what it produces. See [engine.md](engine.md)
for the order in which the engine does all this.

## 1. What a mapping says

```mermaid
flowchart LR
  SRC["INPUT<br/>Which key?<br/>SE key, jog wheel,<br/>layer n active"] --> LAY["LAYERS<br/>On which layers?<br/>one or more of 0..9"]
  LAY --> WHEN["TAP / HOLD / DOUBLE TAP<br/>On which gesture?<br/>none = plain"]
  WHEN --> STK["STICKY<br/>How long?<br/>off: while held, on: until toggled again"]
  STK --> SCALE["SCALE<br/>How much?<br/>mouse axes and jog only"]
  SCALE --> TGT["OUTPUT<br/>What is produced?<br/>keyboard, mouse, media, SE key,<br/>macro, layer, LED"]
```

One key can have several mappings. Each one is checked on its own, and all
those that apply are used.

## 2. Which layers are active

```mermaid
flowchart TB
  M["Momentary layer keys<br/>mapping to Layer n, not sticky<br/>active while the key is held"] --> U["Layers turned on"]
  S["Sticky layer keys<br/>mapping to Layer n, sticky<br/>one press on, next press off"] --> X{"Exclusive sticky<br/>layers on?"}
  X -->|"yes (default)"| X1["Turning one on<br/>turns the other sticky<br/>layers off"] --> U
  X -->|no| X2["Sticky layers add up"] --> U
  U --> Q{"Any layer 1..9 on?"}
  Q -->|no| B["Base layer (0) only"]
  Q -->|yes| L["Those layers only<br/>the base layer is NOT active"]
```

- The base layer is active only when no other layer is. A mapping on the base
  layer alone does nothing while layer 1 is on: tick both layers to keep it.
- Several layers can be active at once (a held layer key and a sticky one, for
  example). They have no priority: the mappings of all of them apply.

## 3. A key is pressed: what happens

```mermaid
flowchart TB
  P(["Key pressed"]) --> D{"Second press of<br/>a double tap?"}
  D -->|yes| DT["Use the double tap mappings<br/>chosen at the first press,<br/>nothing else"]
  D -->|no| E["STEP 1: the mappings<br/>check each mapping of this key"]
  E --> L{"Is one of its layers<br/>active now?"}
  L -->|yes| OK["The mapping applies<br/>its gesture decides when<br/>it acts (section 4)"]
  L -->|no| T{"Sticky, and<br/>currently on?"}
  T -->|yes| OK
  T -->|no| NO["The mapping is ignored"]
  OK --> PT
  NO --> PT
  PT["STEP 2: Resolve<br/>once all the mappings are checked"] --> Q{"Is there an active layer<br/>with passthrough where<br/>this key has no mapping?"}
  Q -->|yes| RES["The key is sent to Resolve<br/>while it is held"]
  Q -->|no| NOR["Resolve does not<br/>see the key"]
```

- "Active now" means before this press: a layer key does not change the layer
  for itself.
- The choice is kept until the key is released. Changing layer while a key is
  held does not change what this key does.
- A mapping to a momentary layer also counts as being on the layer it turns on.
- With layers 1 and 2 both active, a key mapped on layer 1 only gives its
  mapping **and** goes to Resolve, if layer 2 has passthrough.

## 4. Gestures: plain, tap, hold, double tap

```mermaid
flowchart TB
  K(["Key pressed"]) --> PL["PLAIN mappings start at once<br/>and last until the release"]
  PL --> H{"Still held after<br/>tap_hold (200 ms)?"}
  H -->|yes| HO["HOLD mappings start<br/>and last until the release"]
  H -->|"no, released before"| W{"Does the key have a<br/>double tap mapping?"}
  W -->|no| TA["TAP mappings:<br/>one brief press"]
  W -->|yes| A{"Pressed again within<br/>double_tap (250 ms)?"}
  A -->|no| TA
  A -->|yes| DO["DOUBLE TAP mappings start<br/>and last until the second release<br/>(no tap)"]
```

The times are the defaults, changed in the settings. A plain mapping does not
wait: on a key that has both, it acts on every tap and hold too. If several of
these flags are set on one mapping, double tap wins, then tap, then hold.

### With and without sticky

| Gesture | Not sticky | Sticky |
|---|---|---|
| Plain | on while the key is held | toggled when the key is pressed |
| Tap | one brief press | toggled by a tap |
| Hold | on from 200 ms until the release | toggled once, at 200 ms |
| Double tap | on while the second press is held | toggled by the second press |

A sticky mapping that is on stays on when the layer changes, and the same
gesture on the same key turns it off from any layer. Changing the config turns
all of them off.

### Depending on the output

| Output | Particularity |
|---|---|
| Keyboard, mouse button, media, SE key, LED | follows the table above |
| Layer | follows the table above, but tap without sticky does nothing |
| Macro | started once per gesture, sticky is ignored |
| Mouse axis | moves while on, at the speed given by the scale; a tap moves it once |

### Other inputs

| Input | Rules |
|---|---|
| Jog wheel, Jog wheel +, Jog wheel - | the layers count; tap, hold, double tap and sticky are ignored |
| Layer n active | on while layer n is active, if one of the layers of the mapping is active too; tap, hold, double tap and sticky are ignored |

## 5. Outputs are combined

Everything that is on at the same time (held keys, sticky mappings, taps, the
current macro step) is merged into one set of reports:

```mermaid
flowchart LR
  A["IN held<br/>to Ctrl + C"] --> M["Merge"]
  B["Sticky mapping on<br/>to Left Shift"] --> M
  C["CUT held<br/>not mapped"] --> M
  M --> K["Keyboard report<br/>modifiers: Ctrl + Shift<br/>keys: C"]
  M --> R["Speed Editor report<br/>keys: CUT"]
```

- A keyboard output is one key with its modifiers, `0x0007MMkk`: `kk` is the
  key and `MM` the modifiers (01 Ctrl, 02 Shift, 04 Alt, 08 GUI; 10, 20, 40, 80
  for the right ones). `0x0007041E` is Alt+1.
- The modifiers of all the active mappings are added together. They apply to
  the whole keyboard report, so to the keys of the other mappings too.
- A report holds 6 keyboard keys and 6 Speed Editor keys; the same key given by
  two mappings counts once.

## 6. Example

| # | Input | Layers | Flags | Output |
|---|---|---|---|---|
| 1 | SOURCE | base | - | Layer 1 |
| 2 | TIMELINE | base | sticky | Layer 2 |
| 3 | IN | 1 | - | I |
| 4 | OUT | base | tap | O |
| 5 | OUT | base | hold | Left Shift |

With the default settings (passthrough on every layer):

| Action | Active layer | Result |
|---|---|---|
| IN | base | no mapping on this layer: IN goes to Resolve |
| SOURCE held, then IN | 1 | mapping 3: I, Resolve does not see IN |
| SOURCE released while IN is held | base | I stays pressed until IN is released |
| OUT, short press | base | mapping 4: O, at the release |
| OUT held | base | mapping 5: Shift from 200 ms until the release |
| SOURCE held, then OUT | 1 | mappings 4 and 5 are on the base layer only: OUT goes to Resolve |
| TIMELINE pressed and released | 2 | layer 2 stays on until TIMELINE is pressed again |
