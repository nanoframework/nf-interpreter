//
// Copyright (c) .NET Foundation and Contributors
// See LICENSE file in the project root for full license information.
//

// ESP32-P4 doesn't currently have smartconfig support
#if !defined(CONFIG_SOC_WIRELESS_HOST_SUPPORTED)

#include "NF_ESP32_Network.h"
#include <atomic>
#include <esp_smartconfig.h>

static const char *TAG = "sc";

enum class SmartConfigState
{
    Stopped,
    Starting,
    Started,
    StopRequested,
    Stopping,
};

static std::atomic<SmartConfigState> s_smartConfigState(SmartConfigState::Stopped);

static void StopSmartConfig(bool fromEventHandler);

static void event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    smartconfig_event_got_ssid_pswd_t *gotSsidAndPswd;
    // Needed buffers for SSID and password with null terminators
    char ssid[33] = {};
    char password[65] = {};
    int result;

    // we only care about SC_EVENTs
    if (event_base == SC_EVENT)
    {
        switch (event_id)
        {
            case SC_EVENT_FOUND_CHANNEL:
                ESP_LOGI(TAG, "SC_EVENT_FOUND_CHANNEL");
                break;

            case SC_EVENT_GOT_SSID_PSWD:
                ESP_LOGI(TAG, "SC_EVENT_GOT_SSID_PSWD");

                // get event data
                gotSsidAndPswd = (smartconfig_event_got_ssid_pswd_t *)event_data;

                // SmartConfig fields can fill their buffers without a terminator.
                memcpy(ssid, gotSsidAndPswd->ssid, sizeof(gotSsidAndPswd->ssid));
                memcpy(password, gotSsidAndPswd->password, sizeof(gotSsidAndPswd->password));

                // Try to connect and Save config
                result = Network_Interface_Start_Connect(
                    0,
                    ssid,
                    password,
                    NETWORK_CONNECT_SAVE_CONFIG | NETWORK_CONNECT_RECONNECT);

                if (result != ESP_OK)
                {
                    ESP_LOGE(TAG, "Unable to connect using SmartConfig credentials - result %d", result);
                }

                // done here
                break;

            case SC_EVENT_SEND_ACK_DONE:
                ESP_LOGI(TAG, "SC_EVENT_SEND_ACK_DONE");

                StopSmartConfig(true);

                break;

            case SC_EVENT_SCAN_DONE:
                ESP_LOGI(TAG, "SC_EVENT_SCAN_DONE");
                break;
        }
    }
}

static void FinishSmartConfigStop()
{
    ESP_ERROR_CHECK(esp_smartconfig_stop());
    ESP_ERROR_CHECK(esp_event_handler_unregister(SC_EVENT, ESP_EVENT_ANY_ID, &event_handler));

    s_smartConfigState.store(SmartConfigState::Stopped);
    ESP_LOGI(TAG, "smartconfig over");
}

static void StopSmartConfig(bool fromEventHandler)
{
    for (;;)
    {
        SmartConfigState state = s_smartConfigState.load();

        if (state == SmartConfigState::Stopped)
        {
            return;
        }

        if (state == SmartConfigState::Started &&
            s_smartConfigState.compare_exchange_strong(state, SmartConfigState::Stopping))
        {
            FinishSmartConfigStop();
            return;
        }

        if (state == SmartConfigState::Starting)
        {
            s_smartConfigState.compare_exchange_strong(state, SmartConfigState::StopRequested);
        }

        // An event handler must not wait for another caller that may be unregistering it.
        if (fromEventHandler)
        {
            return;
        }

        vTaskDelay(1);
    }
}

void NF_ESP32_Stop_wifi_smart_config(void)
{
    StopSmartConfig(false);
}

void NF_ESP32_Start_wifi_smart_config(void)
{
    for (;;)
    {
        SmartConfigState state = SmartConfigState::Stopped;
        if (s_smartConfigState.compare_exchange_strong(state, SmartConfigState::Starting))
        {
            break;
        }
        if (state == SmartConfigState::Started)
        {
            return;
        }

        vTaskDelay(1);
    }

    ESP_ERROR_CHECK(esp_smartconfig_set_type(SC_TYPE_ESPTOUCH));
    ESP_ERROR_CHECK(esp_event_handler_register(SC_EVENT, ESP_EVENT_ANY_ID, &event_handler, NULL));

    smartconfig_start_config_t cfg = SMARTCONFIG_START_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_smartconfig_start(&cfg));

    HAL_AddSoftRebootHandler(NF_ESP32_Stop_wifi_smart_config);

    SmartConfigState state = SmartConfigState::Starting;
    if (!s_smartConfigState.compare_exchange_strong(state, SmartConfigState::Started))
    {
        s_smartConfigState.store(SmartConfigState::Stopping);
        FinishSmartConfigStop();
    }
}

#endif
