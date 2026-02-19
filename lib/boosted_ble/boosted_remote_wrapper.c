/**
 * @file boosted_remote_wrapper.c
 * @brief Integration wrapper for Jonathan Chiu's BLE implementation
 * 
 * This file provides a simplified API to integrate the Boosted Board
 * BLE protocol with the custom remote hardware
 */

#include "boosted_remote.h"
#include "esp_log.h"
#include <stdbool.h>

static const char *TAG = "BLE_WRAPPER";

// Global state
static bool g_is_connected = false;
static uint16_t g_conn_id = 0;
static esp_gatt_if_t g_gatts_if = ESP_GATT_IF_NONE;
static uint16_t g_throttle_handle = 0;

// Connection callback
static void (*g_connection_callback)(bool connected) = NULL;

// External references from boosted_remote.c
extern struct gatts_profile_inst gl_profile_tab[NUM_PROFILES];
extern struct gatts_char_profile gl_controls_svc_char_profile_tab[CONTROLS_PROFILE_NUM_CHARS];

/**
 * @brief Initialize BLE stack and Boosted Board protocol
 */
void boosted_remote_init(void (*connection_callback)(bool connected)) {
    ESP_LOGI(TAG, "Initializing Boosted Remote BLE stack");
    
    // Store callback
    g_connection_callback = connection_callback;
    
    // Initialize Bluetooth
    ESP_ERROR_CHECK(esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT));
    
    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    esp_err_t ret = esp_bt_controller_init(&bt_cfg);
    if (ret) {
        ESP_LOGE(TAG, "Initialize controller failed: %s", esp_err_to_name(ret));
        return;
    }
    
    ret = esp_bt_controller_enable(ESP_BT_MODE_BLE);
    if (ret) {
        ESP_LOGE(TAG, "Enable controller failed: %s", esp_err_to_name(ret));
        return;
    }
    
    ret = esp_bluedroid_init();
    if (ret) {
        ESP_LOGE(TAG, "Init bluedroid failed: %s", esp_err_to_name(ret));
        return;
    }
    
    ret = esp_bluedroid_enable();
    if (ret) {
        ESP_LOGE(TAG, "Enable bluedroid failed: %s", esp_err_to_name(ret));
        return;
    }
    
    ESP_LOGI(TAG, "BLE stack initialized successfully");
    
    // The actual GATT server setup is in boosted_remote.c
    // We just need to hook into the connection events
}

/**
 * @brief Send throttle data to connected board
 */
int boosted_remote_send_throttle(uint8_t *throttle_data) {
    if (!g_is_connected) {
        ESP_LOGW(TAG, "Cannot send throttle - not connected");
        return -1;
    }
    
    if (g_throttle_handle == 0) {
        // Get throttle characteristic handle from profile
        g_throttle_handle = gl_controls_svc_char_profile_tab[PROFILE_CONTROLS_THROTTLE_ID].char_handle;
        
        if (g_throttle_handle == 0) {
            ESP_LOGE(TAG, "Throttle characteristic handle not found");
            return -1;
        }
    }
    
    // Send indication with throttle data
    esp_err_t ret = esp_ble_gatts_send_indicate(
        g_gatts_if,
        g_conn_id,
        g_throttle_handle,
        4,  // 4 bytes of throttle data
        throttle_data,
        false  // Don't wait for confirmation
    );
    
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to send throttle indication: %s", esp_err_to_name(ret));
        return -1;
    }
    
    return 0;
}

/**
 * @brief Check connection status
 */
bool boosted_remote_is_connected(void) {
    return g_is_connected;
}

/**
 * @brief Update connection status (called from BLE event handlers)
 */
void boosted_remote_update_connection_status(bool connected, uint16_t conn_id, esp_gatt_if_t gatts_if) {
    g_is_connected = connected;
    g_conn_id = conn_id;
    g_gatts_if = gatts_if;
    
    ESP_LOGI(TAG, "Connection status updated: %s", connected ? "CONNECTED" : "DISCONNECTED");
    
    // Call application callback if registered
    if (g_connection_callback != NULL) {
        g_connection_callback(connected);
    }
}
