#ifndef DEVICE_VALUES_H
#define DEVICE_VALUES_H

#include "device/device_description.h"

typedef struct DeviceEvent DeviceEvent;
struct DeviceEvent
{
    DevicePropertyRef property_ref;
    str payload;
    b32 boolean;
    i64 integer;
    f64 number;
    HomieColor color;
    str text;
};

b32 device_set_str(Device *d, DevicePropertyRef property_ref, str value);
b32 device_set_bool(Device *d, DevicePropertyRef property_ref, b32 value);
b32 device_set_i64(Device *d, DevicePropertyRef property_ref, i64 value);
b32 device_set_f64(Device *d, DevicePropertyRef property_ref, f64 value);
b32 device_set_color(Device *d, DevicePropertyRef property_ref, HomieColor value);
b32 device_set_datetime(Device *d, DevicePropertyRef property_ref, i64 ms);
b32 device_set_duration(Device *d, DevicePropertyRef property_ref, i64 seconds);

b32 device_get_bool(Device *d, DevicePropertyRef property_ref);

b32 device_values_publish(Device *d);
b32 device_next(Device *d, DeviceEvent *event);
b32 device_event_handle(Device *d, const DeviceEvent *event);

#endif