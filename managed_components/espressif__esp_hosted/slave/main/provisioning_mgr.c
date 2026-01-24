/* SPDX-FileCopyrightText: 2025 Espressif Systems (Shanghai) CO LTD
 * SPDX-License-Identifier: Apache-2.0
 */

#include "provisioning_mgr.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "nvs_flash.h"
#include <string.h>

#ifdef CONFIG_ESP_WIFI_PROV_ENABLED

#include "wifi_provisioning/manager.h"
#include "wifi_provisioning/scheme_ble.h"

static const char *TAG = "prov_mgr";

/* Internal state tracking */
static struct {
    bool running;
    hosted_prov_state_t state;
    char info[128];
    hosted_prov_event_cb_t event_cb;
    void *user_ctx;
} s_prov_mgr = {
    .running = false,
    .state = PROV_STATE_IDLE,
    .info = {0},
    .event_cb = NULL,
    .user_ctx = NULL
};

/* Forward declarations */
static void prov_event_handler(void *arg, esp_event_base_t event_base,
                              int32_t event_id, void *event_data);

/**
 * @brief Update provisioning state and notify callback
 */
static void update_prov_state(hosted_prov_state_t new_state, const char *info_msg)
{
    s_prov_mgr.state = new_state;
    if (info_msg) {
        strncpy(s_prov_mgr.info, info_msg, sizeof(s_prov_mgr.info) - 1);
        s_prov_mgr.info[sizeof(s_prov_mgr.info) - 1] = '\0';
    } else {
        s_prov_mgr.info[0] = '\0';
    }

    /* Notify callback if registered */
    if (s_prov_mgr.event_cb) {
        hosted_prov_state_info_t state_info = {
            .state = s_prov_mgr.state
        };
        strncpy(state_info.info, s_prov_mgr.info, sizeof(state_info.info) - 1);
        s_prov_mgr.event_cb(&state_info, s_prov_mgr.user_ctx);
    }
}

/**
 * @brief Provisioning event handler
 */
static void prov_event_handler(void *arg, esp_event_base_t event_base,
                              int32_t event_id, void *event_data)
{
    if (event_base == WIFI_PROV_EVENT) {
        switch (event_id) {
            case WIFI_PROV_START:
                ESP_LOGI(TAG, "Provisioning started");
                update_prov_state(PROV_STATE_STARTED, "BLE advertising started");
                break;
            case WIFI_PROV_CRED_RECV:
                ESP_LOGI(TAG, "Received Wi-Fi credentials");
                update_prov_state(PROV_STATE_CRED_RECV, "Credentials received");
                break;
            case WIFI_PROV_CRED_SUCCESS:
                ESP_LOGI(TAG, "Provisioning successful");
                update_prov_state(PROV_STATE_SUCCESS, "Provisioning completed");
                break;
            case WIFI_PROV_CRED_FAIL:
                ESP_LOGE(TAG, "Provisioning failed");
                update_prov_state(PROV_STATE_FAIL, "Invalid credentials or connection failed");
                break;
            case WIFI_PROV_END:
                ESP_LOGI(TAG, "Provisioning end");
                /* Deinit provisioning manager */
                wifi_prov_mgr_deinit();
                s_prov_mgr.running = false;
                break;
            default:
                break;
        }
    }
}

esp_err_t hosted_prov_mgr_start(const hosted_prov_params_t *params,
                                hosted_prov_event_cb_t event_cb,
                                void *user_ctx)
{
    if (!params) {
        ESP_LOGE(TAG, "Invalid parameters");
        return ESP_ERR_INVALID_ARG;
    }

    if (s_prov_mgr.running) {
        ESP_LOGW(TAG, "Provisioning already running");
        return ESP_ERR_INVALID_STATE;
    }

    esp_err_t ret;

    /* Store callback and context */
    s_prov_mgr.event_cb = event_cb;
    s_prov_mgr.user_ctx = user_ctx;

    /* Configuration for BLE provisioning */
    wifi_prov_mgr_config_t config = {
        .scheme = wifi_prov_scheme_ble,
        .scheme_event_handler = WIFI_PROV_SCHEME_BLE_EVENT_HANDLER_FREE_BTDM
    };

    /* Initialize provisioning manager */
    ret = wifi_prov_mgr_init(config);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to init provisioning manager: %s", esp_err_to_name(ret));
        return ret;
    }

    /* Register event handler */
    ret = esp_event_handler_register(WIFI_PROV_EVENT, ESP_EVENT_ANY_ID,
                                     &prov_event_handler, NULL);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to register event handler: %s", esp_err_to_name(ret));
        wifi_prov_mgr_deinit();
        return ret;
    }

    /* Set device name (service name for BLE) */
    const char *service_name = params->device_name;
    if (strlen(service_name) == 0) {
        /* Generate default name from MAC address */
        uint8_t eth_mac[6];
        esp_wifi_get_mac(WIFI_IF_STA, eth_mac);
        static char default_name[32];
        snprintf(default_name, sizeof(default_name), "ESP_C6_%02X%02X",
                eth_mac[4], eth_mac[5]);
        service_name = default_name;
    }

    /* Set security (using POP if provided, otherwise no security) */
    wifi_prov_security_t security = WIFI_PROV_SECURITY_1;
    const char *pop = (params->pop && strlen(params->pop) > 0) ? params->pop : NULL;
    const char *service_key = NULL; /* Not used for BLE */

    /* Start provisioning */
    ret = wifi_prov_mgr_start_provisioning(security, pop, service_name, service_key);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start provisioning: %s", esp_err_to_name(ret));
        esp_event_handler_unregister(WIFI_PROV_EVENT, ESP_EVENT_ANY_ID, &prov_event_handler);
        wifi_prov_mgr_deinit();
        return ret;
    }

    s_prov_mgr.running = true;
    update_prov_state(PROV_STATE_STARTED, "Provisioning started");

    ESP_LOGI(TAG, "Provisioning started with service name: %s", service_name);

    return ESP_OK;
}

esp_err_t hosted_prov_mgr_stop(void)
{
    if (!s_prov_mgr.running) {
        ESP_LOGW(TAG, "Provisioning not running");
        return ESP_ERR_INVALID_STATE;
    }

    /* Unregister event handler */
    esp_event_handler_unregister(WIFI_PROV_EVENT, ESP_EVENT_ANY_ID, &prov_event_handler);

    /* Stop provisioning */
    wifi_prov_mgr_stop_provisioning();
    wifi_prov_mgr_deinit();

    s_prov_mgr.running = false;
    update_prov_state(PROV_STATE_IDLE, "Provisioning stopped");

    ESP_LOGI(TAG, "Provisioning stopped");

    return ESP_OK;
}

bool hosted_prov_mgr_is_running(void)
{
    return s_prov_mgr.running;
}

esp_err_t hosted_prov_mgr_get_state(hosted_prov_state_info_t *state_info)
{
    if (!state_info) {
        return ESP_ERR_INVALID_ARG;
    }

    state_info->state = s_prov_mgr.state;
    strncpy(state_info->info, s_prov_mgr.info, sizeof(state_info->info) - 1);
    state_info->info[sizeof(state_info->info) - 1] = '\0';

    return ESP_OK;
}

esp_err_t hosted_prov_mgr_reset_credentials(void)
{
    esp_err_t ret;

    /* Clear WiFi config from NVS */
    ret = esp_wifi_restore();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to restore WiFi config: %s", esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGI(TAG, "WiFi credentials reset");

    return ESP_OK;
}

#else /* CONFIG_ESP_WIFI_PROV_ENABLED */

/* Stub implementations when provisioning is not enabled */

esp_err_t hosted_prov_mgr_start(const hosted_prov_params_t *params,
                                hosted_prov_event_cb_t event_cb,
                                void *user_ctx)
{
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t hosted_prov_mgr_stop(void)
{
    return ESP_ERR_NOT_SUPPORTED;
}

bool hosted_prov_mgr_is_running(void)
{
    return false;
}

esp_err_t hosted_prov_mgr_get_state(hosted_prov_state_info_t *state_info)
{
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t hosted_prov_mgr_reset_credentials(void)
{
    return ESP_ERR_NOT_SUPPORTED;
}

#endif /* CONFIG_ESP_WIFI_PROV_ENABLED */
