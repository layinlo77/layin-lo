# Build & Setup Guide

## Prerequisites

### Software Requirements
1. **Visual Studio Code** with PlatformIO extension
2. **ESP-IDF** (v4.4 or later) - Will be installed automatically by PlatformIO
3. **USB to Serial drivers** for ESP32

### Hardware Requirements
- ESP32 WROOM-32 development board
- USB cable (USB-A to Micro-USB or USB-C depending on your board)
- All components listed in wiring_diagram.md

---

## Step 1: Install Development Environment

### Option A: VS Code with PlatformIO (Recommended)

1. **Install VS Code**
   ```bash
   # Download from https://code.visualstudio.com/
   ```

2. **Install PlatformIO Extension**
   - Open VS Code
   - Go to Extensions (Ctrl+Shift+X)
   - Search for "PlatformIO IDE"
   - Click Install
   - Restart VS Code

3. **Verify Installation**
   - PlatformIO icon should appear in the left sidebar
   - Click it to open PlatformIO Home

### Option B: ESP-IDF Native (Advanced)

```bash
# Clone ESP-IDF
git clone --recursive https://github.com/espressif/esp-idf.git
cd esp-idf
git checkout v4.4.6

# Install prerequisites
./install.sh

# Setup environment
. ./export.sh
```

---

## Step 2: Clone/Open Project

```bash
cd /app

# Project structure should look like:
# /app/
# ├── platformio.ini
# ├── src/
# │   └── main.c
# ├── include/
# │   ├── config.h
# │   ├── boosted_remote.h
# │   ├── rotary_encoder.h
# │   └── throttle_controller.h
# └── lib/
#     ├── boosted_ble/
#     └── encoder/
```

---

## Step 3: Build the Project

### Using PlatformIO

1. **Open Project in VS Code**
   ```
   File > Open Folder > Navigate to /app
   ```

2. **Build**
   - Click PlatformIO icon in left sidebar
   - Under "PROJECT TASKS" > "esp32dev"
   - Click "Build"
   
   Or use terminal:
   ```bash
   pio run
   ```

3. **Expected Output**
   ```
   Building .pio/build/esp32dev/firmware.bin
   RAM:   [==        ]  XX.X% (used XXXXX bytes)
   Flash: [====      ]  XX.X% (used XXXXX bytes)
   ========================= [SUCCESS] =========================
   ```

### Using ESP-IDF Native

```bash
cd /app
idf.py set-target esp32
idf.py build
```

---

## Step 4: Configure Serial Port

### Find Your ESP32 Port

**Linux/Mac:**
```bash
ls /dev/tty.* # Mac
ls /dev/ttyUSB* # Linux
# Usually: /dev/ttyUSB0 or /dev/tty.usbserial-XXXX
```

**Windows:**
```
Device Manager > Ports (COM & LPT)
# Look for: COM3, COM4, etc.
```

### Set Port in PlatformIO

Edit `platformio.ini`:
```ini
[env:esp32dev]
...
upload_port = /dev/ttyUSB0  # Change to your port
monitor_port = /dev/ttyUSB0
```

---

## Step 5: Flash Firmware to ESP32

### Using PlatformIO

1. **Connect ESP32 via USB**

2. **Upload**
   - PlatformIO sidebar > "Upload"
   
   Or terminal:
   ```bash
   pio run --target upload
   ```

3. **Monitor Serial Output**
   ```bash
   pio device monitor
   ```

### Using ESP-IDF Native

```bash
idf.py -p /dev/ttyUSB0 flash monitor
```

---

## Step 6: First Boot & Verification

### Expected Serial Output

```
========================================
Boosted Board Custom Remote Starting...
Based on Jonathan Chiu's Reverse Engineering
========================================
I (XXX) MAIN: ✅ NVS initialized
I (XXX) MAIN: ✅ GPIO initialized
I (XXX) ENCODER: Rotary encoder initialized on pins CLK=25, DT=26, SW=27
I (XXX) MAIN: ✅ Rotary encoder initialized
I (XXX) THROTTLE: Throttle controller initialized
I (XXX) MAIN: ✅ Throttle controller initialized
I (XXX) BLE_WRAPPER: Initializing Boosted Remote BLE stack
I (XXX) MAIN: ✅ BLE stack initialized
========================================
✅ System Ready!
Waiting for Boosted Board pairing...
========================================
```

### LED Behavior
- **Fast blink (100ms)**: System initializing
- **Medium blink (250ms)**: Ready, waiting for Boosted Board
- **Solid ON**: Connected to board

---

## Step 7: Pairing with Boosted Board

1. **Power ON your custom remote**
   - LED should start blinking

2. **Turn ON your Boosted Board**
   - Board automatically scans for remotes

3. **Wait for pairing**
   - Serial monitor will show connection progress
   - LED will become solid when connected

4. **Test throttle**
   - Hold deadman switch
   - Rotate encoder
   - Board motors should respond

### Pairing Troubleshooting

**Board doesn't see remote:**
- Check BLE is broadcasting (serial output shows advertising)
- Ensure board is in pairing mode (fresh power on)
- Try power cycling both devices

**Pairing fails:**
- Check serial output for error messages
- Verify BLE address type is RPA_RANDOM
- Ensure all services/characteristics are registered

**Connection drops immediately:**
- Check descriptor implementation
- Verify throttle characteristic notifications enabled
- Monitor serial for encryption errors

---

## Step 8: Testing & Calibration

### Encoder Test
```bash
# Rotate encoder, watch serial output:
I (XXX) ENCODER: Encoder position: 1
I (XXX) ENCODER: Encoder position: 2
I (XXX) ENCODER: Encoder position: 3
```

### Throttle Test (Safe Environment!)
```bash
# Hold deadman switch, rotate encoder:
I (XXX) THROTTLE: Throttle: enc_pos=10, value=0x9A, deadman=1
I (XXX) THROTTLE: Sent throttle: 03 14 02 00
```

### Deadman Switch Test
```bash
# Release deadman switch while rotating:
W (XXX) THROTTLE: Deadman released - throttle disabled
```

---

## Debugging Tips

### Serial Monitor Not Working
```bash
# Check baud rate (should be 115200)
pio device monitor -b 115200

# Or with ESP-IDF:
idf.py monitor -p /dev/ttyUSB0 -b 115200
```

### Enable Verbose Debug Output

Edit `platformio.ini`:
```ini
build_flags = 
    -DCORE_DEBUG_LEVEL=5  # Verbose debug
```

Rebuild and upload.

### View All BLE Events

In `config.h`, ensure:
```c
#define DEBUG_BLE_EVENTS true
```

### Memory Issues

```bash
# Check memory usage
pio run --target size

# If running low, reduce buffer sizes in code
```

---

## Common Build Errors

### "No module named 'serial'"
```bash
pip install pyserial
```

### "xtensa-esp32-elf-gcc: not found"
```bash
# PlatformIO should auto-install
# Manual fix:
pio platform install espressif32
```

### "Permission denied: /dev/ttyUSB0"
```bash
# Linux: Add user to dialout group
sudo usermod -a -G dialout $USER
# Logout and login again
```

---

## Next Steps

Once your remote is working:

1. **Fine-tune throttle mapping** in `throttle_controller.c`
2. **Adjust deadzone** in `config.h`
3. **Add additional features**:
   - Cruise control (encoder button)
   - Mode switching (speed limits)
   - Battery monitoring
   - OLED display for speed/battery

4. **Design and 3D print enclosure**
5. **Test in controlled environment**
6. **Gradually increase testing complexity**

---

## Safety Reminders

⚠️ **ALWAYS** test in a safe, controlled environment first
⚠️ **NEVER** test in traffic or crowded areas
⚠️ **WEAR** protective gear during all tests
⚠️ **VERIFY** deadman switch functionality before each use
⚠️ **CHECK** battery connections and charge levels

---

## Support & Resources

- **Jonathan Chiu's Article**: https://medium.com/@johnathanchiu1065/side-project-series-reverse-engineering-the-boosted-board-remote-ceda4c30a74a
- **GitHub Repository**: https://github.com/johnathanchiu/boosted-project
- **ESP-IDF Documentation**: https://docs.espressif.com/projects/esp-idf/en/latest/
- **PlatformIO Docs**: https://docs.platformio.org/

---

Happy Building! 🛹⚡
