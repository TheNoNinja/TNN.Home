#include "base/base.h"
#include "device/device.h"
#include "loop/loop.h"
#include "platform/platform.h"

#include <stdio.h>

#define VIRTUAL_DATATYPES_BROKER_IP "127.0.0.1"
#define VIRTUAL_DATATYPES_BROKER_PORT 1883
#define VIRTUAL_DATATYPES_ID "tnn-sim-2"
#define VIRTUAL_DATATYPES_RAMP_MS 25
#define VIRTUAL_DATATYPES_RAMP_STEP 5
#define VIRTUAL_DATATYPES_LEVEL_FULL 100

internal Device virtual_datatypes_device;

int main(const int argc, char **argv)
{
    setvbuf(stdout, 0, _IOLBF, 0);
    u64 port = VIRTUAL_DATATYPES_BROKER_PORT;
    if (argc > 1 && !cstr_to_u64_range(argv[1], 1, 65535, &port))
    {
        LOG_ERROR("usage %s [port(default '%d')]", argv[0], VIRTUAL_DATATYPES_BROKER_PORT);
        return 1;
    }

    Device *device = &virtual_datatypes_device;
    device_create(device, STR(VIRTUAL_DATATYPES_ID), STR("TNN virtual datatypes"));
    const DeviceNodeRef lamp  = device_add_node(device, STR("lamp"), STR("Lamp"));
    const DeviceNodeRef panel = device_add_node(device, STR("panel"), STR("Panel")); 
    const DevicePropertyRef on     = device_add_property(device, lamp, STR("on"), STR("On"), HOMIE_DATATYPE_BOOLEAN);
    const DevicePropertyRef level  = device_add_property(device, lamp, STR("level"), STR("Level"), HOMIE_DATATYPE_INTEGER);
    const DevicePropertyRef warmth = device_add_property(device, lamp, STR("warmth"), STR("Warmth"), HOMIE_DATATYPE_FLOAT);
    const DevicePropertyRef mode   = device_add_property(device, lamp, STR("mode"), STR("Mode"), HOMIE_DATATYPE_ENUM);
    const DevicePropertyRef color  = device_add_property(device, lamp, STR("color"), STR("Color"), HOMIE_DATATYPE_COLOR);
    const DevicePropertyRef wake   = device_add_property(device, lamp, STR("wake"), STR("Wake"), HOMIE_DATATYPE_DATETIME);
    const DevicePropertyRef timer  = device_add_property(device, lamp, STR("timer"), STR("Timer"), HOMIE_DATATYPE_DURATION);
    const DevicePropertyRef label  = device_add_property(device, lamp, STR("label"), STR("Label"), HOMIE_DATATYPE_STRING);
    const DevicePropertyRef scene  = device_add_property(device, lamp, STR("scene"), STR("Scene"), HOMIE_DATATYPE_JSON);
    const DevicePropertyRef button = device_add_property(device, panel, STR("button"), STR("Button"), HOMIE_DATATYPE_ENUM);
    device_property_set_format(device, level, STR("0:100:5"));
    device_property_set_unit(device, level, STR("%"));
    device_property_has_target(device, level, 1);
    device_property_set_format(device, warmth, STR("0:1:0.25"));
    device_property_set_format(device, mode, STR("eco,comfort"));
    device_property_set_format(device, color, STR("rgb,hsv"));
    device_property_set_format(device, button, STR("pressed"));
    device_property_is_retained(device, button, 0);

    const DevicePropertyRef settable[] = { on, level, warmth, mode, color, wake, timer, label, scene };
    for (u32 i = 0; i < ARRAY_COUNT(settable); i++)
    {
        device_property_is_settable(device, settable[i], 1);
    }

    const HomieColor white = { HOMIE_COLOR_RGB, { 255, 255, 255 } };
    device_set_bool(device, on, 0);
    device_set_i64(device, level, 0);
    device_set_f64(device, warmth, 0.5);
    device_set_str(device, mode, STR("eco"));
    device_set_color(device, color, white);
    device_set_datetime(device, wake, 1767250800000);
    device_set_duration(device, timer, 30 * TIME_S_PER_M);
    device_set_str(device, label, STR("Desk lamp"));
    device_set_str(device, scene, STR("{\"name\":\"reading\"}"));

    Loop loop = loop_create();
    if (!device_connect(device, &loop, VIRTUAL_DATATYPES_BROKER_IP, (u16)port))
    {
        return 1;
    }

    printf("b+Enter for button press; Enter or Ctrl+C to disconnect\n");
    loop_watch(&loop, platform_stdin());
    const u32 ramp = loop_timer_add(&loop);
    i64 level_now = 0;
    i64 level_target = 0;
    b32 has_alert = 0;
    b32 ok = 1;
    while (ok && device_wait(device))
    {
        if (loop_is_readable(&loop, platform_stdin()))
        {
            u8 line[64];
            const i64 count = platform_receive(platform_stdin(), (str){ line, sizeof(line) });
            if (count <= 0 || line[0] == '\n')
            {
                break;
            }
            printf("panel/button = pressed\n");
            ok = device_set_str(device, button, STR("pressed"));
        }

        DeviceEvent event = {0};
        while (ok && device_next(device, &event))
        {
            printf("lamp/%.*s = %.*s\n", STR_FMT(homie_id_str(&device->properties[event.property_ref].id)), STR_FMT(event.payload));
            ok = device_event_handle(device, &event);

            if (event.property_ref == level)
            {
                level_target = event.integer;
                loop_timer_repeat(&loop, ramp, VIRTUAL_DATATYPES_RAMP_MS);
            }
        }

        if (ok && loop_has_timer_fired(&loop, ramp))
        {
            i64 step = level_target - level_now;
            if (step > VIRTUAL_DATATYPES_RAMP_STEP)
            {
                step = VIRTUAL_DATATYPES_RAMP_STEP;
            }
            if (step < -VIRTUAL_DATATYPES_RAMP_STEP)
            {
                step = - VIRTUAL_DATATYPES_RAMP_STEP;
            }

            level_now += step;
            printf("lamp/level -> %d\n", (int)level_now);
            ok = device_set_i64(device, level, level_now);
            const b32 is_full = level_now == VIRTUAL_DATATYPES_LEVEL_FULL;
            if (ok && is_full && !has_alert)
            {
                ok = device_alert(device, STR("full-power"), STR("The lamp runs at full power"));
            }
            if (ok && !is_full && has_alert)
            {
                ok = device_alert_clear(device, STR("full-power"));
            }
            has_alert = is_full;
            if (ok && level_now == level_target)
            {
                loop_timer_stop(&loop, ramp);
                ok = device_log(device, DEVICE_LOG_INFO, STR("The level reached its target"));
            }
        }
    }

    if (ok && has_alert)
    {
        ok = device_alert_clear(device, STR("full-power"));
    }

    const int exit_code = device_close(device, ok);
    if (exit_code == 0)
    {
        printf("disconnected\n");
    }
    return exit_code;
}