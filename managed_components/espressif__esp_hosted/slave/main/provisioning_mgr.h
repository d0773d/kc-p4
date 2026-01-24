/* SPDX-FileCopyrightText: 2025 Espressif Systems (Shanghai) CO LTD
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "esp_err.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Provisioning state enum
 */
typedef enum {
    PROV_STATE_IDLE = 0,        /**< Provisioning not started */
    PROV_STATE_STARTED = 1,     /**< Provisioning started, BLE advertising */
    PROV_STATE_CRED_RECV = 2,   /**< Credentials received from app */
    PROV_STATE_SUCCESS = 3,     /**< Provisioning completed successfully */
    PROV_STATE_FAIL = 4         /**< Provisioning failed */
} hosted_prov_state_t;

/**
 * @brief Provisioning parameters
 */
typedef struct {
    char device_name[32];       /**< BLE device name for provisioning */
    char pop[32];               /**< Proof of possession string (optional) */
    uint32_t timeout_ms;        /**< Provisioning timeout in milliseconds (0 = no timeout) */
} hosted_prov_params_t;

/**
 * @brief Provisioning state information
 */
typedef struct {
    hosted_prov_state_t state;  /**< Current provisioning state */
    char info[128];             /**< Additional state information or error message */
} hosted_prov_state_info_t;

/**
 * @brief Provisioning event callback
 * 
 * @param state Provisioning state information
 * @param user_ctx User context passed during init
 */
typedef void (*hosted_prov_event_cb_t)(hosted_prov_state_info_t *state, void *user_ctx);

/**
 * @brief Initialize and start BLE provisioning manager
 * 
 * @param params Provisioning parameters (device name, POP, timeout)
 * @param event_cb Optional event callback for state changes
 * @param user_ctx Optional user context for callback
 * @return esp_err_t ESP_OK on success
 */
esp_err_t hosted_prov_mgr_start(const hosted_prov_params_t *params, 
                                hosted_prov_event_cb_t event_cb,
                                void *user_ctx);

/**
 * @brief Stop BLE provisioning manager
 * 
 * @return esp_err_t ESP_OK on success
 */
esp_err_t hosted_prov_mgr_stop(void);

/**
 * @brief Check if provisioning manager is running
 * 
 * @return true if provisioning is active
 */
bool hosted_prov_mgr_is_running(void);

/**
 * @brief Get current provisioning state
 * 
 * @param state_info Output parameter for state information
 * @return esp_err_t ESP_OK on success
 */
esp_err_t hosted_prov_mgr_get_state(hosted_prov_state_info_t *state_info);

/**
 * @brief Reset/erase stored WiFi credentials
 * 
 * This can be used to force reprovisioning by clearing stored config
 * 
 * @return esp_err_t ESP_OK on success
 */
esp_err_t hosted_prov_mgr_reset_credentials(void);

#ifdef __cplusplus
}
#endif
