#include "apps/virtual_light/virtual_light.h"

#include <stdio.h>

void virtual_light_create(VirtualLight *light, const str id, const str name)
{
    Device *device = &light->device;
    device_create(device, id, name);
    const DeviceNodeRef node = device_add_node(device, STR("light"), STR("Virtual light"));
    light->is_on_ref = device_add_property(device, node, STR("is-on"),STR("Is on"), HOMIE_DATATYPE_BOOLEAN);
    device_property_is_settable(device, light->is_on_ref, 1);
    device_property_has_target(device, light->is_on_ref, 1);
    device_set_bool(device, light->is_on_ref, 0);
}

b32 virtual_light_update(VirtualLight* light)
{
    Device *device = &light->device;
    b32 ok = 1;
    DeviceEvent event;
    while (ok && device_next(device, &event))
    {
        if (event.property_ref == light->is_on_ref)
        {
            printf("light/is-on = %s\n", event.boolean ? "true" : "false");
            ok = device_set_bool(device, light->is_on_ref, event.boolean);
        }
    }
    return ok;
}
