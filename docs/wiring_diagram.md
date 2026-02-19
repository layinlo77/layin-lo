# Wiring Diagram - Boosted Board Custom Remote

## ESP32 WROOM-32 Pin Assignments

### Power Connections
```
3.7V Li-Ion Battery (+)
  |
  v
[Charging Module]
  |
  v
[Buck-Boost Converter] (3.7V -> 5V)
  |
  +---- VIN  (ESP32 5V input)
  +---- GND
```

### Rotary Encoder Module (5-pin)
```
Encoder Pin    Wire Color    ESP32 Pin    Notes
-------------------------------------------------------
VCC            Red           3.3V         Power supply
GND            Black         GND          Ground
S1 (CLK)       Green         GPIO 25      Clock signal
S2 (DT)        Blue          GPIO 26      Data signal
KEY (Button)   Yellow        GPIO 27      Push button (optional)
```

### Safety Switches
```
Switch Type         Wire          ESP32 Pin    Pull-up
-------------------------------------------------------
Deadman Switch      Brown         GPIO 32      Internal
Power Button        White         GPIO 33      Internal

Note: All switches are active LOW (press = GND)
```

### Status LED
```
LED Pin     ESP32 Pin    Resistor    Notes
-------------------------------------------------------
Anode (+)   GPIO 2       220Ω        Built-in LED on most boards
Cathode (-)  GND         -           Ground
```

## Physical Layout Suggestion

```
                    TOP VIEW
    +---------------------------------+
    |                                 |
    |     [Rotary Encoder]            |
    |           (Thumb)               |
    |                                 |
    |                                 |
    |  [Deadman    [Power]            |
    |   Switch]    Button             |
    |   (Index)   (Side)              |
    |                                 |
    |                                 |
    |        [ESP32 Board]            |
    |        [Li-Ion Battery]         |
    |        [Buck-Boost]             |
    |                                 |
    |  [Status LED]                   |
    |  (Front edge)                   |
    |                                 |
    +---------------------------------+
```

## Assembly Notes

### 1. Encoder Mounting
- Mount encoder at the top for thumb operation
- Ensure smooth rotation without wobble
- Add small knob for better grip

### 2. Deadman Switch
- Position for natural index finger reach
- Must be comfortable to hold continuously
- Consider a momentary tactile switch

### 3. Power System
- Use 18650 Li-Ion battery (3.7V, 2000-3000mAh)
- Include charging port access
- Add low battery indicator if possible

### 4. Enclosure
- 3D print custom case
- Ensure proper ventilation for ESP32
- Waterproof recommended (e-skate use)

### 5. Wire Management
- Use JST connectors for easy assembly/disassembly
- Color-code wires as per diagram
- Keep wires as short as possible to reduce interference

## Testing Checklist

- [ ] Verify all power connections (no shorts!)
- [ ] Test encoder rotation detection
- [ ] Test encoder button press
- [ ] Test deadman switch (throttle only works when held)
- [ ] Test power button
- [ ] Verify LED blink patterns
- [ ] Test BLE pairing with board
- [ ] Test throttle response
- [ ] Test emergency stop (release deadman)
- [ ] Test reconnection after power cycle

## Safety Warnings

⚠️ **CRITICAL**: Always test deadman switch before first ride!
⚠️ **CRITICAL**: Test in a safe environment away from traffic
⚠️ Wear protective gear during all tests
⚠️ Check battery polarity before connecting
⚠️ Ensure proper insulation of all connections
