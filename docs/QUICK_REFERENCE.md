# Quick Reference Card

## GPIO Pin Summary

| Component | Pin | Type | Notes |
|-----------|-----|------|-------|
| Encoder CLK | GPIO 25 | Input | Interrupt enabled |
| Encoder DT | GPIO 26 | Input | |
| Encoder Button | GPIO 27 | Input | Optional |
| Deadman Switch | GPIO 32 | Input | **CRITICAL SAFETY** |
| Power Button | GPIO 33 | Input | |
| Status LED | GPIO 2 | Output | Built-in |

## LED Status Codes

| Pattern | Meaning | Action |
|---------|---------|--------|
| Fast blink (100ms) | Initializing | Wait |
| Medium blink (250ms) | Ready for pairing | Turn on board |
| Solid ON | Connected | Ready to ride |
| OFF | Error | Check serial |

## Serial Monitor Commands

### View real-time encoder values:
```
I (XXX) ENCODER: Encoder position: XX
```

### View throttle output:
```
I (XXX) THROTTLE: Throttle: enc_pos=XX, value=0xXX, deadman=X
```

### Check BLE connection:
```
I (XXX) BLE_WRAPPER: Connection status updated: CONNECTED
```

## Emergency Procedures

### Emergency Stop
1. **Release deadman switch immediately**
2. Motors will cut power instantly
3. Remote will show warning in serial

### Connection Lost
- Remote automatically stops throttle
- LED starts blinking
- Turn board off/on to reconnect

### System Reset
1. Press power button
2. Wait 2 seconds
3. Power cycle ESP32 via USB or battery

## Common Issues & Quick Fixes

| Issue | Quick Fix |
|-------|-----------|
| Board doesn't see remote | Power cycle both devices |
| Encoder not responding | Check CLK/DT connections |
| Throttle not working | Verify deadman switch is held |
| Connection drops | Check battery level |
| LED off | Check power connections |

## Throttle Value Reference

| Encoder Position | Throttle Byte | Direction |
|-----------------|---------------|-----------|
| -127 to -5 | 0x00 - 0x78 | Brake/Reverse |
| -5 to +5 | 0x80 | Neutral (deadzone) |
| +5 to +127 | 0x88 - 0xFF | Accelerate |

## BLE Protocol Quick Reference

### Services
- **Controls**: AFC05DA0-0CD4-11E6-A148-3E1D05DEFE78
- **Connectivity**: F4C4772C-0056-11E6-8D22-5E5517507C66

### Throttle Characteristic
- **UUID**: AFC0653E-0CD4-11E6-A148-3E1D05DEFE78
- **Properties**: Read, Notify
- **Data Format**: 4 bytes [low, high, status, flags]

## Build Commands

```bash
# Build
pio run

# Upload
pio run --target upload

# Monitor
pio device monitor

# Clean build
pio run --target clean

# All in one
pio run --target upload && pio device monitor
```

## File Locations

```
/app/
├── src/main.c              - Main application
├── include/config.h        - Pin & settings config
├── lib/boosted_ble/        - BLE protocol (Jonathan's code)
├── lib/encoder/            - Encoder & throttle logic
└── docs/                   - Documentation
```

## Configuration Values to Adjust

In `include/config.h`:

```c
#define THROTTLE_DEADZONE   5    // Neutral zone size
#define ENCODER_MIN_VALUE   -127 // Full brake
#define ENCODER_MAX_VALUE   127  // Full throttle
#define CONNECTION_TIMEOUT_MS 5000 // Safety timeout
```

## Safety Checklist

- [ ] Deadman switch tested and working
- [ ] Encoder rotation detected in both directions
- [ ] Emergency stop (release deadman) works
- [ ] Connection loss triggers emergency stop
- [ ] Battery voltage adequate (>3.5V)
- [ ] All connections secure and insulated
- [ ] Tested in safe environment
- [ ] Protective gear worn

## Contact & Support

- **Original Work**: Jonathan Chiu (@johnathanchiu)
- **Medium Article**: https://medium.com/@johnathanchiu1065/side-project-series-reverse-engineering-the-boosted-board-remote-ceda4c30a74a
- **GitHub**: https://github.com/johnathanchiu/boosted-project

---

**⚠️ DISCLAIMER**: Use at your own risk. Always test in safe environments. Wear protective gear.
