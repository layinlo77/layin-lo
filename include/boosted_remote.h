/**
 * @file boosted_remote.h
 * @brief Public API for Boosted Board BLE protocol
 * 
 * Based on Jonathan Chiu's reverse engineering of the Boosted Board remote.
 * This header exposes only the public types and functions needed by the
 * custom remote integration (wrapper, main.c). All internal BLE event
 * handlers and GATT structures remain private to boosted_remote.c.
 */

#ifndef BOOSTED_REMOTE_H
#define BOOSTED_REMOTE_H

#include <stdint.h>
#include <stdbool.h>
#include "esp_gatts_api.h"

// ========================================
// Profile / Service IDs (needed by wrapper)
// ========================================
#define NUM_PROFILES 4
#define PROFILE_CONTROLS_APP_ID 0
#define PROFILE_CONNECTIVITY_APP_ID 1
#define PROFILE_DEVICE_INFO_APP_ID 2
#define PROFILE_OTAU_APP_ID 3

// Controls characteristic IDs
#define CONTROLS_PROFILE_NUM_CHARS 4
#define GATTS_CONTROLS_NUM_HANDLE 10
#define PROFILE_CONTROLS_THROTTLE_ID 0
#define PROFILE_CONTROLS_TRIGGER_ID 1
#define PROFILE_CONTROLS_CHAR1_ID 2
#define PROFILE_CONTROLS_CHAR2_ID 3

// Connectivity
#define CONNECTIVITY_PROFILE_NUM_CHARS 6
#define GATTS_CONNECTIVITY_NUM_HANDLE 18
#define PROFILE_CONNECTIVITY_CHAR1_ID 0
#define PROFILE_CONNECTIVITY_CHAR2_ID 1
#define PROFILE_CONNECTIVITY_CHAR3_ID 2
#define PROFILE_CONNECTIVITY_CHAR4_ID 3
#define PROFILE_CONNECTIVITY_CHAR5_ID 4
#define PROFILE_CONNECTIVITY_CHAR6_ID 5

// Device info
#define DEVICE_INFO_PROFILE_NUM_CHARS 6
#define GATTS_DEVICE_INFO_NUM_HANDLE 15
#define PROFILE_DEVICE_INFO_CHAR_MODEL_NUM_STR_ID 0
#define PROFILE_DEVICE_INFO_CHAR_SERIAL_NUM_STR_ID 1
#define PROFILE_DEVICE_INFO_CHAR_HW_REVISION_STR_ID 2
#define PROFILE_DEVICE_INFO_CHAR_FW_REVISION_STR_ID 3
#define PROFILE_DEVICE_INFO_CHAR_MANUFACTURER_NAME_STR_ID 4
#define PROFILE_DEVICE_INFO_CHAR_PNP_ID 5

// OTAU
#define OTAU_PROFILE_NUM_CHARS 4
#define GATTS_OTAU_NUM_HANDLE 10
#define PROFILE_OTAU_CHAR1_ID 0
#define PROFILE_OTAU_CHAR2_ID 1
#define PROFILE_OTAU_CHAR3_ID 2
#define PROFILE_OTAU_CHAR4_ID 3

// ========================================
// Structures needed by wrapper for extern access
// ========================================
typedef struct {
    esp_attr_value_t *char_val;
    esp_bt_uuid_t descr_uuid;
} gatts_char_descr;

struct gatts_char_profile {
    uint16_t char_handle;
    esp_bt_uuid_t char_uuid;
    esp_gatt_perm_t perm;
    esp_gatt_char_prop_t property;
    esp_attr_value_t *char_val;
    gatts_char_descr *descr;
};

struct gatts_profile_inst {
    esp_gatts_cb_t gatts_cb;
    uint16_t gatts_if;
    uint16_t app_id;
    uint16_t service_handle;
    esp_gatt_srvc_id_t service_id;
};

// ========================================
// Callback type for connection events
// ========================================
typedef void (*ble_connection_cb_t)(bool connected, uint16_t conn_id, esp_gatt_if_t gatts_if);

// ========================================
// Public API
// ========================================

/**
 * @brief Initialize the entire BLE stack and register all GATT services.
 *        This replaces the original app_main() from Jonathan Chiu's code.
 *        Call this AFTER nvs_flash_init().
 */
void boosted_ble_init(void);

/**
 * @brief Register a callback for BLE connection/disconnection events
 * @param cb Callback function
 */
void boosted_ble_set_connection_callback(ble_connection_cb_t cb);

// ========================================
// Wrapper-level public API (defined in boosted_remote_wrapper.c)
// ========================================

/**
 * @brief Initialize BLE stack and Boosted Board protocol
 * @param connection_callback Called when connection status changes
 */
void boosted_remote_init(void (*connection_callback)(bool connected));

/**
 * @brief Send throttle data to connected Boosted Board
 * @param throttle_data 4-byte array containing throttle values
 * @return 0 on success, -1 on error
 */
int boosted_remote_send_throttle(uint8_t *throttle_data);

/**
 * @brief Update the trigger/deadman characteristic value
 * @param active true if deadman is held, false if released
 */
void boosted_remote_update_trigger(bool active);

/**
 * @brief Check if currently connected to a Boosted Board
 * @return true if connected, false otherwise
 */
bool boosted_remote_is_connected(void);

// ========================================
// Extern access to GATT tables (from boosted_remote.c)
// ========================================
extern struct gatts_char_profile gl_controls_svc_char_profile_tab[CONTROLS_PROFILE_NUM_CHARS];
extern struct gatts_profile_inst gl_profile_tab[NUM_PROFILES];

#endif // BOOSTED_REMOTE_H
