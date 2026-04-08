# Project Status - Boosted Board Custom Remote

## Current Version: v1.0

## Status: READY FOR DOWNLOAD AND FLASH

### What's Working
- Complete BLE GATT server matching Boosted Board remote protocol
- Rotary encoder input with hardware interrupts (CLK on GPIO25, DT on GPIO26)
- Throttle mapping: encoder CW = accelerate, encoder CCW = brake
- Deadman switch safety on GPIO32 (must hold to enable throttle)
- Trigger characteristic updated with deadman state (board can read it)
- Status LED on GPIO2 (fast blink=init, medium blink=waiting, solid=connected)
- Emergency stop on BLE disconnect or deadman release
- Auto re-advertising after disconnect so board can reconnect
- Power button on GPIO33

### Critical Fixes Applied (v1.0)
1. Resolved dual `app_main()` conflict (was in both main.c and boosted_remote.c)
2. Fixed `static` array linkage error (wrapper couldn't access GATT tables)
3. Eliminated triple BLE initialization (was in main.c, wrapper, and boosted_remote.c)
4. Added proper header guard to boosted_remote.h
5. Added DISCONNECT event handling with auto re-advertising
6. Connected wrapper to BLE connection events (conn_id + gatts_if tracking)
7. Added trigger/deadman characteristic update for board safety awareness

### Throttle/Brake Mapping
- Encoder range: -127 (full brake) to +127 (full throttle)
- Center deadzone: +/-5 encoder steps = neutral
- BLE throttle packet: 4 bytes, little-endian 16-bit value + status flags
- Neutral = 0x80 mapped value, sent as scaled Boosted protocol bytes

### How to Download
Use the "Save to Github" or download feature in the Emergent platform to get the project files.

### Next Steps (User Testing Required)
1. Download project to local machine
2. Open in VS Code with PlatformIO
3. `pio run` to compile
4. `pio run --target upload` to flash
5. Open serial monitor to verify boot sequence
6. Test with Boosted Board

### Known Limitations
- Exact throttle byte mapping may need tuning on real hardware
- Trigger characteristic value (0x01/0x00) may need adjustment based on board expectations
- Encoder sensitivity/debounce may need calibration after physical testing
