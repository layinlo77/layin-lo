# System Architecture Diagram

## High-Level System Overview

```
┌─────────────────────────────────────────────────────────────────┐
│                    BOOSTED BOARD REMOTE v2.0                     │
│                  (ESP32 WROOM-32 Based)                          │
└─────────────────────────────────────────────────────────────────┘

                         ┌─────────────┐
                         │   USER      │
                         │  INTERFACE  │
                         └──────┬──────┘
                                │
        ┌───────────────────────┼───────────────────────┐
        │                       │                       │
        ▼                       ▼                       ▼
┌──────────────┐       ┌──────────────┐       ┌──────────────┐
│   ROTARY     │       │   DEADMAN    │       │   POWER      │
│   ENCODER    │       │   SWITCH     │       │   BUTTON     │
│  (GPIO 25-27)│       │  (GPIO 32)   │       │  (GPIO 33)   │
└──────┬───────┘       └──────┬───────┘       └──────┬───────┘
       │                      │                       │
       │ ┌────────────────────┴───────────────────────┘
       │ │
       ▼ ▼
┌────────────────────────────────────────────────────────────┐
│                    ESP32 FIRMWARE                           │
│                                                             │
│  ┌─────────────┐  ┌──────────────┐  ┌─────────────────┐  │
│  │   ENCODER   │  │   THROTTLE   │  │   BLE STACK     │  │
│  │   TASK      │→ │  CONTROLLER  │→ │   (Jonathan's)  │  │
│  │  (10ms)     │  │  TASK (20ms) │  │                 │  │
│  └─────────────┘  └──────────────┘  └────────┬────────┘  │
│                                                │           │
│  ┌─────────────┐                              │           │
│  │  LED TASK   │                              │           │
│  │  (Status)   │                              │           │
│  └──────┬──────┘                              │           │
└─────────┼────────────────────────────────────┼───────────┘
          │                                     │
          ▼                                     ▼
   ┌─────────────┐                    ┌─────────────────┐
   │ STATUS LED  │                    │  BLE RADIO      │
   │  (GPIO 2)   │                    │  (2.4GHz)       │
   └─────────────┘                    └────────┬────────┘
                                                │
                                                │ BLE 4.2
                                                │ Encrypted
                                                ▼
                                       ┌─────────────────┐
                                       │ BOOSTED BOARD   │
                                       │  (ESC Control)  │
                                       └─────────────────┘
```

---

## Detailed Component Interaction

```
┌───────────────────────────────────────────────────────────────┐
│                      ROTARY ENCODER                            │
├───────────────────────────────────────────────────────────────┤
│                                                                │
│  ┌────┐    ┌────┐                                            │
│  │CLK │───▶│ISR │  Interrupt Service Routine                 │
│  └────┘    └─┬──┘  (Instant response to rotation)            │
│             │                                                 │
│  ┌────┐    ▼                                                 │
│  │ DT │  ┌──────────────┐                                    │
│  └─┬──┘  │  Direction   │  Clockwise: position++             │
│    │     │  Detection   │  Counter-CW: position--            │
│    └────▶│  Logic       │                                     │
│          └──────┬───────┘                                     │
│                 │                                             │
│                 ▼                                             │
│          ┌──────────────┐                                     │
│          │  Position    │  Range: -127 to +127               │
│          │  Tracking    │  Limited by min/max                │
│          └──────┬───────┘                                     │
│                 │                                             │
│                 └─────────────┐                               │
└───────────────────────────────┼───────────────────────────────┘
                                │
┌───────────────────────────────┼───────────────────────────────┐
│                   THROTTLE CONTROLLER                          │
├───────────────────────────────┼───────────────────────────────┤
│                               │                                │
│                               ▼                                │
│                    ┌────────────────────┐                     │
│  ┌──────────┐     │  Read Encoder Pos  │                     │
│  │ Deadman  │────▶│  Check Deadman     │                     │
│  │ Switch   │     │  Apply Safety      │                     │
│  └──────────┘     └──────────┬─────────┘                     │
│                               │                                │
│                               ▼                                │
│                    ┌────────────────────┐                     │
│                    │  Apply Deadzone    │                     │
│                    │  (-5 to +5 = 0)    │                     │
│                    └──────────┬─────────┘                     │
│                               │                                │
│                               ▼                                │
│                    ┌────────────────────┐                     │
│                    │  Map to 0-255      │                     │
│                    │  Throttle Value    │                     │
│                    └──────────┬─────────┘                     │
│                               │                                │
│                               ▼                                │
│                    ┌────────────────────┐                     │
│                    │  Format BLE Packet │                     │
│                    │  [low,high,st,flg] │                     │
│                    └──────────┬─────────┘                     │
│                               │                                │
│                               └───────────┐                    │
└───────────────────────────────────────────┼───────────────────┘
                                            │
┌───────────────────────────────────────────┼───────────────────┐
│                      BLE STACK                                 │
├───────────────────────────────────────────┼───────────────────┤
│                                           │                    │
│  ┌─────────────────────────────────────┐ │                    │
│  │      GATT Server (4 Services)       │ │                    │
│  ├─────────────────────────────────────┤ │                    │
│  │                                     │ │                    │
│  │  Controls Service (AFC05DA0...)    │ │                    │
│  │  ├─ Throttle Char (AFC0653E...)   │◀┘                    │
│  │  ├─ Trigger Char                   │                      │
│  │  └─ Other Control Chars            │                      │
│  │                                     │                      │
│  │  Connectivity Service (F4C4772C...)│                      │
│  │  Device Info Service               │                      │
│  │  OTAU Service                       │                      │
│  └─────────────────┬───────────────────┘                      │
│                    │                                           │
│                    ▼                                           │
│         ┌──────────────────────┐                              │
│         │  GAP (Advertising)   │                              │
│         │  - RPA_RANDOM addr   │                              │
│         │  - Service UUIDs     │                              │
│         │  - Device name       │                              │
│         └──────────┬───────────┘                              │
│                    │                                           │
│                    ▼                                           │
│         ┌──────────────────────┐                              │
│         │  Security Manager    │                              │
│         │  - Pairing           │                              │
│         │  - Bonding           │                              │
│         │  - Encryption        │                              │
│         └──────────┬───────────┘                              │
│                    │                                           │
│                    └────────────────┐                          │
└─────────────────────────────────────┼─────────────────────────┘
                                      │
                                      │ BLE Radio
                                      ▼
                            ┌──────────────────┐
                            │  BOOSTED BOARD   │
                            │                  │
                            │  ┌────────────┐ │
                            │  │ BLE Stack  │ │
                            │  └─────┬──────┘ │
                            │        │        │
                            │        ▼        │
                            │  ┌────────────┐ │
                            │  │    ESC     │ │
                            │  │  Control   │ │
                            │  └─────┬──────┘ │
                            │        │        │
                            │        ▼        │
                            │  ┌────────────┐ │
                            │  │   MOTORS   │ │
                            │  └────────────┘ │
                            └──────────────────┘
```

---

## Data Flow Diagram

```
USER INPUT ──┐
             │
             ▼
      ┌─────────────┐
      │   Rotate    │
      │   Encoder   │
      └──────┬──────┘
             │
             ▼
      ┌─────────────┐     ┌────────────┐
      │ Interrupt   │────▶│ Position   │
      │   Handler   │     │  Counter   │
      └─────────────┘     └──────┬─────┘
                                 │
                                 ▼
                          ┌─────────────┐
                          │  Encoder    │
                          │    Task     │
                          │  (10ms)     │
                          └──────┬──────┘
                                 │
                          ┌──────┴──────┐
                          │             │
                          ▼             ▼
                   ┌───────────┐  ┌──────────┐
                   │  Changed? │  │  Button? │
                   └─────┬─────┘  └────┬─────┘
                         │             │
                         ▼             ▼
                   ┌─────────────────────┐
                   │   Throttle Task     │
                   │     (20ms)          │
                   ├─────────────────────┤
                   │ 1. Read encoder pos │
                   │ 2. Check deadman    │
                   │ 3. Apply deadzone   │
                   │ 4. Map to throttle  │
                   │ 5. Format BLE data  │
                   └──────────┬──────────┘
                              │
                              ▼
                   ┌─────────────────────┐
                   │  BLE Send Indicate  │
                   └──────────┬──────────┘
                              │
                     Wireless │ (Encrypted)
                              │
                              ▼
                   ┌─────────────────────┐
                   │   Boosted Board     │
                   │   Receives Data     │
                   └──────────┬──────────┘
                              │
                              ▼
                   ┌─────────────────────┐
                   │   ESC Processes     │
                   │   Throttle Command  │
                   └──────────┬──────────┘
                              │
                              ▼
                   ┌─────────────────────┐
                   │  Motors Respond     │
                   │  (Accel/Brake)      │
                   └─────────────────────┘
```

---

## Safety System Architecture

```
┌────────────────────────────────────────────────────────────────┐
│                      SAFETY LAYERS                              │
├────────────────────────────────────────────────────────────────┤
│                                                                 │
│  Layer 1: Hardware                                              │
│  ┌──────────────────────────────────────────────────────┐     │
│  │  Deadman Switch (GPIO 32)                            │     │
│  │  - Active LOW (must pull to ground)                  │     │
│  │  - Directly wired, no software dependency            │     │
│  └──────────────────────────────────────────────────────┘     │
│                           │                                     │
│                           ▼                                     │
│  Layer 2: Firmware Logic                                        │
│  ┌──────────────────────────────────────────────────────┐     │
│  │  if (!deadman_pressed && DEADMAN_REQUIRED) {         │     │
│  │      throttle_enabled = false;                       │     │
│  │      throttle_value = NEUTRAL;                       │     │
│  │  }                                                    │     │
│  └──────────────────────────────────────────────────────┘     │
│                           │                                     │
│                           ▼                                     │
│  Layer 3: Connection Monitor                                    │
│  ┌──────────────────────────────────────────────────────┐     │
│  │  if (time_since_update > TIMEOUT) {                  │     │
│  │      emergency_stop();                               │     │
│  │  }                                                    │     │
│  └──────────────────────────────────────────────────────┘     │
│                           │                                     │
│                           ▼                                     │
│  Layer 4: Range Limiting                                        │
│  ┌──────────────────────────────────────────────────────┐     │
│  │  position = CLAMP(position, MIN, MAX);               │     │
│  │  throttle = CLAMP(throttle, 0, 255);                 │     │
│  └──────────────────────────────────────────────────────┘     │
│                           │                                     │
│                           ▼                                     │
│  Layer 5: Deadzone Protection                                   │
│  ┌──────────────────────────────────────────────────────┐     │
│  │  if (abs(position) < DEADZONE) {                     │     │
│  │      return NEUTRAL;                                 │     │
│  │  }                                                    │     │
│  └──────────────────────────────────────────────────────┘     │
│                                                                 │
│  ✅ All layers must pass for throttle to be active             │
│                                                                 │
└────────────────────────────────────────────────────────────────┘
```

---

## Power Distribution

```
┌────────────────────────────────────────────────────┐
│               POWER SYSTEM                          │
├────────────────────────────────────────────────────┤
│                                                     │
│  ┌──────────────┐                                  │
│  │  Li-Ion      │  3.7V nominal (3.0V - 4.2V)     │
│  │  Battery     │  2000-3000 mAh recommended       │
│  │  (18650)     │                                  │
│  └──────┬───────┘                                  │
│         │                                           │
│         ▼                                           │
│  ┌──────────────┐                                  │
│  │  Charging    │  USB-C / Micro-USB input         │
│  │  Module      │  (TP4056 or similar)             │
│  │  (TP4056)    │                                  │
│  └──────┬───────┘                                  │
│         │                                           │
│         ▼                                           │
│  ┌──────────────┐                                  │
│  │  Buck-Boost  │  3.7V → 5.0V conversion          │
│  │  Converter   │  (MT3608 or similar)             │
│  └──────┬───────┘                                  │
│         │                                           │
│         ├───────────┐                               │
│         │           │                               │
│         ▼           ▼                               │
│  ┌──────────┐  ┌────────────┐                     │
│  │  ESP32   │  │  Rotary    │                     │
│  │   VIN    │  │  Encoder   │                     │
│  │  (5V)    │  │   VCC      │                     │
│  └──────────┘  │  (3.3V)    │◀── ESP32 3V3 pin   │
│                └────────────┘                      │
│                                                     │
│  Current Draw:                                      │
│  - ESP32: ~80mA (BLE active)                       │
│  - Encoder: ~5mA                                   │
│  - LED: ~20mA                                      │
│  - Total: ~105mA                                   │
│                                                     │
│  Battery Life (2000mAh):                           │
│  2000mAh / 105mA ≈ 19 hours                        │
│  (Real-world: ~15 hours with losses)               │
│                                                     │
└────────────────────────────────────────────────────┘
```

---

## Task Scheduling (FreeRTOS)

```
Time (ms)  0    10   20   30   40   50   60   70   80   90   100
           |    |    |    |    |    |    |    |    |    |    |
Encoder    ●────●────●────●────●────●────●────●────●────●────●
Task       |                                                   |
(10ms)     └─── Read position, detect changes, check button ──┘

Throttle        ●─────────●─────────●─────────●─────────●
Task            |                                         |
(20ms)          └─ Update throttle, send BLE, check safety ─┘

LED                        ●───────────────────────────●
Task                       |                            |
(varies)                   └─── Update based on state ──┘

Main                             ●──────────────────────────●
Loop                             |                          |
(100ms)                          └─ Check power button, etc ─┘
```

---

## Memory Map (Approximate)

```
ESP32 WROOM-32 Memory Layout:

┌────────────────────────────────┐ 0x3FFF_FFFF
│                                │
│       DRAM (Data)              │ ~50KB used
│   - Global variables           │
│   - Task stacks                │
│   - Heap                       │
│                                │
├────────────────────────────────┤ 0x3FFE_0000
│                                │
│       IRAM (Instructions)      │ ~30KB used
│   - ISR handlers               │
│   - Time-critical code         │
│                                │
├────────────────────────────────┤ 0x4008_0000
│                                │
│       Flash (Program)          │ ~200KB used
│   - Main application           │
│   - BLE stack                  │
│   - FreeRTOS kernel            │
│   - Libraries                  │
│                                │
└────────────────────────────────┘ 0x0000_0000

Total Flash: 4MB (plenty of room for expansion)
Total RAM: 520KB (plenty for this application)
```

---

This architecture provides a robust, safe, and responsive custom remote control system for the Boosted Board!
