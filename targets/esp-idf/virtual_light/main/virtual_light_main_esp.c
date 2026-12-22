#include "sdkconfig.h"
#include "apps/virtual_light/virtual_light.h"
#include "network.h"

internal VirtualLight virtual_light;

void app_main(void)
{
    if(!network_start())
    {
        return;
    }

    VirtualLight *light = &virtual_light;
    virtual_light_create(light, STR(CONFIG_VIRTUAL_LIGHT_ID), STR(CONFIG_VIRTUAL_LIGHT_NAME));
    Device *device = &light->device;
    b32 ok = device_connect(device, NETWORK_BROKER_IP, VIRTUAL_LIGHT_BROKER_PORT);
    while (ok && device_wait(device))
    {
        ok = virtual_light_update(light);
    }
    device_close(device, ok);
}