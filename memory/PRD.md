# PRD - Boosted Board Custom ESP32 Remote

## Problem Statement
Replace the original Boosted Board remote control with a custom-built one using an ESP32 WROOM-32 microcontroller. The custom remote uses a rotary encoder (instead of the original hall sensor) for throttle/brake control, a deadman switch for safety, and communicates with the Boosted Board via BLE using Jonathan Chiu's reverse-engineered protocol.

## User Persona
DIY electric skateboard enthusiast who wants a custom remote for their Boosted Board, either as a replacement or modification.

## Core Requirements
1. BLE pairing with Boosted Board using the reverse-engineered GATT server protocol
2. Rotary encoder for throttle (CW) and brake (CCW) control
3. Deadman switch - must be held for any throttle/brake to work
4. Power button for on/off
5. Status LED for connection state feedback
6. PlatformIO project format for VS Code development

## Hardware
- ESP32 WROOM-32 dev board
- 5-pin rotary encoder (CLK, DT, SW, VCC, GND)
- Momentary buttons (deadman switch, power button)
- 3.7V Li-Ion battery + charging module + buck-boost converter
- 220 ohm resistor + LED (or use built-in GPIO2 LED)

## Architecture
```
/app/
├── platformio.ini          # ESP32 build config
├── include/
│   ├── config.h            # Pin definitions, constants
│   ├── boosted_remote.h    # BLE public API + types
│   ├── rotary_encoder.h    # Encoder API
│   └── throttle_controller.h
├── lib/
│   ├── boosted_ble/
│   │   ├── boosted_remote.c        # Jonathan Chiu's BLE GATT server (modified)
│   │   └── boosted_remote_wrapper.c # Clean API wrapper
│   └── encoder/
│       ├── rotary_encoder.c        # HW interrupt-based encoder
│       └── throttle_controller.c   # Encoder->throttle mapping + safety
├── src/
│   └── main.c              # Single app_main() entry point
└── docs/
    ├── BUILD_GUIDE.md
    ├── wiring_diagram.md
    ├── ARCHITECTURE.md
    ├── PROJECT_STATUS.md
    └── QUICK_REFERENCE.md
```

## What's Implemented
- [x] PlatformIO ESP32 project structure (Feb 2026)
- [x] BLE GATT server with all 4 profiles (Controls, Connectivity, DevInfo, OTAU)
- [x] Rotary encoder driver with hardware interrupts
- [x] Throttle controller with deadzone, brake, and safety
- [x] Deadman switch integration (GPIO + trigger characteristic)
- [x] Status LED task
- [x] Connection/disconnection handling with auto re-advertising
- [x] Emergency stop on disconnect or deadman release
- [x] Fixed all compilation/linkage issues (dual app_main, static extern, triple BLE init)
- [x] Comprehensive documentation (build guide, wiring, architecture)

## Backlog
### P0 (When user tests on hardware)
- [ ] Resolve any PlatformIO compilation errors on user's local machine
- [ ] Debug BLE pairing if initial connection fails

### P1 (Tuning)
- [ ] Tune encoder sensitivity and debounce timing
- [ ] Calibrate throttle-to-BLE byte mapping with real board response
- [ ] Verify trigger characteristic values match board expectations

### P2 (Future Features)
- [ ] Battery voltage monitoring / low-battery cutoff
- [ ] Deep sleep / power management
- [ ] OLED display for speed/battery/mode
- [ ] Mode switching via encoder button (speed limits)
- [ ] Cruise control
- [ ] 3D printed enclosure design
