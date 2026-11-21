#ifndef DEVICE_CONNECTION_H
#define DEVICE_CONNECTION_H

#include "device/device_description.h"

b32 device_connect(Device *d, const char *ip, u16 port);
b32 device_announce(Device *d);
b32 device_wait(Device *d);
void device_subscribed(Device *d, u16 packet_id); 
int device_close(Device *d, b32 ok);

#endif