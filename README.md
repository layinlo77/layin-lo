# Boosted Board Custom Remote Firmware

🛹 **ESP32-based replacement for Boosted Board remote control using a rotary encoder**

Based on [Jonathan Chiu's reverse-engineered Boosted Board BLE protocol](https://github.com/johnathanchiu/boosted-project)

---

## 🔧 Hardware Requirements

### Main Components
- **ESP32 WROOM-32** microcontroller
- **Rotary Encoder Module** (5-pin: VCC, KEY, S1/CLK, S2/DT, GND)
- **Deadman Switch Button** (safety feature)
- **Power Button/Switch**
- **3.7V Lithium Battery** with charging module
- **Buck-Boost Converter** (3.7V → 5V DC)

---

## 📌 Pin Connections

### Rotary Encoder
```
Rotary Encoder    →  ESP32 Pin
─────────────────────────────
VCC               →  3.3V
GND               →  GND
S1 (CLK)          →  GPIO 25
S2 (DT)           →  GPIO 26
KEY (Button)      →  GPIO 27
```

### Safety Switches
```
Button Type       →  ESP32 Pin
─────────────────────────────
Deadman Switch    →  GPIO 32 (must be held for throttle to work)
Power Button      →  GPIO 33
Status LED        →  GPIO 2 (built-in)
```

### Power Supply
```
3.7V Li-Ion Battery → Charging Module → Buck-Boost Converter (5V) → ESP32 VIN
```

---

## 🚀 Quick Start

### 1. Install PlatformIO
```bash
# Via VSCode
# Install the PlatformIO IDE extension from VSCode marketplace

# Or via CLI
pip install platformio
```

### 2. Clone and Build
```bash
cd /app
pio run
```

### 3. Upload to ESP32
```bash
# Connect ESP32 via USB
pio run --target upload

# Monitor serial output
pio device monitor
```

### 4. Pairing with Boosted Board
1. **Power on the ESP32 remote**
2. **Put your Boosted Board in pairing mode** (turn on board)
3. **Board will automatically discover and pair** with the custom remote
4. **Status LED will blink** during pairing, solid when connected
5. **Test throttle**: Rotate encoder while holding deadman switch

---

## 🎮 Usage

### Controls
- **Rotate Encoder Clockwise** → Accelerate
- **Rotate Encoder Counter-Clockwise** → Brake/Reverse
- **Hold Deadman Switch** → Enable throttle (safety feature)
- **Release Deadman Switch** → Immediately cuts power (safety)
- **Press Encoder Button (KEY)** → Mode switch (future feature)

### Safety Features
- ✅ **Deadman switch required** for motor activation
- ✅ **Automatic throttle cutoff** on connection loss
- ✅ **Center position detection** for neutral state
- ✅ **Debounced encoder** to prevent false readings

---

## 📡 BLE Protocol Details

Based on Jonathan Chiu's reverse engineering:

### Key Service UUIDs
```c
Controls Service:     AFC05DA0-0CD4-11E6-A148-3E1D05DEFE78
Throttle Char:        AFC0653E-0CD4-11E6-A148-3E1D05DEFE78
Connectivity Service: F4C4772C-0056-11E6-8D22-5E5517507C66
```

### Throttle Data Format
```c
uint8_t throttle_data[4] = {throttle_low, throttle_high, status, flags};
```

### Address Type
- Must use **BLE_ADDR_TYPE_RPA_RANDOM** (Resolvable Random Private Address)
- Critical for board recognition

---

## 🛠️ Development

### Project Structure
```
/app/
├── platformio.ini          # PlatformIO configuration
├── src/
│   └── main.c              # Main application entry
├── include/
│   ├── boosted_remote.h    # BLE protocol definitions
│   ├── rotary_encoder.h    # Encoder interface
│   └── config.h            # Pin & config definitions
├── lib/
│   ├── boosted_ble/        # BLE implementation
│   └── encoder/            # Rotary encoder library
└── docs/
    └── wiring_diagram.md   # Hardware wiring guide
```

### Key Components
- **boosted_ble**: Jonathan's BLE pairing protocol
- **rotary_encoder**: Hardware abstraction for encoder
- **throttle_controller**: Maps encoder → throttle values
- **safety_manager**: Deadman switch & connection monitoring

---

## 🔍 Troubleshooting

### Board won't pair
- ✅ Check ESP32 is broadcasting (LED should blink)
- ✅ Verify board is in pairing mode
- ✅ Check BLE address type is set to RPA_RANDOM
- ✅ Monitor serial output for pairing errors

### Throttle not responding
- ✅ Ensure deadman switch is held down
- ✅ Check encoder wiring (CLK/DT pins)
- ✅ Verify encoder rotation detection in serial monitor

### Connection drops
- ✅ Check battery voltage (low battery = weak BLE)
- ✅ Reduce distance from board
- ✅ Check for BLE interference

---

## 📚 References

- [Jonathan Chiu's Medium Article](https://medium.com/@johnathanchiu1065/side-project-series-reverse-engineering-the-boosted-board-remote-ceda4c30a74a)
- [Boosted Project GitHub](https://github.com/johnathanchiu/boosted-project)
- [ESP-IDF BLE Documentation](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/bluetooth/bt_le.html)
- [Boosted Board Services Documentation](https://docs.google.com/document/d/1elPj-vNOmTOq7oeU73JZj5jzti-n7vpdX68a-TypZo0/edit)

---

## ⚠️ Disclaimer

**USE AT YOUR OWN RISK**

This is an experimental project. Always:
- ✅ Test in a safe, controlled environment
- ✅ Wear protective gear
- ✅ Ensure deadman switch is functioning
- ✅ Check local laws regarding modified electric vehicles

---

## 📝 License

MIT License - Based on Jonathan Chiu's work (also MIT licensed)

---

## 🤝 Credits

- **Jonathan Chiu** - Reverse engineering the BLE protocol
- **Boosted Board Community** - Testing and feedback
- **ESP32 Community** - Documentation and examples
