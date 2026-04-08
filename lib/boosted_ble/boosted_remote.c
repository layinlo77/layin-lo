/**
 * @file boosted_remote.c
 * @brief BLE GATT server implementing the Boosted Board remote protocol
 *
 * Based on Jonathan Chiu's reverse engineering.
 * Original app_main() renamed to boosted_ble_init() for integration
 * with the custom remote hardware (encoder, deadman switch, etc.).
 */

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "sdkconfig.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include "esp_system.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_bt.h"
#include "esp_gap_ble_api.h"
#include "esp_gatts_api.h"
#include "esp_gattc_api.h"
#include "esp_bt_defs.h"
#include "esp_bt_main.h"
#include "esp_gatt_common_api.h"
#include "esp_bt_device.h"
#include "esp_random.h"

#include "boosted_remote.h"

#define GATTS_TAG "BOOSTED_REMOTE"
#define DEVICE_NAME "BoostedRmt99AF11C6"

// ========================================
// Forward declarations of internal handlers
// ========================================
static void gatts_profile_connectivity_event_handler(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t *param);
static void gatts_profile_device_info_event_handler(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t *param);
static void gatts_profile_controls_event_handler(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t *param);
static void gatts_profile_otau_event_handler(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t *param);
static char *esp_auth_req_to_str(esp_ble_auth_req_t auth_req);

// ========================================
// Connection callback (set by wrapper)
// ========================================
static ble_connection_cb_t g_conn_callback = NULL;

void boosted_ble_set_connection_callback(ble_connection_cb_t cb) {
    g_conn_callback = cb;
}

// ========================================
// Advertising data
// ========================================
static uint8_t adv_config_done = 0;
#define adv_config_flag (1 << 0)
#define scan_rsp_config_flag (1 << 1)

static uint8_t raw_adv_data[] = {
    0x02, 0x01, 0x06,
    0x11, 0x06, 0x66, 0x7C, 0x50, 0x17, 0x55, 0x5E, 0x22, 0x8D, 0xE6, 0x11, 0x56, 0x00, 0x2C, 0x77, 0xC4, 0xF4,
    0x09, 0xFF, 0x02, 0x00, 0x03, 0x03, 0x02, 0xFF, 0xFF, 0xFF,
};
static uint8_t raw_scan_rsp_data[] = {
    0x08, 0xFF, 0x00, 0xC6, 0x11, 0xAF, 0x99, 0xFF, 0xFF,
    0x13, 0x09, 0x42, 0x6F, 0x6F, 0x73, 0x74, 0x65, 0x64, 0x52, 0x6D, 0x74, 0x39, 0x39, 0x41, 0x46, 0x31, 0x31, 0x43, 0x36,
};

// ========================================
// OTAU characteristic values
// ========================================
static uint8_t otau_char1_val[] = {0x01};
static esp_attr_value_t otau_char1_profile = {
    .attr_max_len = 0x01, .attr_len = sizeof(otau_char1_val), .attr_value = otau_char1_val,
};
static uint8_t otau_char3_val[] = {0x00};
static esp_attr_value_t otau_char3_profile = {
    .attr_max_len = 0x01, .attr_len = sizeof(otau_char3_val), .attr_value = otau_char3_val,
};
static uint8_t otau_char4_val[] = {0x07};
static esp_attr_value_t otau_char4_profile = {
    .attr_max_len = 0x01, .attr_len = sizeof(otau_char4_val), .attr_value = otau_char4_val,
};
static uint8_t otau_char3_descr_val[] = {0x00, 0x00};
static esp_attr_value_t otau_char3_descr_profile = {
    .attr_max_len = 0x02, .attr_len = sizeof(otau_char3_descr_val), .attr_value = otau_char3_descr_val,
};
static gatts_char_descr otau_char3_char_descr = {
    .char_val = &otau_char3_descr_profile,
    .descr_uuid = { .len = ESP_UUID_LEN_16, .uuid = { .uuid16 = ESP_GATT_UUID_CHAR_CLIENT_CONFIG } },
};

// ========================================
// Controls characteristic values
// ========================================
static uint8_t controls_throttle_val[] = {0x00, 0x00, 0x00, 0x00};
static esp_attr_value_t controls_throttle_char_profile = {
    .attr_max_len = 0x04, .attr_len = sizeof(controls_throttle_val), .attr_value = controls_throttle_val,
};
static uint8_t controls_trigger_val[] = {0x00, 0x00};
static esp_attr_value_t controls_trigger_char_profile = {
    .attr_max_len = 0x02, .attr_len = sizeof(controls_trigger_val), .attr_value = controls_trigger_val,
};
static uint8_t controls_char2_val[] = {0xF5, 0x02, 0x01, 0x00, 0x00, 0x00, 0xC0, 0x2F, 0x00, 0x00, 0xE3, 0x30, 0x00, 0x00};
static esp_attr_value_t controls_char2_profile = {
    .attr_max_len = 0x0E, .attr_len = sizeof(controls_char2_val), .attr_value = controls_char2_val,
};
static uint8_t throttle_char_descr_val[] = {0x00, 0x00};
static esp_attr_value_t throttle_char_descr_profile = {
    .attr_max_len = 0x02, .attr_len = sizeof(throttle_char_descr_val), .attr_value = throttle_char_descr_val,
};
static gatts_char_descr throttle_char_descr = {
    .char_val = &throttle_char_descr_profile,
    .descr_uuid = { .len = ESP_UUID_LEN_16, .uuid = { .uuid16 = ESP_GATT_UUID_CHAR_CLIENT_CONFIG } },
};

// ========================================
// Device info characteristic values
// ========================================
static uint8_t devinfo_model_num_val[] = {0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30};
static esp_attr_value_t devinfo_model_num_char_profile = {
    .attr_max_len = 0x08, .attr_len = sizeof(devinfo_model_num_val), .attr_value = devinfo_model_num_val,
};
static uint8_t devinfo_manufacturer_name_val[] = {0x42, 0x6F, 0x6F, 0x73, 0x74, 0x65, 0x64, 0x2C, 0x20, 0x49, 0x6E, 0x63, 0x2E};
static esp_attr_value_t devinfo_manufacturer_name_char_profile = {
    .attr_max_len = 0x0D, .attr_len = sizeof(devinfo_manufacturer_name_val), .attr_value = devinfo_manufacturer_name_val,
};
static uint8_t devinfo_serial_num_val[] = {0x39, 0x39, 0x41, 0x46, 0x31, 0x31, 0x43, 0x36};
static esp_attr_value_t devinfo_serial_num_char_profile = {
    .attr_max_len = 0x08, .attr_len = sizeof(devinfo_serial_num_val), .attr_value = devinfo_serial_num_val,
};
static uint8_t devinfo_hw_revision_val[] = {0x30, 0x31, 0x38, 0x39, 0x43, 0x37, 0x34, 0x31};
static esp_attr_value_t devinfo_hw_revision_char_profile = {
    .attr_max_len = 0x08, .attr_len = sizeof(devinfo_hw_revision_val), .attr_value = devinfo_hw_revision_val,
};
static uint8_t devinfo_fw_revision_val[] = {0x76, 0x32, 0x2E, 0x33, 0x2E, 0x33};
static esp_attr_value_t devinfo_fw_revision_char_profile = {
    .attr_max_len = 0x06, .attr_len = sizeof(devinfo_fw_revision_val), .attr_value = devinfo_fw_revision_val,
};
static uint8_t devinfo_pnp_val[] = {0x01, 0x00, 0x0A, 0x00, 0x4C, 0x01, 0x00, 0x01};
static esp_attr_value_t devinfo_pnp_char_profile = {
    .attr_max_len = 0x08, .attr_len = sizeof(devinfo_pnp_val), .attr_value = devinfo_pnp_val,
};
static uint8_t hw_revision_char_descr_val[] = {0x00, 0x00};
static esp_attr_value_t hw_revision_char_descr_profile = {
    .attr_max_len = 0x02, .attr_len = sizeof(hw_revision_char_descr_val), .attr_value = hw_revision_char_descr_val,
};
static gatts_char_descr hw_revision_char_descr = {
    .char_val = &hw_revision_char_descr_profile,
    .descr_uuid = { .len = ESP_UUID_LEN_16, .uuid = { .uuid16 = ESP_GATT_UUID_CHAR_CLIENT_CONFIG } },
};
static uint8_t serial_num_char_descr_val[] = {0x00, 0x00};
static esp_attr_value_t serial_num_char_descr_profile = {
    .attr_max_len = 0x02, .attr_len = sizeof(serial_num_char_descr_val), .attr_value = serial_num_char_descr_val,
};
static gatts_char_descr serial_num_char_descr = {
    .char_val = &serial_num_char_descr_profile,
    .descr_uuid = { .len = ESP_UUID_LEN_16, .uuid = { .uuid16 = ESP_GATT_UUID_CHAR_CLIENT_CONFIG } },
};

// ========================================
// Connectivity characteristic values
// ========================================
static uint8_t connectivity_char2_val[] = {0x42, 0x6F, 0x6F, 0x73, 0x74, 0x65, 0x64, 0x52, 0x6D, 0x74, 0x39, 0x39, 0x41, 0x46, 0x31, 0x31, 0x43, 0x36, 0x00};
static esp_attr_value_t connectivity_char2_profile = {
    .attr_max_len = 0x13, .attr_len = sizeof(connectivity_char2_val), .attr_value = connectivity_char2_val,
};
static uint8_t conn1_char_descr_val[] = {0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
static esp_attr_value_t conn1_char_descr_profile = {
    .attr_max_len = 0x07, .attr_len = sizeof(conn1_char_descr_val), .attr_value = conn1_char_descr_val,
};
static gatts_char_descr conn1_char_descr = {
    .char_val = &conn1_char_descr_profile,
    .descr_uuid = { .len = ESP_UUID_LEN_16, .uuid = { .uuid16 = ESP_GATT_UUID_CHAR_PRESENT_FORMAT } },
};
static uint8_t conn2_char_descr_val[] = {0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
static esp_attr_value_t conn2_char_descr_profile = {
    .attr_max_len = 0x07, .attr_len = sizeof(conn2_char_descr_val), .attr_value = conn2_char_descr_val,
};
static gatts_char_descr conn2_char_descr = {
    .char_val = &conn2_char_descr_profile,
    .descr_uuid = { .len = ESP_UUID_LEN_16, .uuid = { .uuid16 = ESP_GATT_UUID_CHAR_PRESENT_FORMAT } },
};
static uint8_t conn3_char_descr_val[] = {0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
static esp_attr_value_t conn3_char_descr_profile = {
    .attr_max_len = 0x07, .attr_len = sizeof(conn3_char_descr_val), .attr_value = conn3_char_descr_val,
};
static gatts_char_descr conn3_char_descr = {
    .char_val = &conn3_char_descr_profile,
    .descr_uuid = { .len = ESP_UUID_LEN_16, .uuid = { .uuid16 = ESP_GATT_UUID_CHAR_PRESENT_FORMAT } },
};
static uint8_t conn4_char_descr_val[] = {0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
static esp_attr_value_t conn4_char_descr_profile = {
    .attr_max_len = 0x07, .attr_len = sizeof(conn4_char_descr_val), .attr_value = conn4_char_descr_val,
};
static gatts_char_descr conn4_char_descr = {
    .char_val = &conn4_char_descr_profile,
    .descr_uuid = { .len = ESP_UUID_LEN_16, .uuid = { .uuid16 = ESP_GATT_UUID_CHAR_PRESENT_FORMAT } },
};
static uint8_t conn5_char_descr_val[] = {0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
static esp_attr_value_t conn5_char_descr_profile = {
    .attr_max_len = 0x07, .attr_len = sizeof(conn5_char_descr_val), .attr_value = conn5_char_descr_val,
};
static gatts_char_descr conn5_char_descr = {
    .char_val = &conn5_char_descr_profile,
    .descr_uuid = { .len = ESP_UUID_LEN_16, .uuid = { .uuid16 = ESP_GATT_UUID_CHAR_PRESENT_FORMAT } },
};

// ========================================
// Advertising params
// ========================================
static esp_ble_adv_params_t adv_params = {
    .adv_int_min = 0x20,
    .adv_int_max = 0x40,
    .adv_type = ADV_TYPE_IND,
    .own_addr_type = BLE_ADDR_TYPE_RPA_RANDOM,
    .channel_map = ADV_CHNL_ALL,
    .adv_filter_policy = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY,
};

// ========================================
// GATT Profile Tables (NOT static - accessed by wrapper via extern)
// ========================================
struct gatts_profile_inst gl_profile_tab[NUM_PROFILES] = {
    [PROFILE_CONTROLS_APP_ID] = {
        .gatts_cb = gatts_profile_controls_event_handler,
        .gatts_if = ESP_GATT_IF_NONE,
        .service_id = {
            .is_primary = true,
            .id = {
                .inst_id = 0x00,
                .uuid = { .len = ESP_UUID_LEN_128,
                    .uuid = { .uuid128 = {0x78, 0xFE, 0xDE, 0x05, 0x1D, 0x3E, 0x48, 0xA1, 0xE6, 0x11, 0xD4, 0x0C, 0xA0, 0x5D, 0xC0, 0xAF} } },
            },
        },
    },
    [PROFILE_CONNECTIVITY_APP_ID] = {
        .gatts_cb = gatts_profile_connectivity_event_handler,
        .gatts_if = ESP_GATT_IF_NONE,
        .service_id = {
            .is_primary = true,
            .id = {
                .inst_id = 0x00,
                .uuid = { .len = ESP_UUID_LEN_128,
                    .uuid = { .uuid128 = {0x66, 0x7C, 0x50, 0x17, 0x55, 0x5E, 0x22, 0x8D, 0xE6, 0x11, 0x56, 0x00, 0x2C, 0x77, 0xC4, 0xF4} } },
            },
        },
    },
    [PROFILE_DEVICE_INFO_APP_ID] = {
        .gatts_cb = gatts_profile_device_info_event_handler,
        .gatts_if = ESP_GATT_IF_NONE,
        .service_id = {
            .is_primary = true,
            .id = {
                .inst_id = 0x00,
                .uuid = { .len = ESP_UUID_LEN_16, .uuid = { .uuid16 = ESP_GATT_UUID_DEVICE_INFO_SVC } },
            },
        },
    },
    [PROFILE_OTAU_APP_ID] = {
        .gatts_cb = gatts_profile_otau_event_handler,
        .gatts_if = ESP_GATT_IF_NONE,
        .service_id = {
            .is_primary = true,
            .id = {
                .inst_id = 0x00,
                .uuid = { .len = ESP_UUID_LEN_128,
                    .uuid = { .uuid128 = {0xA5, 0xA5, 0x00, 0x5B, 0x02, 0x00, 0x23, 0x9B, 0xE1, 0x11, 0x02, 0xD1, 0x16, 0x10, 0x00, 0x00} } },
            },
        },
    },
};

// ========================================
// OTAU char profiles
// ========================================
static struct gatts_char_profile gl_otau_svc_char_profile_tab[OTAU_PROFILE_NUM_CHARS] = {
    [PROFILE_OTAU_CHAR1_ID] = {
        .char_uuid = { .len = ESP_UUID_LEN_128,
            .uuid = { .uuid128 = {0xA5, 0xA5, 0x00, 0x5B, 0x02, 0x00, 0x23, 0x9B, 0xE1, 0x11, 0x02, 0xD1, 0x13, 0x10, 0x00, 0x00} } },
        .char_val = &otau_char1_profile,
        .perm = ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE,
        .property = ESP_GATT_CHAR_PROP_BIT_WRITE | ESP_GATT_CHAR_PROP_BIT_READ,
    },
    [PROFILE_OTAU_CHAR2_ID] = {
        .char_uuid = { .len = ESP_UUID_LEN_128,
            .uuid = { .uuid128 = {0xA5, 0xA5, 0x00, 0x5B, 0x02, 0x00, 0x23, 0x9B, 0xE1, 0x11, 0x02, 0xD1, 0x18, 0x10, 0x00, 0x00} } },
        .perm = ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE,
        .property = ESP_GATT_CHAR_PROP_BIT_WRITE,
    },
    [PROFILE_OTAU_CHAR3_ID] = {
        .char_uuid = { .len = ESP_UUID_LEN_128,
            .uuid = { .uuid128 = {0xA5, 0xA5, 0x00, 0x5B, 0x02, 0x00, 0x23, 0x9B, 0xE1, 0x11, 0x02, 0xD1, 0x14, 0x10, 0x00, 0x00} } },
        .char_val = &otau_char3_profile,
        .perm = ESP_GATT_PERM_READ,
        .property = ESP_GATT_CHAR_PROP_BIT_READ | ESP_GATT_CHAR_PROP_BIT_NOTIFY,
        .descr = &otau_char3_char_descr,
    },
    [PROFILE_OTAU_CHAR4_ID] = {
        .char_uuid = { .len = ESP_UUID_LEN_128,
            .uuid = { .uuid128 = {0xA5, 0xA5, 0x00, 0x5B, 0x02, 0x00, 0x23, 0x9B, 0xE1, 0x11, 0x02, 0xD1, 0x11, 0x10, 0x00, 0x00} } },
        .char_val = &otau_char4_profile,
        .perm = ESP_GATT_PERM_READ,
        .property = ESP_GATT_CHAR_PROP_BIT_READ,
    },
};

// ========================================
// Controls char profiles (NOT static - accessed by wrapper)
// ========================================
struct gatts_char_profile gl_controls_svc_char_profile_tab[CONTROLS_PROFILE_NUM_CHARS] = {
    [PROFILE_CONTROLS_THROTTLE_ID] = {
        .char_uuid = { .len = ESP_UUID_LEN_128,
            .uuid = { .uuid128 = {0x78, 0xFE, 0xDE, 0x05, 0x1D, 0x3E, 0x48, 0xA1, 0xE6, 0x11, 0xD4, 0x0C, 0x3E, 0x65, 0xC0, 0xAF} } },
        .char_val = &controls_throttle_char_profile,
        .perm = ESP_GATT_PERM_READ,
        .property = ESP_GATT_CHAR_PROP_BIT_READ | ESP_GATT_CHAR_PROP_BIT_NOTIFY,
        .descr = &throttle_char_descr,
    },
    [PROFILE_CONTROLS_TRIGGER_ID] = {
        .char_uuid = { .len = ESP_UUID_LEN_128,
            .uuid = { .uuid128 = {0x78, 0xFE, 0xDE, 0x05, 0x1D, 0x3E, 0x48, 0xA1, 0xE6, 0x11, 0xD4, 0x0C, 0xF4, 0x63, 0xC0, 0xAF} } },
        .char_val = &controls_trigger_char_profile,
        .perm = ESP_GATT_PERM_READ,
        .property = ESP_GATT_CHAR_PROP_BIT_READ,
    },
    [PROFILE_CONTROLS_CHAR1_ID] = {
        .char_uuid = { .len = ESP_UUID_LEN_128,
            .uuid = { .uuid128 = {0x78, 0xFE, 0xDE, 0x05, 0x1D, 0x3E, 0x48, 0xA1, 0xE6, 0x11, 0xD4, 0x0C, 0x3F, 0x65, 0xC0, 0xAF} } },
        .perm = ESP_GATT_PERM_WRITE | ESP_GATT_PERM_READ,
        .property = ESP_GATT_CHAR_PROP_BIT_WRITE_NR,
    },
    [PROFILE_CONTROLS_CHAR2_ID] = {
        .char_uuid = { .len = ESP_UUID_LEN_128,
            .uuid = { .uuid128 = {0x78, 0xFE, 0xDE, 0x05, 0x1D, 0x3E, 0x48, 0xA1, 0xE6, 0x11, 0xD4, 0x0C, 0x40, 0x65, 0xC0, 0xAF} } },
        .char_val = &controls_char2_profile,
        .perm = ESP_GATT_PERM_READ,
        .property = ESP_GATT_CHAR_PROP_BIT_READ,
    },
};

// ========================================
// Device info char profiles
// ========================================
static struct gatts_char_profile gl_dinfo_svc_char_profile_tab[DEVICE_INFO_PROFILE_NUM_CHARS] = {
    [PROFILE_DEVICE_INFO_CHAR_MODEL_NUM_STR_ID] = {
        .char_uuid = { .len = ESP_UUID_LEN_16, .uuid = { .uuid16 = ESP_GATT_UUID_MODEL_NUMBER_STR } },
        .char_val = &devinfo_model_num_char_profile,
        .perm = ESP_GATT_PERM_READ,
        .property = ESP_GATT_CHAR_PROP_BIT_READ,
    },
    [PROFILE_DEVICE_INFO_CHAR_SERIAL_NUM_STR_ID] = {
        .char_uuid = { .len = ESP_UUID_LEN_16, .uuid = { .uuid16 = ESP_GATT_UUID_SERIAL_NUMBER_STR } },
        .char_val = &devinfo_serial_num_char_profile,
        .perm = ESP_GATT_PERM_READ,
        .property = ESP_GATT_CHAR_PROP_BIT_READ,
        .descr = &serial_num_char_descr,
    },
    [PROFILE_DEVICE_INFO_CHAR_HW_REVISION_STR_ID] = {
        .char_uuid = { .len = ESP_UUID_LEN_16, .uuid = { .uuid16 = ESP_GATT_UUID_HW_VERSION_STR } },
        .char_val = &devinfo_hw_revision_char_profile,
        .perm = ESP_GATT_PERM_READ,
        .property = ESP_GATT_CHAR_PROP_BIT_READ,
        .descr = &hw_revision_char_descr,
    },
    [PROFILE_DEVICE_INFO_CHAR_FW_REVISION_STR_ID] = {
        .char_uuid = { .len = ESP_UUID_LEN_16, .uuid = { .uuid16 = ESP_GATT_UUID_FW_VERSION_STR } },
        .char_val = &devinfo_fw_revision_char_profile,
        .perm = ESP_GATT_PERM_READ,
        .property = ESP_GATT_CHAR_PROP_BIT_READ,
    },
    [PROFILE_DEVICE_INFO_CHAR_MANUFACTURER_NAME_STR_ID] = {
        .char_uuid = { .len = ESP_UUID_LEN_16, .uuid = { .uuid16 = ESP_GATT_UUID_MANU_NAME } },
        .char_val = &devinfo_manufacturer_name_char_profile,
        .perm = ESP_GATT_PERM_READ,
        .property = ESP_GATT_CHAR_PROP_BIT_READ,
    },
    [PROFILE_DEVICE_INFO_CHAR_PNP_ID] = {
        .char_uuid = { .len = ESP_UUID_LEN_16, .uuid = { .uuid16 = ESP_GATT_UUID_PNP_ID } },
        .char_val = &devinfo_pnp_char_profile,
        .perm = ESP_GATT_PERM_READ,
        .property = ESP_GATT_CHAR_PROP_BIT_READ,
    },
};

// ========================================
// Connectivity char profiles
// ========================================
static struct gatts_char_profile gl_conn_svc_char_profile_tab[CONNECTIVITY_PROFILE_NUM_CHARS] = {
    [PROFILE_CONNECTIVITY_CHAR1_ID] = {
        .char_uuid = { .len = ESP_UUID_LEN_128,
            .uuid = { .uuid128 = {0x66, 0x7C, 0x50, 0x17, 0x55, 0x5E, 0x22, 0x8D, 0xE6, 0x11, 0x56, 0x00, 0x4C, 0x7A, 0xC4, 0xF4} } },
        .perm = ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE,
        .property = ESP_GATT_CHAR_PROP_BIT_WRITE | ESP_GATT_CHAR_PROP_BIT_WRITE_NR,
        .descr = &conn1_char_descr,
    },
    [PROFILE_CONNECTIVITY_CHAR2_ID] = {
        .char_uuid = { .len = ESP_UUID_LEN_128,
            .uuid = { .uuid128 = {0x66, 0x7C, 0x50, 0x17, 0x55, 0x5E, 0x22, 0x8D, 0xE6, 0x11, 0x56, 0x00, 0x8A, 0x7D, 0xC4, 0xF4} } },
        .perm = ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE,
        .property = ESP_GATT_CHAR_PROP_BIT_WRITE | ESP_GATT_CHAR_PROP_BIT_WRITE_NR,
        .descr = &conn2_char_descr,
    },
    [PROFILE_CONNECTIVITY_CHAR3_ID] = {
        .char_uuid = { .len = ESP_UUID_LEN_128,
            .uuid = { .uuid128 = {0x66, 0x7C, 0x50, 0x17, 0x55, 0x5E, 0x22, 0x8D, 0xE6, 0x11, 0x56, 0x00, 0x66, 0x7E, 0xC4, 0xF4} } },
        .perm = ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE,
        .property = ESP_GATT_CHAR_PROP_BIT_WRITE | ESP_GATT_CHAR_PROP_BIT_WRITE_NR,
        .descr = &conn3_char_descr,
    },
    [PROFILE_CONNECTIVITY_CHAR4_ID] = {
        .char_uuid = { .len = ESP_UUID_LEN_128,
            .uuid = { .uuid128 = {0x66, 0x7C, 0x50, 0x17, 0x55, 0x5E, 0x22, 0x8D, 0xE6, 0x11, 0x56, 0x00, 0xF3, 0x29, 0xC4, 0xF4} } },
        .perm = ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE,
        .property = ESP_GATT_CHAR_PROP_BIT_WRITE | ESP_GATT_CHAR_PROP_BIT_WRITE_NR,
        .descr = &conn4_char_descr,
    },
    [PROFILE_CONNECTIVITY_CHAR5_ID] = {
        .char_uuid = { .len = ESP_UUID_LEN_128,
            .uuid = { .uuid128 = {0x66, 0x7C, 0x50, 0x17, 0x55, 0x5E, 0x22, 0x8D, 0xE6, 0x11, 0x56, 0x00, 0x32, 0x80, 0xC4, 0xF4} } },
        .perm = ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE,
        .property = ESP_GATT_CHAR_PROP_BIT_WRITE | ESP_GATT_CHAR_PROP_BIT_WRITE_NR,
        .descr = &conn5_char_descr,
    },
    [PROFILE_CONNECTIVITY_CHAR6_ID] = {
        .char_uuid = { .len = ESP_UUID_LEN_128,
            .uuid = { .uuid128 = {0x66, 0x7C, 0x50, 0x17, 0x55, 0x5E, 0x22, 0x8D, 0xE6, 0x11, 0x56, 0x00, 0x3F, 0x29, 0xC4, 0xF4} } },
        .char_val = &connectivity_char2_profile,
        .perm = ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE,
        .property = ESP_GATT_CHAR_PROP_BIT_READ | ESP_GATT_CHAR_PROP_BIT_WRITE | ESP_GATT_CHAR_PROP_BIT_WRITE_NR,
    },
};

// ========================================
// OTAU event handler
// ========================================
static void gatts_profile_otau_event_handler(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t *param)
{
    switch (event)
    {
    case ESP_GATTS_REG_EVT:
        ESP_LOGI(GATTS_TAG, "REGISTER_APP_EVT, status %d, app_id %d", param->reg.status, param->reg.app_id);
        esp_bt_dev_set_device_name(DEVICE_NAME);
        esp_ble_gap_config_scan_rsp_data_raw(raw_scan_rsp_data, sizeof(raw_scan_rsp_data));
        adv_config_done |= scan_rsp_config_flag;
        esp_ble_gap_config_adv_data_raw(raw_adv_data, sizeof(raw_adv_data));
        adv_config_done |= adv_config_flag;
        esp_ble_gatts_create_service(gatts_if, &gl_profile_tab[PROFILE_OTAU_APP_ID].service_id, GATTS_OTAU_NUM_HANDLE);
        break;
    case ESP_GATTS_CREATE_EVT:
        ESP_LOGI(GATTS_TAG, "CREATE_SERVICE_EVT, status %d, service_handle %d", param->create.status, param->create.service_handle);
        gl_profile_tab[PROFILE_OTAU_APP_ID].service_handle = param->create.service_handle;
        esp_ble_gatts_start_service(gl_profile_tab[PROFILE_OTAU_APP_ID].service_handle);
        for (int idx = 0; idx < OTAU_PROFILE_NUM_CHARS; idx++) {
            esp_ble_gatts_add_char(gl_profile_tab[PROFILE_OTAU_APP_ID].service_handle,
                &gl_otau_svc_char_profile_tab[idx].char_uuid,
                gl_otau_svc_char_profile_tab[idx].perm,
                gl_otau_svc_char_profile_tab[idx].property,
                gl_otau_svc_char_profile_tab[idx].char_val,
                (gl_otau_svc_char_profile_tab[idx].char_val != NULL) ?
                    &(esp_attr_control_t){ .auto_rsp = ESP_GATT_AUTO_RSP } : NULL);
            if (gl_otau_svc_char_profile_tab[idx].descr) {
                esp_ble_gatts_add_char_descr(gl_profile_tab[PROFILE_OTAU_APP_ID].service_handle,
                    &gl_otau_svc_char_profile_tab[idx].descr->descr_uuid,
                    ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE,
                    gl_otau_svc_char_profile_tab[idx].descr->char_val,
                    &(esp_attr_control_t){ .auto_rsp = ESP_GATT_AUTO_RSP });
            }
        }
        break;
    case ESP_GATTS_WRITE_EVT:
        ESP_LOGI(GATTS_TAG, "WRITE_EVT, conn_id %d, trans_id %" PRIu32 ", handle 0x%2x", param->write.conn_id, param->write.trans_id, param->write.handle);
        ESP_LOG_BUFFER_HEX(GATTS_TAG, param->write.value, param->write.len);
        break;
    default:
        break;
    }
}

// ========================================
// Controls event handler
// ========================================
static void gatts_profile_controls_event_handler(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t *param)
{
    switch (event)
    {
    case ESP_GATTS_REG_EVT:
        ESP_LOGI(GATTS_TAG, "REGISTER_APP_EVT, status %d, app_id %d", param->reg.status, param->reg.app_id);
        esp_ble_gatts_create_service(gatts_if, &gl_profile_tab[PROFILE_CONTROLS_APP_ID].service_id, GATTS_CONTROLS_NUM_HANDLE);
        break;
    case ESP_GATTS_CREATE_EVT:
        ESP_LOGI(GATTS_TAG, "CREATE_SERVICE_EVT, status %d, service_handle %d", param->create.status, param->create.service_handle);
        gl_profile_tab[PROFILE_CONTROLS_APP_ID].service_handle = param->create.service_handle;
        esp_ble_gatts_start_service(gl_profile_tab[PROFILE_CONTROLS_APP_ID].service_handle);
        for (int idx = 0; idx < CONTROLS_PROFILE_NUM_CHARS; idx++) {
            esp_ble_gatts_add_char(gl_profile_tab[PROFILE_CONTROLS_APP_ID].service_handle,
                &gl_controls_svc_char_profile_tab[idx].char_uuid,
                gl_controls_svc_char_profile_tab[idx].perm,
                gl_controls_svc_char_profile_tab[idx].property,
                gl_controls_svc_char_profile_tab[idx].char_val,
                (gl_controls_svc_char_profile_tab[idx].char_val != NULL) ?
                    &(esp_attr_control_t){ .auto_rsp = ESP_GATT_AUTO_RSP } : NULL);
            if (gl_controls_svc_char_profile_tab[idx].descr) {
                esp_ble_gatts_add_char_descr(gl_profile_tab[PROFILE_CONTROLS_APP_ID].service_handle,
                    &gl_controls_svc_char_profile_tab[idx].descr->descr_uuid,
                    ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE,
                    gl_controls_svc_char_profile_tab[idx].descr->char_val,
                    &(esp_attr_control_t){ .auto_rsp = ESP_GATT_AUTO_RSP });
            }
        }
        break;
    case ESP_GATTS_ADD_CHAR_EVT:
        switch (param->add_char.char_uuid.uuid.uuid128[12]) {
        case 0x3e:
            gl_controls_svc_char_profile_tab[PROFILE_CONTROLS_THROTTLE_ID].char_handle = param->add_char.attr_handle;
            break;
        case 0xf4:
            gl_controls_svc_char_profile_tab[PROFILE_CONTROLS_TRIGGER_ID].char_handle = param->add_char.attr_handle;
            break;
        case 0x3f:
            gl_controls_svc_char_profile_tab[PROFILE_CONTROLS_CHAR1_ID].char_handle = param->add_char.attr_handle;
            break;
        case 0x40:
            gl_controls_svc_char_profile_tab[PROFILE_CONTROLS_CHAR2_ID].char_handle = param->add_char.attr_handle;
            break;
        }
        break;
    case ESP_GATTS_WRITE_EVT:
        ESP_LOGI(GATTS_TAG, "WRITE_EVT, conn_id %d, handle 0x%2x", param->write.conn_id, param->write.handle);
        ESP_LOG_BUFFER_HEX(GATTS_TAG, param->write.value, param->write.len);
        if (param->write.len >= 2) {
            uint16_t descr_value = param->write.value[1] << 8 | param->write.value[0];
            if (descr_value == 0x0001) {
                ESP_LOGI(GATTS_TAG, "Notifications enabled by board");
            }
        }
        break;
    case ESP_GATTS_CONF_EVT:
        if (param->conf.status != ESP_GATT_OK) {
            ESP_LOGW(GATTS_TAG, "Indication confirm failed, status 0x%x", param->conf.status);
        }
        break;
    default:
        break;
    }
}

// ========================================
// Device info event handler
// ========================================
static void gatts_profile_device_info_event_handler(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t *param)
{
    switch (event)
    {
    case ESP_GATTS_REG_EVT:
        esp_ble_gatts_create_service(gatts_if, &gl_profile_tab[PROFILE_DEVICE_INFO_APP_ID].service_id, GATTS_DEVICE_INFO_NUM_HANDLE);
        break;
    case ESP_GATTS_CREATE_EVT:
        gl_profile_tab[PROFILE_DEVICE_INFO_APP_ID].service_handle = param->create.service_handle;
        esp_ble_gatts_start_service(gl_profile_tab[PROFILE_DEVICE_INFO_APP_ID].service_handle);
        for (int idx = 0; idx < DEVICE_INFO_PROFILE_NUM_CHARS; idx++) {
            esp_ble_gatts_add_char(gl_profile_tab[PROFILE_DEVICE_INFO_APP_ID].service_handle,
                &gl_dinfo_svc_char_profile_tab[idx].char_uuid,
                gl_dinfo_svc_char_profile_tab[idx].perm,
                gl_dinfo_svc_char_profile_tab[idx].property,
                gl_dinfo_svc_char_profile_tab[idx].char_val,
                &(esp_attr_control_t){ .auto_rsp = ESP_GATT_AUTO_RSP });
            if (gl_dinfo_svc_char_profile_tab[idx].descr) {
                esp_ble_gatts_add_char_descr(gl_profile_tab[PROFILE_DEVICE_INFO_APP_ID].service_handle,
                    &gl_dinfo_svc_char_profile_tab[idx].descr->descr_uuid,
                    ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE,
                    gl_dinfo_svc_char_profile_tab[idx].descr->char_val,
                    &(esp_attr_control_t){ .auto_rsp = ESP_GATT_AUTO_RSP });
            }
        }
        break;
    case ESP_GATTS_ADD_CHAR_EVT:
        switch (param->add_char.char_uuid.uuid.uuid16) {
        case ESP_GATT_UUID_MODEL_NUMBER_STR:
            gl_dinfo_svc_char_profile_tab[PROFILE_DEVICE_INFO_CHAR_MODEL_NUM_STR_ID].char_handle = param->add_char.attr_handle;
            break;
        case ESP_GATT_UUID_SERIAL_NUMBER_STR:
            gl_dinfo_svc_char_profile_tab[PROFILE_DEVICE_INFO_CHAR_SERIAL_NUM_STR_ID].char_handle = param->add_char.attr_handle;
            break;
        case ESP_GATT_UUID_FW_VERSION_STR:
            gl_dinfo_svc_char_profile_tab[PROFILE_DEVICE_INFO_CHAR_FW_REVISION_STR_ID].char_handle = param->add_char.attr_handle;
            break;
        case ESP_GATT_UUID_HW_VERSION_STR:
            gl_dinfo_svc_char_profile_tab[PROFILE_DEVICE_INFO_CHAR_HW_REVISION_STR_ID].char_handle = param->add_char.attr_handle;
            break;
        case ESP_GATT_UUID_MANU_NAME:
            gl_dinfo_svc_char_profile_tab[PROFILE_DEVICE_INFO_CHAR_MANUFACTURER_NAME_STR_ID].char_handle = param->add_char.attr_handle;
            break;
        case ESP_GATT_UUID_PNP_ID:
            gl_dinfo_svc_char_profile_tab[PROFILE_DEVICE_INFO_CHAR_PNP_ID].char_handle = param->add_char.attr_handle;
            break;
        }
        break;
    default:
        break;
    }
}

// ========================================
// Connectivity event handler
// ========================================
static void gatts_profile_connectivity_event_handler(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t *param)
{
    switch (event)
    {
    case ESP_GATTS_REG_EVT:
        esp_ble_gatts_create_service(gatts_if, &gl_profile_tab[PROFILE_CONNECTIVITY_APP_ID].service_id, GATTS_CONNECTIVITY_NUM_HANDLE);
        break;
    case ESP_GATTS_CREATE_EVT:
        gl_profile_tab[PROFILE_CONNECTIVITY_APP_ID].service_handle = param->create.service_handle;
        esp_ble_gatts_start_service(gl_profile_tab[PROFILE_CONNECTIVITY_APP_ID].service_handle);
        for (int idx = 0; idx < CONNECTIVITY_PROFILE_NUM_CHARS; idx++) {
            esp_ble_gatts_add_char(gl_profile_tab[PROFILE_CONNECTIVITY_APP_ID].service_handle,
                &gl_conn_svc_char_profile_tab[idx].char_uuid,
                gl_conn_svc_char_profile_tab[idx].perm,
                gl_conn_svc_char_profile_tab[idx].property,
                gl_conn_svc_char_profile_tab[idx].char_val,
                (gl_conn_svc_char_profile_tab[idx].char_val != NULL) ?
                    &(esp_attr_control_t){ .auto_rsp = ESP_GATT_AUTO_RSP } : NULL);
            if (gl_conn_svc_char_profile_tab[idx].descr) {
                esp_ble_gatts_add_char_descr(gl_profile_tab[PROFILE_CONNECTIVITY_APP_ID].service_handle,
                    &gl_conn_svc_char_profile_tab[idx].descr->descr_uuid,
                    ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE,
                    gl_conn_svc_char_profile_tab[idx].descr->char_val,
                    &(esp_attr_control_t){ .auto_rsp = ESP_GATT_AUTO_RSP });
            }
        }
        break;
    case ESP_GATTS_ADD_CHAR_EVT:
        switch (param->add_char.char_uuid.uuid.uuid128[12]) {
        case 0x4c:
            gl_conn_svc_char_profile_tab[PROFILE_CONNECTIVITY_CHAR1_ID].char_handle = param->add_char.attr_handle;
            break;
        case 0x8a:
            gl_conn_svc_char_profile_tab[PROFILE_CONNECTIVITY_CHAR2_ID].char_handle = param->add_char.attr_handle;
            break;
        case 0x66:
            gl_conn_svc_char_profile_tab[PROFILE_CONNECTIVITY_CHAR3_ID].char_handle = param->add_char.attr_handle;
            break;
        case 0xf3:
            gl_conn_svc_char_profile_tab[PROFILE_CONNECTIVITY_CHAR4_ID].char_handle = param->add_char.attr_handle;
            break;
        case 0x32:
            gl_conn_svc_char_profile_tab[PROFILE_CONNECTIVITY_CHAR5_ID].char_handle = param->add_char.attr_handle;
            break;
        case 0x3f:
            gl_conn_svc_char_profile_tab[PROFILE_CONNECTIVITY_CHAR6_ID].char_handle = param->add_char.attr_handle;
            break;
        }
        break;
    case ESP_GATTS_WRITE_EVT:
        ESP_LOGI(GATTS_TAG, "CONN WRITE_EVT, conn_id %d, handle 0x%2x", param->write.conn_id, param->write.handle);
        ESP_LOG_BUFFER_HEX(GATTS_TAG, param->write.value, param->write.len);
        break;
    default:
        break;
    }
}

// ========================================
// GAP event handler
// ========================================
static void gap_event_handler(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *param)
{
    switch (event)
    {
    case ESP_GAP_BLE_ADV_DATA_RAW_SET_COMPLETE_EVT:
        adv_config_done &= (~adv_config_flag);
        if (adv_config_done == 0) {
            esp_ble_gap_start_advertising(&adv_params);
            ESP_LOGI(GATTS_TAG, "Advertising started");
        }
        break;
    case ESP_GAP_BLE_SCAN_RSP_DATA_RAW_SET_COMPLETE_EVT:
        adv_config_done &= (~scan_rsp_config_flag);
        if (adv_config_done == 0) {
            esp_ble_gap_start_advertising(&adv_params);
            ESP_LOGI(GATTS_TAG, "Advertising started");
        }
        break;
    case ESP_GAP_BLE_ADV_START_COMPLETE_EVT:
        if (param->adv_start_cmpl.status != ESP_BT_STATUS_SUCCESS) {
            ESP_LOGE(GATTS_TAG, "Advertising start failed");
        }
        break;
    case ESP_GAP_BLE_SEC_REQ_EVT:
        ESP_LOGI(GATTS_TAG, "SEC_REQ_EVT from %02x:%02x:%02x:%02x:%02x:%02x",
                 param->ble_security.ble_req.bd_addr[0], param->ble_security.ble_req.bd_addr[1],
                 param->ble_security.ble_req.bd_addr[2], param->ble_security.ble_req.bd_addr[3],
                 param->ble_security.ble_req.bd_addr[4], param->ble_security.ble_req.bd_addr[5]);
        esp_ble_gap_security_rsp(param->ble_security.ble_req.bd_addr, true);
        break;
    case ESP_GAP_BLE_KEY_EVT:
        ESP_LOGI(GATTS_TAG, "BLE_KEY_EVT, key type = %d", param->ble_security.ble_key.key_type);
        break;
    case ESP_GAP_BLE_AUTH_CMPL_EVT: {
        esp_bd_addr_t bd_addr;
        memcpy(bd_addr, param->ble_security.auth_cmpl.bd_addr, sizeof(esp_bd_addr_t));
        ESP_LOGI(GATTS_TAG, "AUTH_CMPL_EVT, pair status = %s",
                 param->ble_security.auth_cmpl.success ? "success" : "fail");
        if (!param->ble_security.auth_cmpl.success) {
            ESP_LOGI(GATTS_TAG, "AUTH fail reason = 0x%x", param->ble_security.auth_cmpl.fail_reason);
        } else {
            ESP_LOGI(GATTS_TAG, "AUTH mode = %s", esp_auth_req_to_str(param->ble_security.auth_cmpl.auth_mode));
        }
        break;
    }
    case ESP_GAP_BLE_UPDATE_CONN_PARAMS_EVT:
        ESP_LOGI(GATTS_TAG, "Connection params updated, status=%d", param->update_conn_params.status);
        break;
    default:
        break;
    }
}

// ========================================
// Main GATTS event handler (dispatches to profile handlers)
// ========================================
static void gatts_event_handler(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t *param)
{
    // Register event: store gatts_if per profile
    if (event == ESP_GATTS_REG_EVT) {
        if (param->reg.status == ESP_GATT_OK) {
            gl_profile_tab[param->reg.app_id].gatts_if = gatts_if;
        } else {
            ESP_LOGE(GATTS_TAG, "Reg app failed, app_id %04x, status %d", param->reg.app_id, param->reg.status);
            return;
        }
    }

    // Dispatch to profile-specific handlers
    for (int idx = 0; idx < NUM_PROFILES; idx++) {
        if (gatts_if == ESP_GATT_IF_NONE || gatts_if == gl_profile_tab[idx].gatts_if) {
            if (gl_profile_tab[idx].gatts_cb) {
                gl_profile_tab[idx].gatts_cb(event, gatts_if, param);
            }
        }
    }

    // Handle connection/disconnection at the top level
    switch (event)
    {
    case ESP_GATTS_CONNECT_EVT:
        ESP_LOGI(GATTS_TAG, "CONNECTED, conn_id=%d", param->connect.conn_id);
        if (g_conn_callback) {
            g_conn_callback(true, param->connect.conn_id, gatts_if);
        }
        break;
    case ESP_GATTS_DISCONNECT_EVT:
        ESP_LOGW(GATTS_TAG, "DISCONNECTED, reason=0x%x", param->disconnect.reason);
        if (g_conn_callback) {
            g_conn_callback(false, 0, ESP_GATT_IF_NONE);
        }
        // Restart advertising so the board can reconnect
        esp_ble_gap_start_advertising(&adv_params);
        ESP_LOGI(GATTS_TAG, "Re-advertising after disconnect");
        break;
    default:
        break;
    }
}

// ========================================
// boosted_ble_init() - replaces the original app_main()
// ========================================
void boosted_ble_init(void)
{
    esp_log_level_set("*", ESP_LOG_INFO);

    esp_err_t ret;

    // Release classic BT memory (only need BLE)
    ESP_ERROR_CHECK(esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT));

    // Initialize BT controller
    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    ret = esp_bt_controller_init(&bt_cfg);
    if (ret) {
        ESP_LOGE(GATTS_TAG, "BT controller init failed: %s", esp_err_to_name(ret));
        return;
    }

    ret = esp_bt_controller_enable(ESP_BT_MODE_BLE);
    if (ret) {
        ESP_LOGE(GATTS_TAG, "BT controller enable failed: %s", esp_err_to_name(ret));
        return;
    }

    // Initialize Bluedroid
    esp_bluedroid_config_t bluedroid_cfg = BT_BLUEDROID_INIT_CONFIG_DEFAULT();
    ret = esp_bluedroid_init_with_cfg(&bluedroid_cfg);
    if (ret) {
        ESP_LOGE(GATTS_TAG, "Bluedroid init failed: %s", esp_err_to_name(ret));
        return;
    }

    ret = esp_bluedroid_enable();
    if (ret) {
        ESP_LOGE(GATTS_TAG, "Bluedroid enable failed: %s", esp_err_to_name(ret));
        return;
    }

    // Enable RPA (Resolvable Private Address) for privacy
    ret = esp_ble_gap_config_local_privacy(true);
    if (ret) {
        ESP_LOGE(GATTS_TAG, "Privacy config failed: %s", esp_err_to_name(ret));
        return;
    }

    // Register GATTS and GAP callbacks
    ret = esp_ble_gatts_register_callback(gatts_event_handler);
    if (ret) {
        ESP_LOGE(GATTS_TAG, "GATTS callback register failed: %s", esp_err_to_name(ret));
        return;
    }

    ret = esp_ble_gap_register_callback(gap_event_handler);
    if (ret) {
        ESP_LOGE(GATTS_TAG, "GAP callback register failed: %s", esp_err_to_name(ret));
        return;
    }

    // Register all 4 application profiles
    esp_ble_gatts_app_register(PROFILE_CONTROLS_APP_ID);
    esp_ble_gatts_app_register(PROFILE_CONNECTIVITY_APP_ID);
    esp_ble_gatts_app_register(PROFILE_DEVICE_INFO_APP_ID);
    esp_ble_gatts_app_register(PROFILE_OTAU_APP_ID);

    // Set local MTU
    esp_ble_gatt_set_local_mtu(512);

    ESP_LOGI(GATTS_TAG, "BLE GATT server fully initialized");
}

// ========================================
// Helper
// ========================================
static char *esp_auth_req_to_str(esp_ble_auth_req_t auth_req)
{
    switch (auth_req) {
    case ESP_LE_AUTH_NO_BOND:         return "ESP_LE_AUTH_NO_BOND";
    case ESP_LE_AUTH_BOND:            return "ESP_LE_AUTH_BOND";
    case ESP_LE_AUTH_REQ_MITM:        return "ESP_LE_AUTH_REQ_MITM";
    case ESP_LE_AUTH_REQ_BOND_MITM:   return "ESP_LE_AUTH_REQ_BOND_MITM";
    case ESP_LE_AUTH_REQ_SC_ONLY:     return "ESP_LE_AUTH_REQ_SC_ONLY";
    case ESP_LE_AUTH_REQ_SC_BOND:     return "ESP_LE_AUTH_REQ_SC_BOND";
    case ESP_LE_AUTH_REQ_SC_MITM:     return "ESP_LE_AUTH_REQ_SC_MITM";
    case ESP_LE_AUTH_REQ_SC_MITM_BOND: return "ESP_LE_AUTH_REQ_SC_MITM_BOND";
    default:                           return "INVALID_AUTH_REQ";
    }
}
