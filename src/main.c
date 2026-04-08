/**
 * @file main.c
 * @brief Main application for Boosted Board Custom Remote
 *
 * Single entry point (app_main). Integrates:
 * - Jonathan Chiu's BLE protocol (via wrapper)
 * - Rotary encoder for throttle/brake control
 * - Deadman switch safety system
 * - Status LED indicator
 */

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "driver/gpio.h"
#include "nvs_flash.h"

#include "config.h"
#include "rotary_encoder.h"
#include "throttle_controller.h"
#include "boosted_remote.h"

static const char *TAG = "MAIN";

// Global state
static rotary_encoder_t g_encoder;
static throttle_state_t g_throttle;
static volatile bool g_ble_connected = false;
static volatile bool g_system_ready = false;

// ========================================
// GPIO setup for deadman, power, LED
// ========================================
static void init_gpio(void) {
    gpio_config_t deadman_config = {
        .pin_bit_mask = (1ULL << DEADMAN_SWITCH_PIN),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&deadman_config);

    gpio_config_t power_config = {
        .pin_bit_mask = (1ULL << POWER_BUTTON_PIN),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&power_config);

    gpio_config_t led_config = {
        .pin_bit_mask = (1ULL << STATUS_LED_PIN),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&led_config);
}

static inline bool is_deadman_pressed(void) {
    return (gpio_get_level(DEADMAN_SWITCH_PIN) == 0); // Active LOW
}

// ========================================
// BLE connection callback
// ========================================
static void ble_connection_callback(bool connected) {
    g_ble_connected = connected;
    if (connected) {
        ESP_LOGI(TAG, "BLE CONNECTED to Boosted Board");
    } else {
        ESP_LOGW(TAG, "BLE DISCONNECTED");
        throttle_controller_emergency_stop(&g_throttle);
    }
}

// ========================================
// FreeRTOS Tasks
// ========================================

/**
 * Encoder polling task - reads encoder position at 100Hz
 */
static void encoder_task(void *pvParameters) {
    ESP_LOGI(TAG, "Encoder task started");
    while (1) {
        rotary_encoder_update(&g_encoder);

        if (DEBUG_ENCODER_VALUES && rotary_encoder_has_changed(&g_encoder)) {
            ESP_LOGI(TAG, "Encoder pos: %ld", (long)rotary_encoder_get_position(&g_encoder));
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

/**
 * Throttle task - maps encoder to throttle bytes, sends via BLE at 50Hz
 */
static void throttle_task(void *pvParameters) {
    ESP_LOGI(TAG, "Throttle task started");
    uint8_t throttle_data[4] = {0};

    while (1) {
        bool deadman = is_deadman_pressed();

        // Update trigger characteristic so board knows deadman state
        boosted_remote_update_trigger(deadman);

        // Compute new throttle value
        bool changed = throttle_controller_update(&g_throttle, &g_encoder, deadman);

        // Send BLE update only when connected and value changed
        if (g_ble_connected && changed) {
            throttle_controller_get_ble_data(&g_throttle, throttle_data);
            boosted_remote_send_throttle(throttle_data);

            if (DEBUG_THROTTLE_VALUES) {
                ESP_LOGI(TAG, "TX throttle: %02X %02X %02X %02X",
                         throttle_data[0], throttle_data[1],
                         throttle_data[2], throttle_data[3]);
            }
        }

        // Safety: e-stop if deadman released while throttle active
        if (!throttle_controller_is_safe(&g_throttle)) {
            throttle_controller_emergency_stop(&g_throttle);
            if (g_ble_connected) {
                // Send neutral throttle immediately
                throttle_controller_get_ble_data(&g_throttle, throttle_data);
                boosted_remote_send_throttle(throttle_data);
            }
        }

        vTaskDelay(pdMS_TO_TICKS(20)); // 50Hz
    }
}

/**
 * LED status task
 * Fast blink  = initializing
 * Medium blink = ready, waiting for board
 * Solid        = connected
 */
static void led_task(void *pvParameters) {
    bool led_state = false;

    while (1) {
        int delay_ms;
        if (!g_system_ready) {
            delay_ms = 100;   // fast blink
        } else if (!g_ble_connected) {
            delay_ms = 250;   // medium blink
        } else {
            gpio_set_level(STATUS_LED_PIN, 1);
            vTaskDelay(pdMS_TO_TICKS(500));
            continue;
        }
        led_state = !led_state;
        gpio_set_level(STATUS_LED_PIN, led_state);
        vTaskDelay(pdMS_TO_TICKS(delay_ms));
    }
}

// ========================================
// Entry point
// ========================================
void app_main(void) {
    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, " Boosted Board Custom Remote v1.0");
    ESP_LOGI(TAG, " Based on Jonathan Chiu's BLE Protocol");
    ESP_LOGI(TAG, "========================================");

    // 1. Initialize NVS (required for BLE bonding storage)
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    ESP_LOGI(TAG, "NVS initialized");

    // 2. Initialize GPIO (deadman, power button, LED)
    init_gpio();
    ESP_LOGI(TAG, "GPIO initialized");

    // 3. Initialize rotary encoder
    if (rotary_encoder_init(&g_encoder, ENCODER_CLK_PIN, ENCODER_DT_PIN, ENCODER_SW_PIN) != 0) {
        ESP_LOGE(TAG, "Encoder init FAILED");
        return;
    }
    ESP_LOGI(TAG, "Rotary encoder initialized");

    // 4. Initialize throttle controller
    throttle_controller_init(&g_throttle);
    ESP_LOGI(TAG, "Throttle controller initialized");

    // 5. Initialize BLE (all GATT services, advertising)
    boosted_remote_init(ble_connection_callback);
    ESP_LOGI(TAG, "BLE stack initialized");

    g_system_ready = true;

    // 6. Launch FreeRTOS tasks
    xTaskCreate(encoder_task,  "encoder",  4096, NULL, 5, NULL);
    xTaskCreate(throttle_task, "throttle", 4096, NULL, 5, NULL);
    xTaskCreate(led_task,      "led",      2048, NULL, 3, NULL);

    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, " System Ready - Waiting for board...");
    ESP_LOGI(TAG, "========================================");

    // Main loop: monitor power button
    while (1) {
        if (gpio_get_level(POWER_BUTTON_PIN) == 0) { // Active LOW
            ESP_LOGI(TAG, "Power button pressed");
            throttle_controller_emergency_stop(&g_throttle);
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
