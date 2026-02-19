/**
 * @file rotary_encoder.h
 * @brief Rotary encoder interface with debouncing and direction detection
 * 
 * Handles reading a 5-pin rotary encoder module (CLK, DT, SW, VCC, GND)
 * Provides position tracking and button state
 */

#ifndef ROTARY_ENCODER_H
#define ROTARY_ENCODER_H

#include <stdint.h>
#include <stdbool.h>

/**
 * @brief Rotary encoder state structure
 */
typedef struct {
    int32_t position;           // Current encoder position
    int32_t last_position;      // Previous position (for change detection)
    bool button_pressed;        // Encoder button state
    bool button_just_pressed;   // Button state change flag
    uint32_t last_change_time;  // Timestamp of last position change
} rotary_encoder_t;

/**
 * @brief Initialize the rotary encoder
 * 
 * Sets up GPIO pins and interrupt handlers
 * 
 * @param encoder Pointer to encoder state structure
 * @param clk_pin GPIO pin for CLK signal
 * @param dt_pin GPIO pin for DT signal  
 * @param sw_pin GPIO pin for button
 * @return 0 on success, -1 on error
 */
int rotary_encoder_init(rotary_encoder_t *encoder, int clk_pin, int dt_pin, int sw_pin);

/**
 * @brief Get current encoder position
 * 
 * @param encoder Pointer to encoder state
 * @return Current position value
 */
int32_t rotary_encoder_get_position(rotary_encoder_t *encoder);

/**
 * @brief Check if encoder position has changed
 * 
 * @param encoder Pointer to encoder state
 * @return true if position changed since last check
 */
bool rotary_encoder_has_changed(rotary_encoder_t *encoder);

/**
 * @brief Reset encoder position to zero
 * 
 * @param encoder Pointer to encoder state
 */
void rotary_encoder_reset(rotary_encoder_t *encoder);

/**
 * @brief Set encoder position to specific value
 * 
 * @param encoder Pointer to encoder state
 * @param position New position value
 */
void rotary_encoder_set_position(rotary_encoder_t *encoder, int32_t position);

/**
 * @brief Check if encoder button is pressed
 * 
 * @param encoder Pointer to encoder state
 * @return true if button is currently pressed
 */
bool rotary_encoder_button_pressed(rotary_encoder_t *encoder);

/**
 * @brief Check if button was just pressed (edge detection)
 * 
 * @param encoder Pointer to encoder state
 * @return true if button state changed from released to pressed
 */
bool rotary_encoder_button_just_pressed(rotary_encoder_t *encoder);

/**
 * @brief Update encoder state (call periodically or in interrupt)
 * 
 * @param encoder Pointer to encoder state
 */
void rotary_encoder_update(rotary_encoder_t *encoder);

#endif // ROTARY_ENCODER_H
