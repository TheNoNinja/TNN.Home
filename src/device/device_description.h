#ifndef DEVICE_DESCRIPTION_H
#define DEVICE_DESCRIPTION_H

#include "base/base.h"
#include "homie/homie.h"
#include "mqtt/mqtt.h"

#define DEVICE_NODE_MAX 8
#define DEVICE_PROPERTY_MAX 16
#define DEVICE_NAME_MAX 48
#define DEVICE_RX_MAX KB(8)
#define DEVICE_RX_PACKET_MAX KB(4)
#define DEVICE_TX_MAX KB(4)
#define DEVICE_DESCRIPTION_MAX KB(2)
#define DEVICE_KEEP_ALIVE_SECONDS 10
#define DEVICE_ALERT_MAX 4
#define DEVICE_ALERT_MESSAGE_MAX 128
#define DEVICE_DOMAIN "homie"

enum DeviceNodeRef
{
    DEVICE_NODE_NIL = 0,
};
typedef enum DeviceNodeRef DeviceNodeRef;

enum DevicePropertyRef
{
    DEVICE_PROPERTY_NIL = 0,
};
typedef enum DevicePropertyRef DevicePropertyRef;

typedef struct DeviceAlert DeviceAlert;
struct DeviceAlert
{
    HomieId id;
    u8 message[DEVICE_ALERT_MESSAGE_MAX];
    u8 message_length;
    b32 is_raised;
    b32 is_unsent;
};

typedef struct DeviceProperty DeviceProperty;
struct DeviceProperty
{
    DeviceNodeRef node_ref;
    HomieId id;
    u8 name[DEVICE_NAME_MAX];
    u8 name_length;
    HomieDatatype datatype;
    HomieFormat format;
    u8 unit[HOMIE_UNIT_MAX];
    u8 unit_length;
    b32 is_settable;
    b32 is_retained;
    b32 has_target;
    b32 is_target_pending;
    HomieValue value;
    HomieValue target;
};

typedef struct DeviceNode DeviceNode;
struct DeviceNode
{
    HomieId id;
    u8 name[DEVICE_NAME_MAX];
    u8 name_length;
};

typedef struct Device Device;
struct Device
{
    MqttClient client;
    HomieId id;
    u8 name[DEVICE_NAME_MAX];
    u8 name_length;
    DeviceNode nodes[DEVICE_NODE_MAX + 1];
    u32 node_count;
    DeviceProperty properties[DEVICE_PROPERTY_MAX + 1];
    u32 property_count;
    DeviceAlert alerts[DEVICE_ALERT_MAX];
    u32 alert_count;
    u8 will_topic[HOMIE_TOPIC_MAX];
    u16 set_subscription;
    b32 should_announce;
    b32 has_error;
    b32 has_failed;
    u8 rx[DEVICE_RX_MAX];
    u8 tx[DEVICE_TX_MAX];
    u8 description[DEVICE_DESCRIPTION_MAX];
};

void device_create(Device *d, str id, str name);
DeviceNodeRef device_add_node(Device *d, str id, str name);
DevicePropertyRef device_add_property(Device *d, DeviceNodeRef node_ref, str id, str name, HomieDatatype datatype);
DevicePropertyRef device_property_find(const Device *d, str node, str property);
DeviceProperty *device_property_at(Device *d, DevicePropertyRef property_ref);
void device_property_is_settable(Device *d, DevicePropertyRef property_ref, b32 is_settable);
void device_property_has_target(Device *d, DevicePropertyRef property_ref, b32 has_target);
void device_property_is_retained(Device *d, DevicePropertyRef property_ref, b32 is_retained);
void device_property_set_format(Device *d, DevicePropertyRef property_ref, str format);
void device_property_set_unit(Device *d, DevicePropertyRef property_ref, str unit);
str device_description_build(const Device *d, u8 *buffer, u64 capacity);
str device_topic(const Device *d, u8 *buffer, HomieTopicKind kind, DevicePropertyRef property);
void device_nil_check(Device *d);

#endif