#include "led.h"

b32 led_start(void)
{
    return 1;
}

void led_set(const b32 is_on)
{
    UNUSED(is_on);
}