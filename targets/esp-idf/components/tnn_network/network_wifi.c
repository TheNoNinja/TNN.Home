#include <esp_event.h>
#include <esp_netif.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <nvs_flash.h>

#include "network.h"

internal SemaphoreHandle_t network_has_address;
internal b32 network_is_low_power;

internal b32 network_is_ok(const esp_err_t error, const char *what)
{
    if (error != ESP_OK)
    {
        LOG_ERROR("%s: %s", what, esp_err_to_name(error));
        return 0;
    }
    return 1;
}

internal void network_got_address(void *argument, esp_event_base_t base, const int32_t id, void *data)
{
    UNUSED(argument);
    UNUSED(base);
    UNUSED(id);
    const ip_event_got_ip_t *event = data;
    LOG_INFO("network up: " IPSTR, IP2STR(&event->ip_info.ip));
    xSemaphoreGive(network_has_address);
}

internal void network_wifi_changed(void *argument, esp_event_base_t base, const int32_t id, void *data)
{
    UNUSED(argument);
    UNUSED(base);
    if (id == WIFI_EVENT_STA_START)
    {
        network_is_ok(esp_wifi_connect(), "esp_wifi_connect");
    }
    else if (id == WIFI_EVENT_STA_DISCONNECTED)
    {
        const wifi_event_sta_disconnected_t *event = data;
        LOG_WARN("no Wi-Fi (reason %u), trying again", (unsigned)event->reason);
        network_is_ok(esp_wifi_connect(), "esp_wifi_connect");
    }
}

internal b32 network_open_nvs(void)
{
    esp_err_t error = nvs_flash_init();
    if (error == ESP_ERR_NVS_NO_FREE_PAGES || error == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        LOG_WARN("nvs_flash_init: %s, erasing old settings", esp_err_to_name(error));
        if (!network_is_ok(nvs_flash_erase(), "nvs_flash_erase"))
        {
            return 0;
        }
        error = nvs_flash_init();
    }
    return network_is_ok(error, "nvs_flash_init");
}

void network_use_low_power(void) 
{
    ASSERT_DEBUG(!network_has_address);
    network_is_low_power = 1;
}

b32 network_start(void)
{
    network_has_address = xSemaphoreCreateBinary();
    if (!network_has_address)
    {
        LOG_ERROR("xSemaphoreCreateBinary: no memeory for the semaphore");
        return 0;
    }

    if (!network_open_nvs() || !network_is_ok(esp_netif_init(), "esp_netif_init") || !network_is_ok(esp_event_loop_create_default(), "esp_event_loop_create_default"))
    {
        return 0;
    }

    esp_netif_create_default_wifi_sta();
    const wifi_init_config_t init_config = WIFI_INIT_CONFIG_DEFAULT();
    wifi_config_t config = { .sta = { .ssid = NETWORK_WIFI_SSID, .password = NETWORK_WIFI_PASSWORD } };
    if (!network_is_ok(esp_wifi_init(&init_config), "esp_wifi_init") || 
        !network_is_ok(esp_wifi_set_storage(WIFI_STORAGE_RAM), "esp_wifi_set_storage") || 
        !network_is_ok(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, network_wifi_changed, 0), "esp_event_handler_register network_wifi_changed") ||
        !network_is_ok(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, network_got_address, 0), "esp_event_handler_register network_got_address") ||
        !network_is_ok(esp_wifi_set_mode(WIFI_MODE_STA), "esp_wifi_set_mode") ||
        !network_is_ok(esp_wifi_set_config(WIFI_IF_STA, &config), "esp_wifi_set_config") ||
        !network_is_ok(esp_wifi_set_ps(network_is_low_power ? WIFI_PS_MIN_MODEM : WIFI_PS_NONE), "esp_wifi_set_ps") ||
        !network_is_ok(esp_wifi_start(), "esp_wifi_start"))
    {
        return 0;
    }

    xSemaphoreTake(network_has_address, portMAX_DELAY);
    return 1;
}