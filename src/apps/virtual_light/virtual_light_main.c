#include "base/base.h"
#include "device/device.h"
#include "loop/loop.h"
#include "platform/platform.h"

#include <stdio.h>

#define VIRTUAL_LIGHT_BROKER_IP "127.0.0.1"
#define VIRTUAL_LIGHT_BROKER_PORT 1883
#define VIRTUAL_LIGHT_ID "tnn-sim-1"

internal Device virtual_light_device;

int main(const int argc, char **argv)
{
    setvbuf(stdout, 0, _IOLBF, 0);

    u64 port = VIRTUAL_LIGHT_BROKER_PORT;
    if (argc > 1 && !cstr_to_u64_range(argv[1], 1, 65535, &port))
    {
        LOG_ERROR("usage %s [port(default '%d')]", argv[0], VIRTUAL_LIGHT_BROKER_PORT);
        return 1;
    }

    Device *device = &virtual_light_device;
    device_create(device, STR(VIRTUAL_LIGHT_ID), STR("TNN virtual light"));
    const DeviceNodeRef light = device_add_node(device, STR("light"), STR("Light"));
    const DevicePropertyRef on = device_add_property(device, light, STR("on"), STR("On"), HOMIE_DATATYPE_BOOLEAN);
    device_property_is_settable(device, on, 1);
    device_property_has_target(device, on, 1);
    device_set_bool(device, on, 0);

    if (!device_connect(device, VIRTUAL_LIGHT_BROKER_IP, VIRTUAL_LIGHT_BROKER_PORT))
    {
        return 1;
    }

    printf("Press Enter or Ctrl+C to disconnect\n");
    loop_watch(&device->client.loop, platform_stdin());
    b32 ok = 1;
    while (ok && device_wait(device))
    {
        if (loop_is_readable(&device->client.loop, platform_stdin()))
        {
            break;
        }

        DeviceEvent event = {0};
        while (ok && device_next(device, &event))
        {
            if (event.property_ref == on)
            {
                printf("light/on = %s\n", event.boolean ? "true" : "false");
                ok = device_set_bool(device, on, event.boolean);
            }
        }
    }

    const int exit_code = device_close(device, ok);
    if (exit_code == 0)
    {
        printf("disconnected\n");
    }
    return exit_code;
}