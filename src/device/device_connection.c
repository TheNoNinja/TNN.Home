#include "device/device_connection.h"
#include "device/device_values.h"

internal b32 device_state_publish(Device *d, const str state)
{
    u8 topic[HOMIE_TOPIC_MAX];
    return mqtt_client_publish(&d->client, device_topic(d, topic, HOMIE_TOPIC_STATE, DEVICE_PROPERTY_NIL), state, 1);
}

b32 device_announce(Device *d)
{
    const str description = device_description_build(d, d->description, DEVICE_DESCRIPTION_MAX);
    if (description.length == 0)
    {
        return 0;
    }
    u8 topic[HOMIE_TOPIC_MAX];
    b32 ok = device_state_publish(d, STR("init"));
    ok = ok && mqtt_client_publish(&d->client, device_topic(d, topic, HOMIE_TOPIC_DESCRIPTION, DEVICE_PROPERTY_NIL), description, 1);
    ok = ok && device_values_publish(d);

    b32 has_settable = 0;
    for (u32 i = 1; i <= d->property_count; i++)
    {
        if (d->properties[i].is_settable)
        {
            has_settable = 1;
            break;
        }
    }
    if (!has_settable)
    {
        return ok && device_state_publish(d, STR("ready"));
    }

    const HomieTopic filter = { .kind = HOMIE_TOPIC_SET, .domain = STR(DEVICE_DOMAIN), .device = homie_id_str(&d->id), .node = STR("+"), .property = STR("+") };
    d->set_subscription = ok ? mqtt_connection_subscribe(&d->client.connection, homie_topic_build(topic, sizeof(topic), &filter)) : 0;
    return d->set_subscription != 0;
}

b32 device_connect(Device *d, const char *ip, const u16 port)
{
    device_nil_check(d);
    if (d->has_error)
    {
        LOG_ERROR("device '%.*s' not connecting as device configuration has errors", STR_FMT(homie_id_str(&d->id)));
        return 0;
    }

    d->client = mqtt_client_create(d->rx, DEVICE_RX_MAX, DEVICE_RX_PACKET_MAX, d->tx, DEVICE_TX_MAX);
    d->has_failed = 0;
    u8 topic[HOMIE_TOPIC_MAX];
    if (!mqtt_client_connect(&d->client, ip, port, homie_id_str(&d->id), DEVICE_KEEP_ALIVE_SECONDS, device_topic(d, topic, HOMIE_TOPIC_STATE, DEVICE_PROPERTY_NIL), STR("lost")))
    {
        return 0;
    }
    if (!device_announce(d))
    {
        mqtt_client_close(&d->client, 0);
        return 0;
    }
    return 1;
}

b32 device_wait(Device *d)
{
    device_nil_check(d);
    return !d->has_failed && mqtt_client_wait(&d->client);
}

void device_subscribed(Device *d, const u16 packet_id)
{
    if (d->set_subscription == 0 || packet_id != d->set_subscription)
    {
        LOG_WARN("device '%.*s' a SUBACK for packet id %d received but it is not our /set SUBSCRIBE packet id", STR_FMT(homie_id_str(&d->id)), packet_id);
        return;
    }
    d->set_subscription = 0;
    if (!device_state_publish(d, STR("ready")))
    {
        d->has_failed = 1;
    }
}

int device_close(Device *d, const b32 ok)
{
    const b32 has_send_disconnected = ok && !d->has_failed && !d->client.has_failed && device_state_publish(d, STR("disconnected"));
    return mqtt_client_close(&d->client, has_send_disconnected);
}