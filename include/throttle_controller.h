/**
 * @file throttle_controller.h
 * @brief Maps rotary encoder position to Boosted Board throttle values
 * 
 * Handles deadman switch safety and throttle value conversion
 */

#ifndef THROTTLE_CONTROLLER_H
#define THROTTLE_CONTROLLER_H

#include <stdint.h>
#include <stdbool.h>
#include "rotary_encoder.h"

/**
 * @brief Throttle state structure
 */
typedef struct {
    int32_t encoder_position;   // Current encoder position
    uint8_t throttle_value;     // Mapped throttle byte (0-255)
    bool deadman_active;        // Deadman switch state
    bool throttle_enabled;      // Overall throttle enable
    uint32_t last_update_time;  // Timestamp of last update
} throttle_state_t;

/**
 * @brief Initialize throttle controller
 * 
 * @param state Pointer to throttle state structure
 */
void throttle_controller_init(throttle_state_t *state);

/**
 * @brief Update throttle state from encoder and deadman switch
 * 
 * @param state Pointer to throttle state
 * @param encoder Pointer to encoder state
 * @param deadman_pressed Is deadman switch currently held?
 * @return true if throttle value changed
 */
bool throttle_controller_update(throttle_state_t *state, 
                                rotary_encoder_t *encoder, 
                                bool deadman_pressed);

/**
 * @brief Get current throttle byte array for BLE transmission
 * 
 * Formats throttle data according to Boosted Board protocol:
 * Byte 0: Throttle low byte
 * Byte 1: Throttle high byte  
 * Byte 2: Status flags
 * Byte 3: Additional flags
 * 
 * @param state Pointer to throttle state
 * @param buffer Output buffer (minimum 4 bytes)
 */
void throttle_controller_get_ble_data(throttle_state_t *state, uint8_t *buffer);

/**
 * @brief Map encoder position to throttle value
 * 
 * Applies deadzone, smoothing, and range mapping
 * 
 * @param encoder_pos Encoder position (-127 to +127)
 * @return Throttle value (0-255)
 */
uint8_t throttle_map_encoder_to_value(int32_t encoder_pos);

/**
 * @brief Emergency stop - immediately disable throttle
 * 
 * @param state Pointer to throttle state
 */
void throttle_controller_emergency_stop(throttle_state_t *state);

/**
 * @brief Check if throttle is safe to operate
 * 
 * @param state Pointer to throttle state
 * @return true if all safety conditions met
 */
bool throttle_controller_is_safe(throttle_state_t *state);

#endif // THROTTLE_CONTROLLER_H
