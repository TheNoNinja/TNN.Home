#include "apps/virtual_light/virtual_light.h"

#include <stdio.h>

#include "device/device_values.h"

void virtual_light_create(VirtualLight *light, const str id, const str name)
{
    Device *device = &light->device;
    device_create(device, id, name);
    const DeviceNodeRef node = device_add_node(device, STR("light"), STR("Virtual light"));
    light->isOn = device_add_property(device, node, STR("is-on"),STR("Is on"), HOMIE_DATATYPE_BOOLEAN);
    device_property_is_settable(device, light->isOn, 1);
    device_property_has_target(device, light->isOn, 1);
    device_set_bool(device, light->isOn, 0);
}

b32 virtual_light_update(VirtualLight* light)
{
    Device *device = &light->device;
    b32 ok = 1;
    DeviceEvent event;
    while (ok && device_next(device, &event))
    {
        if (event.property_ref == light->isOn)
        {
            printf("light/on = %s\n", event.property_ref ? "true" : "false");
            ok = device_set_bool(device, light->isOn, event.boolean);
        }
    }
    return ok;
}
