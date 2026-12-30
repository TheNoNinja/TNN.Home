#include "apps/virtual_light/virtual_light.h"
#include "base/base.h"
#include "device/device.h"
#include "loop/loop.h"
#include "platform/platform.h"

#include <stdio.h>

#define VIRTUAL_LIGHT_BROKER_IP "127.0.0.1"
#define VIRTUAL_LIGHT_ID "tnn-sim-1"

internal VirtualLight virtual_light;

int main(const int argc, char **argv)
{
    setvbuf(stdout, 0, _IOLBF, 0);

    u64 port = VIRTUAL_LIGHT_BROKER_PORT;
    if (argc > 1 && !cstr_to_u64_range(argv[1], 1, 65535, &port))
    {
        LOG_ERROR("usage %s [port(default '%d')]", argv[0], VIRTUAL_LIGHT_BROKER_PORT);
        return 1;
    }

    VirtualLight *light = &virtual_light;
    virtual_light_create(light, STR(VIRTUAL_LIGHT_ID), STR("TNN Virtual light"));
    Device *device = &virtual_light.device;

    Loop loop = loop_create();
    if (!device_connect(device, &loop, VIRTUAL_LIGHT_BROKER_IP, port))
    {
        return 1;
    }

    printf("Press Enter or Ctrl+C to disconnect\n");
    loop_watch(&loop, platform_stdin());
    b32 ok = 1;
    while (ok && device_wait(device))
    {
        if (loop_is_readable(&loop, platform_stdin()))
        {
            break;
        }

        ok = virtual_light_update(light);
    }

    const int exit_code = device_close(device, ok);
    if (exit_code == 0)
    {
        printf("disconnected\n");
    }
    return exit_code;
}