# Speed Editor Remapper: how it works

```mermaid
flowchart LR
  subgraph SE["Speed Editor (BLE)"]
    direction TB
    SEK["Keys<br/>report 4-1"]
    SEJ["Jog<br/>report 3-1"]
    SEB["Battery<br/>report 7-1"]
    SEF["Feature reports<br/>1-3 version · 6-3 auth · 8-3 serial"]
    SEL["LEDs<br/>reports 2 and 4 (out)"]
  end

  subgraph DG["nRF52840 dongle"]
    direction TB
    BLE["BLE central (Bluefruit)<br/>scan · PnP 1EDB:DA0E · auth<br/>read version / serial"]
    ENG["Remapping engine<br/>layers 0..9 · tap / hold / double tap<br/>sticky · macros · passthrough"]
    CFG[("Config<br/>/config.bin (InternalFS)")]
    LED["LED overlay<br/>(Resolve #amp; ~mask) #124; value<br/>+ CAMn blink"]
    CLI["CLI<br/>cfg · map · macro · set · raw · stats"]
    RELAY["Feature report relay<br/>(get/set forwarded live to the SE)"]
  end

  subgraph USB["USB composite device (seen by the PC)"]
    direction TB
    U0["itf 0 · Blackmagic vendor<br/>DeviceName · BuildId · battery"]
    U1["itf 1 · DFU runtime"]
    U2["itf 2 · HID Speed Editor<br/>unmapped keys / jog,<br/>mapped SE keys"]
    U3["itf 3 · HID Remapper<br/>keyboard 1 · mouse 2 · media 3<br/>config 100 · monitor 101"]
    U4["itf 4-5 · CDC serial"]
  end

  subgraph PC["PC"]
    direction TB
    RES["DaVinci Resolve"]
    OS["OS / apps<br/>(keyboard, mouse, media)"]
    WEB["Web tool (WebHID)<br/>/ Python tool"]
    TERM["Serial terminal"]
  end

  SEK --> BLE
  SEJ --> BLE
  SEB --> BLE
  SEF <--> BLE
  BLE --> ENG
  CFG --> ENG
  ENG -->|"unmapped + passthrough"| U2
  ENG -->|"mapped outputs"| U3
  ENG -->|"mapped LEDs / active layer"| LED
  LED --> SEL

  U2 <--> RES
  U0 <--> RES
  U1 <--> RES
  RES -->|"LEDs (reports 2, 4)"| U2
  U2 -->|"Resolve's LEDs"| LED
  RES -->|"auth 6 · version 1-3"| U2
  U2 <--> RELAY
  RELAY <--> BLE

  U3 --> OS
  WEB <-->|"config 100"| U3
  U3 -->|"save"| CFG
  TERM <--> U4
  U4 <--> CLI
  CLI <--> CFG
  WEB -.->|"--serial (raw)"| U4
```

**Reading the diagram**
- The dongle connects to the Speed Editor over BLE, authenticates it, reads its version (report 1-3) and serial number, then attaches to the PC.
- On USB, interfaces 0 to 2 mimic a genuine Speed Editor, so Resolve sees it as usual. BuildId is the build read from the SE (or the override in config.h).
- Every key and jog movement goes through the engine (see [engine.md](engine.md)). Mapped outputs go to the Remapper interface (keyboard, mouse, media), or to Resolve when the target is a Speed Editor key. Unmapped input is passed to Resolve when the active layer allows passthrough.
- LEDs combine the state Resolve asks for with the overlay from the mappings.
- Feature reports requested by Resolve (authentication, version) are relayed live to the SE.
- The config is edited over WebHID (report 100) or with the CLI on the serial port, applied immediately in RAM, and saved to /config.bin.
