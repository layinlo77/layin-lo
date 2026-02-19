/**
 * @file config.h
 * @brief Hardware pin definitions and configuration for Boosted Board Custom Remote
 * 
 * Pin assignments for ESP32 WROOM-32
 */

#ifndef CONFIG_H
#define CONFIG_H

// ========================================
// ROTARY ENCODER PINS
// ========================================
#define ENCODER_CLK_PIN     25  // S1 - Clock signal
#define ENCODER_DT_PIN      26  // S2 - Data signal  
#define ENCODER_SW_PIN      27  // KEY - Push button

// ========================================
// SAFETY SWITCHES
// ========================================
#define DEADMAN_SWITCH_PIN  32  // Must be held for throttle to work
#define POWER_BUTTON_PIN    33  // Power on/off

// ========================================
// STATUS INDICATORS
// ========================================
#define STATUS_LED_PIN      2   // Built-in LED (GPIO2 on most ESP32 boards)

// ========================================
// ENCODER CONFIGURATION
// ========================================
#define ENCODER_DEBOUNCE_MS 5   // Debounce delay in milliseconds
#define ENCODER_MIN_VALUE   -127 // Minimum encoder position (full brake)
#define ENCODER_MAX_VALUE   127  // Maximum encoder position (full throttle)

// ========================================
// THROTTLE MAPPING
// ========================================
#define THROTTLE_CENTER     0    // Neutral position
#define THROTTLE_DEADZONE   5    // ±5 counts around center = no movement
#define THROTTLE_MIN        0x00 // Minimum throttle byte value
#define THROTTLE_MAX        0xFF // Maximum throttle byte value

// ========================================
// SAFETY CONFIGURATION
// ========================================
#define DEADMAN_REQUIRED    true  // Require deadman switch for operation
#define CONNECTION_TIMEOUT_MS 5000 // Auto-stop if no BLE response for 5 seconds

// ========================================
// BLE CONFIGURATION
// ========================================
#define DEVICE_NAME_PREFIX  "BoostedRmt"
#define BLE_MTU_SIZE        23
#define PAIRING_TIMEOUT_MS  30000 // 30 seconds to pair

// ========================================
// DEBUG CONFIGURATION
// ========================================
#define DEBUG_SERIAL_ENABLED true
#define DEBUG_ENCODER_VALUES true
#define DEBUG_THROTTLE_VALUES true
#define DEBUG_BLE_EVENTS     true

#endif // CONFIG_H
