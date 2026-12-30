#ifndef DEVICE_TEST_H
#define DEVICE_TEST_H

#include "device/device.h"

typedef struct DeviceTestBroker DeviceTestBroker;
struct DeviceTestBroker 
{
    PlatformHandle end;
    MqttFramer framer;
    u8 bytes[KB(4)];
};

void device_test_start(Device *d, DeviceTestBroker *broker);
void device_test_start_on(Device *d, Loop *loop, DeviceTestBroker *broker);
b32 device_test_take(DeviceTestBroker *broker, MqttFixedHeader *header, str *body);
MqttPublish device_test_take_publish(DeviceTestBroker *broker);
void device_test_publish(const DeviceTestBroker *broker, str topic, str payload);

#endif