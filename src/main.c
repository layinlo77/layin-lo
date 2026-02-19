/**
 * @file main.c
 * @brief Main application for Boosted Board Custom Remote
 * 
 * Integrates:
 * - Jonathan Chiu's BLE protocol implementation
 * - Rotary encoder for throttle control
 * - Deadman switch safety system
 * - Status LED indicators
 * 
 * @author Based on work by Jonathan Chiu
 * @date 2025
 */

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_log.h"
#include "driver/gpio.h"
#include "nvs_flash.h"

// Project headers
#include "config.h"
#include "rotary_encoder.h"
#include "throttle_controller.h"
#include "boosted_remote.h"

static const char *TAG = "MAIN";

// Global state
static rotary_encoder_t g_encoder;
static throttle_state_t g_throttle;
static bool g_ble_connected = false;
static bool g_system_ready = false;

// Task handles
static TaskHandle_t encoder_task_handle = NULL;
static TaskHandle_t throttle_task_handle = NULL;
static TaskHandle_t led_task_handle = NULL;

/**
 * @brief Initialize GPIO pins for deadman switch, power button, LED
 */
static void init_gpio(void) {
    // Configure deadman switch pin
    gpio_config_t deadman_config = {
        .pin_bit_mask = (1ULL << DEADMAN_SWITCH_PIN),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&deadman_config);
    
    // Configure power button pin
    gpio_config_t power_config = {
        .pin_bit_mask = (1ULL << POWER_BUTTON_PIN),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&power_config);
    
    // Configure status LED pin
    gpio_config_t led_config = {
        .pin_bit_mask = (1ULL << STATUS_LED_PIN),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&led_config);
    
    ESP_LOGI(TAG, "GPIO initialized");
}

/**
 * @brief Check if deadman switch is pressed
 */
static inline bool is_deadman_pressed(void) {
    return (gpio_get_level(DEADMAN_SWITCH_PIN) == 0); // Active LOW
}

/**
 * @brief Check if power button is pressed
 */
static inline bool is_power_button_pressed(void) {
    return (gpio_get_level(POWER_BUTTON_PIN) == 0); // Active LOW
}

/**
 * @brief Task to monitor encoder and update position
 */
static void encoder_task(void *pvParameters) {
    ESP_LOGI(TAG, "Encoder task started");
    
    while (1) {
        // Update encoder state
        rotary_encoder_update(&g_encoder);
        
        // Log position changes if debug enabled
        if (DEBUG_ENCODER_VALUES && rotary_encoder_has_changed(&g_encoder)) {
            int32_t pos = rotary_encoder_get_position(&g_encoder);
            ESP_LOGI(TAG, "Encoder position: %ld", pos);
        }
        
        // Check encoder button
        if (rotary_encoder_button_just_pressed(&g_encoder)) {
            ESP_LOGI(TAG, "Encoder button pressed - future feature");
            // Could be used for mode switching, cruise control, etc.
        }
        
        vTaskDelay(pdMS_TO_TICKS(10)); // 10ms update rate
    }
}

/**
 * @brief Task to update throttle from encoder and deadman switch
 */
static void throttle_task(void *pvParameters) {
    ESP_LOGI(TAG, "Throttle task started");
    
    uint8_t throttle_data[4] = {0};
    
    while (1) {
        // Check deadman switch state
        bool deadman = is_deadman_pressed();
        
        // Update throttle controller
        bool changed = throttle_controller_update(&g_throttle, &g_encoder, deadman);
        
        // If connected and throttle changed, send BLE update
        if (g_ble_connected && changed) {
            throttle_controller_get_ble_data(&g_throttle, throttle_data);
            
            // Send via BLE (integrated with Jonathan's code)
            boosted_remote_send_throttle(throttle_data);
            
            if (DEBUG_THROTTLE_VALUES) {
                ESP_LOGI(TAG, "Sent throttle: %02X %02X %02X %02X", 
                         throttle_data[0], throttle_data[1], 
                         throttle_data[2], throttle_data[3]);
            }
        }
        
        // Safety check
        if (!throttle_controller_is_safe(&g_throttle)) {
            throttle_controller_emergency_stop(&g_throttle);
        }
        
        vTaskDelay(pdMS_TO_TICKS(20)); // 20ms update rate = 50Hz
    }
}

/**
 * @brief Task to handle status LED
 * 
 * LED patterns:
 * - Fast blink: Waiting for pairing
 * - Slow blink: Paired, not connected
 * - Solid: Connected and ready
 * - Off: System error
 */
static void led_task(void *pvParameters) {
    ESP_LOGI(TAG, "LED task started");
    
    int blink_rate_ms = 500; // Default blink rate
    bool led_state = false;
    
    while (1) {
        if (!g_system_ready) {
            // Fast blink - system initializing
            blink_rate_ms = 100;
        } else if (!g_ble_connected) {
            // Medium blink - waiting for connection
            blink_rate_ms = 250;
        } else {
            // Solid on - connected
            gpio_set_level(STATUS_LED_PIN, 1);
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }
        
        // Toggle LED
        led_state = !led_state;
        gpio_set_level(STATUS_LED_PIN, led_state);
        vTaskDelay(pdMS_TO_TICKS(blink_rate_ms));
    }
}

/**
 * @brief BLE connection status callback
 */
void ble_connection_status_callback(bool connected) {
    g_ble_connected = connected;
    
    if (connected) {
        ESP_LOGI(TAG, "✅ BLE CONNECTED to Boosted Board");
    } else {
        ESP_LOGW(TAG, "⚠️  BLE DISCONNECTED from Boosted Board");
        // Emergency stop on disconnect
        throttle_controller_emergency_stop(&g_throttle);
    }
}

/**
 * @brief Main application entry point
 */
void app_main(void) {
    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, "Boosted Board Custom Remote Starting...");
    ESP_LOGI(TAG, "Based on Jonathan Chiu's Reverse Engineering");
    ESP_LOGI(TAG, "========================================");
    
    // Initialize NVS (required for BLE)
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    ESP_LOGI(TAG, "✅ NVS initialized");
    
    // Initialize GPIO
    init_gpio();
    ESP_LOGI(TAG, "✅ GPIO initialized");
    
    // Initialize rotary encoder
    if (rotary_encoder_init(&g_encoder, ENCODER_CLK_PIN, ENCODER_DT_PIN, ENCODER_SW_PIN) != 0) {
        ESP_LOGE(TAG, "❌ Failed to initialize encoder");
        return;
    }
    ESP_LOGI(TAG, "✅ Rotary encoder initialized");
    
    // Initialize throttle controller
    throttle_controller_init(&g_throttle);
    ESP_LOGI(TAG, "✅ Throttle controller initialized");
    
    // Initialize BLE (Jonathan's implementation)
    boosted_remote_init(ble_connection_status_callback);
    ESP_LOGI(TAG, "✅ BLE stack initialized");
    
    g_system_ready = true;
    
    // Create FreeRTOS tasks
    xTaskCreate(encoder_task, "encoder_task", 4096, NULL, 5, &encoder_task_handle);
    xTaskCreate(throttle_task, "throttle_task", 4096, NULL, 5, &throttle_task_handle);
    xTaskCreate(led_task, "led_task", 2048, NULL, 3, &led_task_handle);
    
    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, "✅ System Ready!");
    ESP_LOGI(TAG, "Waiting for Boosted Board pairing...");
    ESP_LOGI(TAG, "========================================");
    
    // Main loop - monitor power button for shutdown
    while (1) {
        if (is_power_button_pressed()) {
            ESP_LOGI(TAG, "Power button pressed - shutting down");
            throttle_controller_emergency_stop(&g_throttle);
            vTaskDelay(pdMS_TO_TICKS(1000));
            // In a real implementation, this would power down the system
        }
        
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
