/**
 * @file throttle_controller.c
 * @brief Implementation of throttle mapping and safety logic
 */

#include "throttle_controller.h"
#include "config.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include <string.h>

static const char *TAG = "THROTTLE";

/**
 * @brief Initialize throttle controller
 */
void throttle_controller_init(throttle_state_t *state) {
    memset(state, 0, sizeof(throttle_state_t));
    state->throttle_enabled = false;
    state->deadman_active = false;
    state->throttle_value = 0;
    state->encoder_position = 0;
    
    ESP_LOGI(TAG, "Throttle controller initialized");
}

/**
 * @brief Map encoder position to throttle value with deadzone
 */
uint8_t throttle_map_encoder_to_value(int32_t encoder_pos) {
    // Apply deadzone around center
    if (encoder_pos > -THROTTLE_DEADZONE && encoder_pos < THROTTLE_DEADZONE) {
        return 0x80; // Center position (neutral)
    }
    
    // Map encoder range to throttle range
    // Encoder: -127 to +127
    // Throttle: 0x00 to 0xFF (0-255)
    
    // Remove deadzone offset
    int32_t adjusted_pos = encoder_pos;
    if (encoder_pos > 0) {
        adjusted_pos -= THROTTLE_DEADZONE;
    } else if (encoder_pos < 0) {
        adjusted_pos += THROTTLE_DEADZONE;
    }
    
    // Scale to 0-255 range
    int32_t throttle = ((adjusted_pos + 127) * 255) / 254;
    
    // Clamp to valid range
    if (throttle < 0) throttle = 0;
    if (throttle > 255) throttle = 255;
    
    return (uint8_t)throttle;
}

/**
 * @brief Update throttle state
 */
bool throttle_controller_update(throttle_state_t *state, 
                                rotary_encoder_t *encoder, 
                                bool deadman_pressed) {
    // Store previous throttle value
    uint8_t prev_throttle = state->throttle_value;
    
    // Update deadman state
    state->deadman_active = deadman_pressed;
    
    // Check if throttle should be enabled
    if (DEADMAN_REQUIRED && !deadman_pressed) {
        // Deadman not pressed - force throttle to neutral
        state->throttle_enabled = false;
        state->throttle_value = 0x80; // Neutral
        state->encoder_position = 0;
        
        if (DEBUG_THROTTLE_VALUES && prev_throttle != state->throttle_value) {
            ESP_LOGW(TAG, "Deadman released - throttle disabled");
        }
    } else {
        // Deadman pressed or not required - enable throttle
        state->throttle_enabled = true;
        state->encoder_position = rotary_encoder_get_position(encoder);
        state->throttle_value = throttle_map_encoder_to_value(state->encoder_position);
    }
    
    state->last_update_time = xTaskGetTickCount();
    
    // Return true if throttle value changed
    bool changed = (state->throttle_value != prev_throttle);
    
    if (changed && DEBUG_THROTTLE_VALUES) {
        ESP_LOGI(TAG, "Throttle: enc_pos=%ld, value=0x%02X, deadman=%d", 
                 state->encoder_position, state->throttle_value, state->deadman_active);
    }
    
    return changed;
}

/**
 * @brief Get BLE throttle data packet
 * 
 * Format based on Jonathan Chiu's reverse engineering:
 * Byte 0-1: Throttle value (16-bit, but we use simplified 8-bit)
 * Byte 2: Status flags
 * Byte 3: Additional flags
 */
void throttle_controller_get_ble_data(throttle_state_t *state, uint8_t *buffer) {
    if (!state->throttle_enabled) {
        // Send neutral position
        buffer[0] = 0x00;
        buffer[1] = 0x00;
        buffer[2] = 0x00;
        buffer[3] = 0x00;
    } else {
        // Send actual throttle value
        // The Boosted Board expects a specific format
        // From Jonathan's research: {0x03, 0x14, 0x02, 0x00} is max throttle
        
        // Simple mapping: scale our 0-255 value to Boosted's format
        uint16_t scaled_throttle = (state->throttle_value * 0x0314) / 255;
        
        buffer[0] = (scaled_throttle & 0xFF);        // Low byte
        buffer[1] = ((scaled_throttle >> 8) & 0xFF); // High byte
        buffer[2] = 0x02;  // Status flag (from Jonathan's code)
        buffer[3] = 0x00;  // Additional flags
    }
}

/**
 * @brief Emergency stop
 */
void throttle_controller_emergency_stop(throttle_state_t *state) {
    state->throttle_enabled = false;
    state->throttle_value = 0x80; // Neutral
    state->encoder_position = 0;
    ESP_LOGW(TAG, "EMERGENCY STOP ACTIVATED");
}

/**
 * @brief Check if throttle is safe
 */
bool throttle_controller_is_safe(throttle_state_t *state) {
    // Check deadman requirement
    if (DEADMAN_REQUIRED && !state->deadman_active) {
        return false;
    }
    
    // Check for stale data (connection timeout)
    uint32_t current_time = xTaskGetTickCount();
    uint32_t time_since_update = current_time - state->last_update_time;
    
    if (time_since_update > pdMS_TO_TICKS(CONNECTION_TIMEOUT_MS)) {
        ESP_LOGW(TAG, "Connection timeout detected");
        return false;
    }
    
    return true;
}
