#include "device/device_connection.h"
#include "device/device_values.h"

#include <string.h>

internal b32 device_state_publish(Device *d, const str state)
{
    u8 topic[HOMIE_TOPIC_MAX];
    return mqtt_client_publish(&d->client, device_topic(d, topic, HOMIE_TOPIC_STATE, DEVICE_PROPERTY_NIL), state, 1);
}

internal b32 device_named_publish(Device *d, const HomieTopicKind kind, const str name, const str payload, const b32 is_retained)
{
    if (!device_is_connected(d))
    {
        return 0;
    }
    u8 topic [HOMIE_TOPIC_MAX];
    const HomieTopic t = { .kind = kind, .domain = STR(DEVICE_DOMAIN), .device = homie_id_str(&d->id) , .name = name };
    return mqtt_client_publish(&d->client, homie_topic_build(topic, sizeof(topic), &t), payload, is_retained);
}

internal b32 device_alert_publish(Device *d, const u32 i)
{
    DeviceAlert *alert = &d->alerts[i];
    const str message = alert->is_raised ? (str){ alert->message, alert->message_length } : STR_EMPTY;
    alert->is_unsent = !device_named_publish(d, HOMIE_TOPIC_ALERT, homie_id_str(&alert->id), message, 1);
    if (alert->is_unsent)
    {
        return 0;
    } 
    if (!alert->is_raised)
    {
        d->alert_count -= 1;
        *alert = d->alerts[d->alert_count];
        d->alerts[d->alert_count] = (DeviceAlert){0};
    }
    return 1;
}

internal b32 device_unsent_publish(Device *d)
{
    if (!device_values_publish(d))
    {
        return 0;
    }

    for (u32 i = d->alert_count; i > 0; i--)
    {
        if (d->alerts[i - 1].is_unsent && !device_alert_publish(d, i - 1))
        {
            return 0;
        }
    }
    return 1;
}

b32 device_announce(Device *d)
{
    const str description = device_description_build(d, d->description, DEVICE_DESCRIPTION_MAX);
    if (description.length == 0)
    {
        return 0;
    }

    for (u32 i = 1; i<= d->property_count; i++)
    {
        d->properties[i].is_unsent = 1;
    }

    for (u32 i = 0; i < d->alert_count; i++)
    {
        d->alerts[i].is_unsent = 1;
    }

    u8 topic[HOMIE_TOPIC_MAX];
    b32 ok = device_state_publish(d, STR("init"));
    ok = ok && mqtt_client_publish(&d->client, device_topic(d, topic, HOMIE_TOPIC_DESCRIPTION, DEVICE_PROPERTY_NIL), description, 1);
    ok = ok && device_unsent_publish(d);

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

b32 device_connect(Device *d, Loop *loop, const char *ip, const u16 port)
{
    device_nil_check(d);
    if (d->has_error || device_description_build(d, d->description, DEVICE_DESCRIPTION_MAX).length == 0)
    {
        LOG_ERROR("device '%.*s' not connecting as device configuration has errors", STR_FMT(homie_id_str(&d->id)));
        return 0;
    }

    d->client = mqtt_client_create(loop, d->rx, DEVICE_RX_MAX, DEVICE_RX_PACKET_MAX, d->tx, DEVICE_TX_MAX);
    d->client.should_reconnect = 1;
    const str will_topic = device_topic(d, d->will_topic, HOMIE_TOPIC_STATE, DEVICE_PROPERTY_NIL);
    return mqtt_client_connect(&d->client, ip, port, homie_id_str(&d->id), DEVICE_KEEP_ALIVE_SECONDS, will_topic, STR("lost"));
}

internal void device_owed_publish(Device *d)
{
    device_nil_check(d);
    if (device_is_connected(d) && mqtt_connection_output(&d->client.connection).length == 0)
    {
        if (d->should_announce)
        {
            d->should_announce = !device_announce(d);
        }
        else
        {
            device_unsent_publish(d);
        }
    }
}

b32 device_wait(Device *d)
{
    device_owed_publish(d);
    return mqtt_client_wait(&d->client);
}

void device_before_wait(Device *d)
{
    device_owed_publish(d);
    mqtt_client_before_wait(&d->client);
}

void device_after_wait(Device *d)
{
    mqtt_client_after_wait(&d->client);
}

void device_subscribed(Device *d, const u16 packet_id)
{
    if (d->set_subscription == 0 || packet_id != d->set_subscription)
    {
        LOG_WARN("device '%.*s' a SUBACK for packet id %d received but it is not our /set SUBSCRIBE packet id", STR_FMT(homie_id_str(&d->id)), packet_id);
        return;
    }
    d->set_subscription = 0;
    d->should_announce = !device_state_publish(d, STR("ready"));
}

b32 device_is_connected(const Device *d)
{
    return d->client.connection.state == MQTT_CONNECTION_CONNECTED;
}

b32 device_log(Device *d, const DeviceLogLevel level, const str message)
{
    str name = STR_EMPTY;
    switch (level)
    {
        case DEVICE_LOG_DEBUG: name = STR("debug"); break;
        case DEVICE_LOG_INFO:  name = STR("info");  break;
        case DEVICE_LOG_WARN:  name = STR("warn");  break;
        case DEVICE_LOG_ERROR: name = STR("error"); break;
        case DEVICE_LOG_FATAL: name = STR("fatal"); break;
    }
    if (name.length == 0 || message.length == 0)
    {
        return 0;
    }
    if (device_named_publish(d, HOMIE_TOPIC_LOG, name, message, 0))
    {
        return 1;
    }
    if (device_is_connected(d) && mqtt_connection_output(&d->client.connection).length == 0)
    {
        return 0;
    }
    LOG_WARN("device '%.*s' has no connection or the queue is full", STR_FMT(homie_id_str(&d->id)));
    return 1;
}

internal u32 device_alert_find(const Device *d, const str id)
{
    u32 i = 0;
    while (i < d->alert_count && !str_equal(homie_id_str(&d->alerts[i].id), id))
    {
        i++;
    }
    return i;
    
}

b32 device_alert(Device *d, const str id, const str message)
{
    if (!homie_id_valid(id) || message.length == 0 || message.length > DEVICE_ALERT_MESSAGE_MAX)
    {
        LOG_WARN("device '%.*s' alert '%.*s' is invalid or has no message '%.*s'", STR_FMT(homie_id_str(&d->id)), STR_FMT(id), STR_FMT(message));
        return 0;
    }
    const u32 i = device_alert_find(d, id);
    if (i == d->alert_count)
    {
        if (d->alert_count == DEVICE_ALERT_MAX)
        {
            LOG_WARN("device '%.*s' to many alerts fired, skipping '%.*s'", STR_FMT(homie_id_str(&d->id)), STR_FMT(id));
            return 0;
        }
        d->alerts[i].id = homie_id_copy(id);
        d->alert_count += 1;
    }
    DeviceAlert *a = &d->alerts[i];
    memcpy(a->message, message.data, message.length);
    a->message_length = (u8)message.length;
    a->is_raised = 1;
    device_alert_publish(d, i);
    return 1;
}

b32 device_alert_clear(Device *d, const str id)
{
    if (!homie_id_valid(id))
    {
        LOG_WARN("device '%.*s' alert '%.*s' is invalid", STR_FMT(homie_id_str(&d->id)), STR_FMT(id));
        return 0;
    }
    const u32 i = device_alert_find(d, id);
    if (i == d->alert_count)
    {
        device_named_publish(d, HOMIE_TOPIC_ALERT, id, STR_EMPTY, 1);
        return 1;
    }
    d->alerts[i].is_raised = 0;
    device_alert_publish(d, i);
    return 1;
}

int device_close(Device *d, const b32 ok)
{
    const b32 has_send_disconnected = ok && !d->client.has_failed && device_is_connected(d) && device_state_publish(d, STR("disconnected"));
    return mqtt_client_close(&d->client, has_send_disconnected);
}