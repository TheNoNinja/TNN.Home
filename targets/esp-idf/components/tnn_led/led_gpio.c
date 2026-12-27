#include <driver/gpio.h>
#include <esp_err.h>
#include <sdkconfig.h>

#include "led.h"

b32 led_start(void)
{
    esp_err_t error = gpio_reset_pin(CONFIG_LED_PIN);
    if (error == ESP_OK)
    {
        error = gpio_set_direction(CONFIG_LED_PIN, GPIO_MODE_OUTPUT);
    }
    if (error == ESP_OK)
    {
        error = gpio_set_level(CONFIG_LED_PIN, 0);
    }
    if (error != ESP_OK)
    {
        LOG_ERROR("the LED on GPIO %d: %s", CONFIG_LED_PIN, esp_err_to_name(error));
        return 0;
    }
    return 1;
}

void led_set(const b32 is_on)
{
    gpio_set_level(CONFIG_LED_PIN, is_on ? 1 : 0);
}