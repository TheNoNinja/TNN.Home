#include <driver/rmt_tx.h>
#include <esp_err.h>
#include <esp_rom_sys.h>
#include <sdkconfig.h>

#include "led.h"

#define LED_WS2812_ON_RED 32
#define LED_WS2812_ON_GREEN 12
#define LED_WS2812_ON_BLUE 2

#define LED_WS2812_TICKS_PER_SECOND 10000000
#define LED_WS2812_LATCH_US 300

internal rmt_channel_handle_t led_ws2812_channel;
internal rmt_encoder_handle_t led_ws2812_encoder;
internal b32 led_ws2812_is_on;

internal b32 led_ws2812_show(const u8 red, const u8 green, const u8 blue)
{
    const u8 bytes[3] = { red, green, blue };
    const rmt_transmit_config_t config = {0};
    esp_err_t error = rmt_transmit(led_ws2812_channel, led_ws2812_encoder, bytes, sizeof(bytes), &config);
    if (error == ESP_OK)
    {
        error = rmt_tx_wait_all_done(led_ws2812_channel, 100);
    }
    if (error != ESP_OK)
    {
        LOG_ERROR("Error setting led on GPOI %d: '%s'", CONFIG_LED_PIN, esp_err_to_name(error));
        return 0;
    }
    esp_rom_delay_us(LED_WS2812_LATCH_US);
    return 1;
}

b32 led_start(void)
{
    const rmt_tx_channel_config_t channel_config = {
        .gpio_num = CONFIG_LED_PIN,
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = LED_WS2812_TICKS_PER_SECOND,
        .mem_block_symbols = 64,
        .trans_queue_depth = 4,
    };

    const rmt_bytes_encoder_config_t encoder_config = {
        .bit0 = { .level0 = 1, .duration0 = 3, .level1 = 0, .duration1 = 9 },
        .bit1 = { .level0 = 1, .duration0 = 9, .level1 = 0, .duration1 = 3 },
        .flags.msb_first = 1,
    };

    esp_err_t error = rmt_new_tx_channel(&channel_config, &led_ws2812_channel);
    if (error == ESP_OK)
    {
        error = rmt_new_bytes_encoder(&encoder_config, &led_ws2812_encoder);
    }
    if (error == ESP_OK)
    {
        error = rmt_enable(led_ws2812_channel);
    }
    if (error != ESP_OK)
    {
        LOG_ERROR("the LED on GPIO %d: %s", CONFIG_LED_PIN, esp_err_to_name(error));
        return 0;
    }

    led_ws2812_is_on = 0;
    return led_ws2812_show(0, 0, 0);
}

void led_set(const b32 is_on)
{
    if (!is_on == !led_ws2812_is_on)
    {
        return;
    }
    led_ws2812_is_on = is_on;
    if (is_on)
    {
        led_ws2812_show(LED_WS2812_ON_RED, LED_WS2812_ON_GREEN, LED_WS2812_ON_BLUE);
    }
    else 
    {
        led_ws2812_show(0, 0, 0);
    }
}