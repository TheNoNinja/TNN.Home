#include <esp_eth.h>
#include <esp_event.h>
#include <esp_netif.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "network.h"

internal SemaphoreHandle_t network_has_address;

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

void network_use_low_power(void) {}

b32 network_start(void)
{
    network_has_address = xSemaphoreCreateBinary();
    if (!network_has_address)
    {
        LOG_ERROR("xSemaphoreCreateBinary: no memeory for the semaphore");
        return 0;
    }

    if (!network_is_ok(esp_netif_init(), "esp_netif_init") || !network_is_ok(esp_event_loop_create_default(), "esp_event_loop_create_default"))
    {
        return 0;
    }

    const eth_mac_config_t mac_config = ETH_MAC_DEFAULT_CONFIG();
    eth_phy_config_t phy_config = ETH_PHY_DEFAULT_CONFIG();
    phy_config.autonego_timeout_ms = 100;
    const esp_eth_config_t config = ETH_DEFAULT_CONFIG(esp_eth_mac_new_openeth(&mac_config), esp_eth_phy_new_generic(&phy_config));
    esp_eth_handle_t driver = 0;
    const esp_netif_config_t netif_config = ESP_NETIF_DEFAULT_ETH();
    esp_netif_t *netif = esp_netif_new(&netif_config);
    if (!network_is_ok(esp_eth_driver_install(&config, &driver), "esp_eth_driver_install") || !network_is_ok(esp_netif_attach(netif, esp_eth_new_netif_glue(driver)), "esp_netif_attach") || 
        !network_is_ok(esp_event_handler_register(IP_EVENT, IP_EVENT_ETH_GOT_IP, network_got_address, 0), "esp_event_handler_register") || !network_is_ok(esp_eth_start(driver), "esp_eth_start"))
    {
        return 0;
    }
    xSemaphoreTake(network_has_address, portMAX_DELAY);
    return 1;
}