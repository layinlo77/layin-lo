/**
 * @file boosted_remote_wrapper.c
 * @brief Integration wrapper for the Boosted Board BLE protocol
 *
 * Provides a clean API for main.c to:
 *  - Initialize BLE
 *  - Track connection state
 *  - Send throttle data
 *  - Update deadman/trigger state
 */

#include "boosted_remote.h"
#include "esp_log.h"
#include "esp_gatts_api.h"
#include <stdbool.h>
#include <string.h>

static const char *TAG = "BLE_WRAPPER";

// Connection state
static bool g_is_connected = false;
static uint16_t g_conn_id = 0;
static esp_gatt_if_t g_gatts_if = ESP_GATT_IF_NONE;

// Application-level callback (simple bool)
static void (*g_app_connection_callback)(bool connected) = NULL;

/**
 * @brief Internal callback from boosted_remote.c connection events
 */
static void internal_connection_callback(bool connected, uint16_t conn_id, esp_gatt_if_t gatts_if) {
    g_is_connected = connected;
    g_conn_id = conn_id;
    g_gatts_if = gatts_if;

    ESP_LOGI(TAG, "Connection status: %s (conn_id=%d)", connected ? "CONNECTED" : "DISCONNECTED", conn_id);

    // Forward to application callback
    if (g_app_connection_callback) {
        g_app_connection_callback(connected);
    }
}

/**
 * @brief Initialize BLE stack and Boosted Board protocol
 */
void boosted_remote_init(void (*connection_callback)(bool connected)) {
    ESP_LOGI(TAG, "Initializing Boosted Remote");

    g_app_connection_callback = connection_callback;

    // Register our connection tracking callback
    boosted_ble_set_connection_callback(internal_connection_callback);

    // Initialize the full BLE GATT server (all services, characteristics, advertising)
    boosted_ble_init();

    ESP_LOGI(TAG, "Boosted Remote BLE initialized");
}

/**
 * @brief Send throttle data to connected board via BLE notification
 */
int boosted_remote_send_throttle(uint8_t *throttle_data) {
    if (!g_is_connected) {
        return -1;
    }

    uint16_t throttle_handle = gl_controls_svc_char_profile_tab[PROFILE_CONTROLS_THROTTLE_ID].char_handle;
    if (throttle_handle == 0) {
        ESP_LOGE(TAG, "Throttle characteristic handle not ready");
        return -1;
    }

    // Update the local attribute value so reads also return current data
    esp_ble_gatts_set_attr_value(throttle_handle, 4, throttle_data);

    // Send notification to the board
    esp_err_t ret = esp_ble_gatts_send_indicate(
        g_gatts_if,
        g_conn_id,
        throttle_handle,
        4,
        throttle_data,
        false  // notification (not indication)
    );

    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to send throttle: %s", esp_err_to_name(ret));
        return -1;
    }

    return 0;
}

/**
 * @brief Update the trigger/deadman characteristic value
 *
 * The Boosted Board reads this characteristic to know if the
 * rider's deadman switch (trigger grip) is held.
 */
void boosted_remote_update_trigger(bool active) {
    uint16_t trigger_handle = gl_controls_svc_char_profile_tab[PROFILE_CONTROLS_TRIGGER_ID].char_handle;
    if (trigger_handle == 0) {
        return;  // Not registered yet
    }

    uint8_t trigger_val[2] = { active ? 0x01 : 0x00, 0x00 };
    esp_ble_gatts_set_attr_value(trigger_handle, sizeof(trigger_val), trigger_val);
}

/**
 * @brief Check connection status
 */
bool boosted_remote_is_connected(void) {
    return g_is_connected;
}
