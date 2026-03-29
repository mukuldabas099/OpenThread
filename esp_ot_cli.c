#include <stdio.h>
#include <string.h>

#include "sdkconfig.h"
#include "esp_err.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_vfs_eventfd.h"
#include "nvs_flash.h"

#include "esp_openthread.h"
#include "esp_openthread_netif_glue.h"
#include "esp_openthread_types.h"
#include "esp_ot_config.h"

#include "ot_examples_common.h"
#include "sensor_task.h"

/* OpenThread core headers */
#include "openthread/instance.h"
#include "openthread/thread.h"

/* CLI */
#if CONFIG_OPENTHREAD_CLI
#include "esp_ot_config.h"
#endif

#define TAG "OT_MAIN"

/* ---------- Thread state callback ---------- */
static void ot_state_changed_callback(otChangedFlags flags, void *context)
{
    if (flags & OT_CHANGED_THREAD_ROLE)
    {
        otDeviceRole role = otThreadGetDeviceRole(esp_openthread_get_instance());

        if (role == OT_DEVICE_ROLE_CHILD)
        {
            ESP_LOGI(TAG, "Node became CHILD ✅");
            sensor_task_start();   // START SENSOR ONLY AFTER JOINING THREAD
        }
        else if (role == OT_DEVICE_ROLE_ROUTER)
        {
            ESP_LOGI(TAG, "Node became ROUTER");
        }
        else if (role == OT_DEVICE_ROLE_LEADER)
        {
            ESP_LOGI(TAG, "Node became LEADER");
        }
        else
        {
            ESP_LOGI(TAG, "Thread role: %d", role);
        }
    }
}

/* ---------- app_main ---------- */
void app_main(void)
{
    esp_vfs_eventfd_config_t eventfd_config = {
        .max_fds = 3,
    };

    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_vfs_eventfd_register(&eventfd_config));

    /* ---------- Start CLI ---------- */
#if CONFIG_OPENTHREAD_CLI
    ot_console_start();
#endif

    /* ---------- OpenThread config ---------- */
    static esp_openthread_config_t ot_config = {
        .netif_config = ESP_NETIF_DEFAULT_OPENTHREAD(),
        .platform_config = {
            .radio_config = ESP_OPENTHREAD_DEFAULT_RADIO_CONFIG(),
            .host_config  = ESP_OPENTHREAD_DEFAULT_HOST_CONFIG(),
            .port_config  = ESP_OPENTHREAD_DEFAULT_PORT_CONFIG(),
        },
    };

    ESP_ERROR_CHECK(esp_openthread_start(&ot_config));

    /* ---------- Register Thread state callback ---------- */
    otInstance *instance = esp_openthread_get_instance();
    otSetStateChangedCallback(instance, ot_state_changed_callback, NULL);

#if CONFIG_OPENTHREAD_CLI_ESP_EXTENSION
    esp_cli_custom_command_init();
#endif
#if CONFIG_OPENTHREAD_STATE_INDICATOR_ENABLE
    ESP_ERROR_CHECK(esp_openthread_state_indicator_init(esp_openthread_get_instance()));
#endif
#if CONFIG_OPENTHREAD_NETWORK_AUTO_START
    ot_network_auto_start();
#endif
}