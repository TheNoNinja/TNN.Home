#ifndef DEVICE_CONNECTION_H
#define DEVICE_CONNECTION_H

#include "loop/loop.h"

#include "device/device_description.h"

enum DeviceLogLevel 
{
    DEVICE_LOG_DEBUG,
    DEVICE_LOG_INFO,
    DEVICE_LOG_WARN,
    DEVICE_LOG_ERROR,
    DEVICE_LOG_FATAL,
};
typedef enum DeviceLogLevel DeviceLogLevel;

b32 device_connect(Device *d, Loop *loop, const char *ip, u16 port);
b32 device_announce(Device *d);
void device_before_wait(Device *d);
b32 device_wait(Device *d);
void device_after_wait(Device *d);
void device_subscribed(Device *d, u16 packet_id);
b32 device_is_connected(const Device *d);
b32 device_log(Device *d, DeviceLogLevel level, str message);
b32 device_alert(Device *d, str id, str message);
b32 device_alert_clear(Device *d, str id);
int device_close(Device *d, b32 ok);

#endif