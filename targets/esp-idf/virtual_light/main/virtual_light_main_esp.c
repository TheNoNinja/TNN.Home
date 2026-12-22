#include <stdio.h>
#include "sdkconfig.h"

#include "network.h"

void app_main(void)
{
    if(!network_start())
    {
        return;
    }
    printf("%s: %s, broker as %s\n", CONFIG_VIRTUAL_LIGHT_ID, CONFIG_VIRTUAL_LIGHT_NAME, NETWORK_BROKER_IP);
}