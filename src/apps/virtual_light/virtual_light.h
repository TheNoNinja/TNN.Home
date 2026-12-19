#ifndef VIRTUAL_LIGHT_H
#define VIRTUAL_LIGHT_H

#include "base/base.h"
#include "device/device.h"

#define VIRTUAL_LIGHT_BROKER_PORT 1883
#include "device/device_description.h"

typedef struct VirtualLight VirtualLight;
struct VirtualLight
{
    Device device;
    DevicePropertyRef isOn;
};

void virtual_light_create(VirtualLight* light, str id, str name);
b32 virtual_light_update(VirtualLight* light);

#endif
