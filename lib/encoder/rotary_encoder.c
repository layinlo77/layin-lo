/**
 * @file rotary_encoder.c
 * @brief Implementation of rotary encoder with interrupt-based reading
 */

#include "rotary_encoder.h"
#include "config.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char *TAG = "ENCODER";

// Global encoder instance for ISR access
static rotary_encoder_t *g_encoder = NULL;
static int g_clk_pin = -1;
static int g_dt_pin = -1;
static int g_sw_pin = -1;

/**
 * @brief GPIO interrupt handler for encoder CLK pin
 */
static void IRAM_ATTR encoder_isr_handler(void* arg) {
    if (g_encoder == NULL) return;
    
    // Read both pins
    int clk_state = gpio_get_level(g_clk_pin);
    int dt_state = gpio_get_level(g_dt_pin);
    
    // Determine direction based on CLK/DT relationship
    if (clk_state == 0) { // CLK went LOW (falling edge)
        if (dt_state == 1) {
            // Clockwise rotation
            g_encoder->position++;
        } else {
            // Counter-clockwise rotation
            g_encoder->position--;
        }
        
        // Apply limits
        if (g_encoder->position > ENCODER_MAX_VALUE) {
            g_encoder->position = ENCODER_MAX_VALUE;
        } else if (g_encoder->position < ENCODER_MIN_VALUE) {
            g_encoder->position = ENCODER_MIN_VALUE;
        }
        
        g_encoder->last_change_time = xTaskGetTickCount();
    }
}

/**
 * @brief Initialize rotary encoder
 */
int rotary_encoder_init(rotary_encoder_t *encoder, int clk_pin, int dt_pin, int sw_pin) {
    if (encoder == NULL) {
        ESP_LOGE(TAG, "Encoder pointer is NULL");
        return -1;
    }
    
    // Initialize encoder state
    encoder->position = 0;
    encoder->last_position = 0;
    encoder->button_pressed = false;
    encoder->button_just_pressed = false;
    encoder->last_change_time = 0;
    
    // Store global references
    g_encoder = encoder;
    g_clk_pin = clk_pin;
    g_dt_pin = dt_pin;
    g_sw_pin = sw_pin;
    
    // Configure CLK pin (with interrupt)
    gpio_config_t clk_config = {
        .pin_bit_mask = (1ULL << clk_pin),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_ANYEDGE  // Trigger on both edges
    };
    gpio_config(&clk_config);
    
    // Configure DT pin (input only, no interrupt)
    gpio_config_t dt_config = {
        .pin_bit_mask = (1ULL << dt_pin),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&dt_config);
    
    // Configure SW (button) pin
    gpio_config_t sw_config = {
        .pin_bit_mask = (1ULL << sw_pin),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&sw_config);
    
    // Install GPIO ISR service
    gpio_install_isr_service(0);
    gpio_isr_handler_add(clk_pin, encoder_isr_handler, NULL);
    
    ESP_LOGI(TAG, "Rotary encoder initialized on pins CLK=%d, DT=%d, SW=%d", clk_pin, dt_pin, sw_pin);
    
    return 0;
}

/**
 * @brief Get current encoder position
 */
int32_t rotary_encoder_get_position(rotary_encoder_t *encoder) {
    return encoder->position;
}

/**
 * @brief Check if position has changed
 */
bool rotary_encoder_has_changed(rotary_encoder_t *encoder) {
    if (encoder->position != encoder->last_position) {
        encoder->last_position = encoder->position;
        return true;
    }
    return false;
}

/**
 * @brief Reset encoder position to zero
 */
void rotary_encoder_reset(rotary_encoder_t *encoder) {
    encoder->position = 0;
    encoder->last_position = 0;
}

/**
 * @brief Set encoder position
 */
void rotary_encoder_set_position(rotary_encoder_t *encoder, int32_t position) {
    encoder->position = position;
    encoder->last_position = position;
}

/**
 * @brief Check if button is pressed
 */
bool rotary_encoder_button_pressed(rotary_encoder_t *encoder) {
    return encoder->button_pressed;
}

/**
 * @brief Check if button was just pressed (edge detection)
 */
bool rotary_encoder_button_just_pressed(rotary_encoder_t *encoder) {
    bool result = encoder->button_just_pressed;
    encoder->button_just_pressed = false; // Clear flag after reading
    return result;
}

/**
 * @brief Update encoder state (call from main loop)
 */
void rotary_encoder_update(rotary_encoder_t *encoder) {
    // Read button state
    int button_state = gpio_get_level(g_sw_pin);
    bool currently_pressed = (button_state == 0); // Active LOW
    
    // Detect button edge
    if (currently_pressed && !encoder->button_pressed) {
        encoder->button_just_pressed = true;
    }
    
    encoder->button_pressed = currently_pressed;
}
