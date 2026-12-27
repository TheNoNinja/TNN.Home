#include "device/device_values.h"
#include "device/device_connection.h"

internal b32 device_publish(Device *d, const DevicePropertyRef property, const HomieTopicKind kind)
{
    const DeviceProperty *p = &d->properties[property];
    u8 topic[HOMIE_TOPIC_MAX];
    return mqtt_client_publish(&d->client, device_topic(d, topic, kind, property), homie_value_str(kind == HOMIE_TOPIC_TARGET ? &p->target : &p->value), kind == HOMIE_TOPIC_TARGET || p->is_retained);   
}

internal b32 device_event_parse(const DeviceProperty *p, const str payload, DeviceEvent *event)
{
    switch (p->datatype)
    {
        case HOMIE_DATATYPE_NONE:
            return 0;
        case HOMIE_DATATYPE_BOOLEAN:
            event->boolean = str_equal(payload, STR("true"));
            return homie_payload_valid(p->datatype, &p->format, payload);
        case HOMIE_DATATYPE_INTEGER:
            return homie_integer_parse(&p->format, payload, &event->integer);
        case HOMIE_DATATYPE_FLOAT:
            return homie_float_parse(&p->format, payload, &event->number);
        case HOMIE_DATATYPE_ENUM:
            event->integer = homie_enum_find(&p->format, payload);
            event->text = payload;
            return event->integer >= 0;
        case HOMIE_DATATYPE_COLOR:
            return homie_color_parse(&p->format, payload, &event->color);
        case HOMIE_DATATYPE_DATETIME:
            return datetime_str_to_ms(payload, &event->integer);
        case HOMIE_DATATYPE_DURATION:
            return duration_str_to_s(payload, &event->integer);
        case HOMIE_DATATYPE_STRING:
            return homie_string_parse(payload, &event->text);
        case HOMIE_DATATYPE_JSON:
            event->text = payload;
            return homie_payload_valid(p->datatype, &p->format, payload);
    }
    return 0;
}

internal b32 device_values_equals(const DeviceProperty *p, const str a, const str b)
{
    DeviceEvent x = {0};
    DeviceEvent y = {0};
    if (!device_event_parse(p, a, &x) || !device_event_parse(p, b, &y))
    {
        return 0;
    }
    switch (p->datatype)
    {
        case HOMIE_DATATYPE_NONE:
            return 0;
        case HOMIE_DATATYPE_BOOLEAN:
            return x.boolean == y.boolean;
        case HOMIE_DATATYPE_INTEGER:
        case HOMIE_DATATYPE_ENUM:
        case HOMIE_DATATYPE_DATETIME:
        case HOMIE_DATATYPE_DURATION:
            return x.integer == y.integer;
        case HOMIE_DATATYPE_FLOAT:
            return float_equals(x.number, y.number);
        case HOMIE_DATATYPE_COLOR:
            return x.color.model == y.color.model && float_equals(x.color.values[0], y.color.values[0]) && float_equals(x.color.values[1], y.color.values[1]) && float_equals(x.color.values[2], y.color.values[2]);
        case HOMIE_DATATYPE_STRING:
        case HOMIE_DATATYPE_JSON:
            return str_equal(x.text, y.text);
    }
    return 0;
}

b32 device_set_str(Device *d, const DevicePropertyRef property_ref, const str value)
{
   DeviceProperty *p = device_property_at(d, property_ref);
    if (p == &d->properties[DEVICE_PROPERTY_NIL])
    {
        return 0;
    }

    const b32 is_empty_string = p->datatype == HOMIE_DATATYPE_STRING && value.length == 0;
    const str payload = is_empty_string ? STR("\0") : value;
    
    if (payload.length > HOMIE_VALUE_MAX)
    {
        LOG_WARN("device '%.*s' property '%.*s' has a value of %u bytes which is larger than the max of %u bytes", STR_FMT(homie_id_str(&d->id)), STR_FMT(homie_id_str(&p->id)), (unsigned)payload.length, HOMIE_VALUE_MAX);
        return 0;
    }

    if (!homie_payload_valid(p->datatype, &p->format, payload))
    {
        LOG_WARN("device '%.*s' property '%.*s' value '%.*s' is not valid %.*s%s%.*s", STR_FMT(homie_id_str(&d->id)), STR_FMT(homie_id_str(&p->id)), STR_FMT(value), STR_FMT(homie_datatype_name(p->datatype)), p->format.text_length > 0 ? " of format " : "", STR_FMT(homie_format_str(&p->format)));
        return 0;
    }

    const b32 has_new_target = p->has_target && !p->is_target_pending;
    if (has_new_target)
    {
        homie_value_set(&p->target, payload);
    }
    else if (p->is_target_pending && device_values_equals(p, homie_value_str(&p->target), payload))
    {
        p->is_target_pending = 0;
    }
    
    homie_value_set(&p->value, payload);
    
    if (p->is_unsent && p->is_retained)
    {
        return 1;
    }

    if (device_is_connected(d) && (!has_new_target || device_publish(d, property_ref, HOMIE_TOPIC_TARGET)) && device_publish(d, property_ref, HOMIE_TOPIC_VALUE))
    {
        return 1;
    }

    if(!p->is_retained)
    {
        LOG_WARN("device '%.*s' property '%.*s' no connection or queue is full", STR_FMT(homie_id_str(&d->id)), STR_FMT(homie_id_str(&p->id)));
        return 1;
    }
    p->is_unsent = 1;
    return 1;
}

b32 device_set_bool(Device *d, const DevicePropertyRef property_ref, const b32 value)
{
    return device_set_str(d, property_ref, value ? STR("true") : STR("false"));
}

b32 device_set_i64(Device *d, const DevicePropertyRef property_ref, const i64 value)
{
    u8 digits[24];
    Writer w = writer_create(digits, sizeof(digits));
    write_i64_str(&w, value);
    return device_set_str(d, property_ref, writer_to_str(&w));
}

b32 device_set_f64(Device *d, const DevicePropertyRef property_ref, const f64 value)
{
    u8 text[HOMIE_VALUE_MAX];
    Writer w = writer_create(text, sizeof(text));
    write_f64_str(&w, value);
    return device_set_str(d, property_ref, writer_to_str(&w));
}

b32 device_set_color(Device *d, const DevicePropertyRef property_ref, const HomieColor value)
{
    u8 text[HOMIE_VALUE_MAX];
    Writer w = writer_create(text, sizeof(text));
    homie_color_write(&w, &value);
    return device_set_str(d, property_ref, writer_to_str(&w));
}

b32 device_set_datetime(Device *d, const DevicePropertyRef property_ref, const i64 ms)
{
    u8 text[HOMIE_VALUE_MAX];
    Writer w = writer_create(text, sizeof(text));
    write_datetime_utc_str(&w, ms);
    return device_set_str(d, property_ref, writer_to_str(&w));
}

b32 device_set_duration(Device *d, const DevicePropertyRef property_ref, const i64 seconds)
{
    u8 text[HOMIE_VALUE_MAX];
    Writer w = writer_create(text, sizeof(text));
    write_duration_str(&w, seconds);
    return device_set_str(d, property_ref, writer_to_str(&w));
}

b32 device_get_bool(Device *d, const DevicePropertyRef property_ref)
{
    const DeviceProperty *p = device_property_at(d, property_ref);
    const b32 is_nil = p == &d->properties[DEVICE_PROPERTY_NIL];
    const b32 is_boolean = p->datatype == HOMIE_DATATYPE_BOOLEAN;
    if (!is_nil && !is_boolean)
    {
        LOG_ERROR("device '%.*s' property '%.*s'. device_get_bool needs a boolean property", STR_FMT(homie_id_str(&d->id)), STR_FMT(homie_id_str(&p->id)));
        ASSERT_DEBUG(is_boolean);
    }
    return is_boolean && str_equal(homie_value_str(&p->value), STR("true"));
}

b32 device_values_publish(Device *d)
{
    for (u32 i = 1; i <= d->property_count; i++)
    {
        DeviceProperty *p = &d->properties[i];
        if (!p->is_unsent)
        {
            continue;
        }
        if (!((!p->target.is_known || device_publish(d, (DevicePropertyRef)i, HOMIE_TOPIC_TARGET)) && (!p->value.is_known || !p->is_retained || device_publish(d, (DevicePropertyRef)i, HOMIE_TOPIC_VALUE))))
        {
            return 0;
        }
        p->is_unsent = 0;
    }
    return 1;
}

internal b32 device_set_handle(Device *d, const MqttPublish m, DeviceEvent *event)
{
    *event = (DeviceEvent){0};
    HomieTopic t = {0};
    if (!homie_topic_parse(m.topic, &t) || t.kind != HOMIE_TOPIC_SET || !str_equal(t.domain, STR(DEVICE_DOMAIN)) || !str_equal(t.device, homie_id_str(&d->id)))
    {
        LOG_WARN("device '%.*s' received a message on topic '%.*s' which is not theirs", STR_FMT(t.device), STR_FMT(m.topic));
        return 0;
    }

    const DevicePropertyRef property_ref = device_property_find(d, t.node, t.property);
    if (property_ref == DEVICE_PROPERTY_NIL)
    {
        LOG_WARN("device '%.*s' has no property for topic '%.*s'", STR_FMT(t.device), STR_FMT(m.topic));
        return 0;
    }

    DeviceProperty *property = &d->properties[property_ref];
    if (!property->is_settable)
    {
        LOG_WARN("device '%.*s' node '%.*s' property '%.*s' is not settable", STR_FMT(t.device), STR_FMT(t.node), STR_FMT(t.property));
        return 0;
    }

    if (m.payload.length > HOMIE_VALUE_MAX)
    {
        LOG_WARN("device '%.*s' node '%.*s' property '%.*s' recieved a value of %u bytes which is larger as the maximum of %u bytes", STR_FMT(t.device), STR_FMT(t.node), STR_FMT(t.property), (unsigned)m.payload.length, HOMIE_VALUE_MAX);
        return 0;
    }

    if (!device_event_parse(property, m.payload, event))
    {
        LOG_WARN("device '%.*s' node '%.*s' property '%.*s' value '%.*s' is no valid %.*s%s%.*s", STR_FMT(t.device), STR_FMT(t.node), STR_FMT(t.property), STR_FMT(m.payload), STR_FMT(homie_datatype_name(property->datatype)), property->format.text_length > 0 ? " of format " : "", STR_FMT(homie_format_str(&property->format)));
        return 0;
    }
    event->property_ref = property_ref;
    event->payload = m.payload;

    if (property->has_target)
    {
        homie_value_set(&property->target, m.payload);
        property->is_target_pending = 1;
        if (property->is_unsent || !device_publish(d, property_ref, HOMIE_TOPIC_TARGET))
        {
            property->is_unsent = 1;
        }
    }

    return 1;
}

b32 device_next(Device *d, DeviceEvent *event)
{
    MqttPacket packet = {0};
    while (mqtt_connection_next(&d->client.connection, &packet))
    {
        if (packet.type == MQTT_CONNACK)
        {
            d->should_announce = 1;
        }
        else if (packet.type == MQTT_SUBACK)
        {
            device_subscribed(d, packet.packet_id);
        }
        else if (packet.type == MQTT_PUBLISH && device_set_handle(d, packet.publish, event))
        {
            return 1;
        }
    }
    return 0;
}

b32 device_event_handle(Device *d, const DeviceEvent *event)
{
    const DeviceProperty *p = device_property_at(d, event->property_ref);
    if (p == &d->properties[DEVICE_PROPERTY_NIL] && p->datatype == HOMIE_DATATYPE_NONE)
    {
        return 0; 
    }

    if (p->is_settable && !p->has_target)
    {
        switch(p->datatype)
        {
            case HOMIE_DATATYPE_NONE:     break;
            case HOMIE_DATATYPE_BOOLEAN:  return device_set_bool(d, event->property_ref, event->boolean);
            case HOMIE_DATATYPE_INTEGER:  return device_set_i64(d, event->property_ref, event->integer);
            case HOMIE_DATATYPE_FLOAT:    return device_set_f64(d, event->property_ref, event->number);
            case HOMIE_DATATYPE_ENUM:
            case HOMIE_DATATYPE_STRING:
            case HOMIE_DATATYPE_JSON:     return device_set_str(d, event->property_ref, event->text); 
            case HOMIE_DATATYPE_COLOR:    return device_set_color(d, event->property_ref, event->color); 
            case HOMIE_DATATYPE_DATETIME: return device_set_datetime(d, event->property_ref, event->integer); 
            case HOMIE_DATATYPE_DURATION: return device_set_duration(d, event->property_ref, event->integer); 
        }
    }

    return 1;
}