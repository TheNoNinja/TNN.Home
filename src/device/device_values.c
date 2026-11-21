#include "device/device_values.h"

internal b32 device_publish(Device *d, const DevicePropertyRef property, const HomieTopicKind kind)
{
    const DeviceProperty *p = &d->properties[property];
    u8 topic[HOMIE_TOPIC_MAX];
    return mqtt_client_publish(&d->client, device_topic(d, topic, kind, property), homie_value_str(kind == HOMIE_TOPIC_TARGET ? &p->target : &p->value), 1);   
}

b32 device_set_str(Device *d, DevicePropertyRef property_ref, str value)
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

    if (p->has_target)
    {
        homie_value_set(&p->target, payload);
    }
    
    homie_value_set(&p->value, payload);
    
    if (d->client.connection.state != MQTT_CONNECTION_CONNECTED)
    {
        return 1;
    }

    return (!p->has_target || device_publish(d, property_ref, HOMIE_TOPIC_TARGET)) && device_publish(d, property_ref, HOMIE_TOPIC_VALUE);
}

b32 device_set_bool(Device *d, DevicePropertyRef property_ref, b32 value)
{
    return device_set_str(d, property_ref, value ? STR("true") : STR("false"));
}

b32 device_set_i64(Device *d, DevicePropertyRef property_ref, i64 value)
{
    u8 digits[24];
    Writer w = writer_create(digits, sizeof(digits));
    write_i64_str(&w, value);
    return device_set_str(d, property_ref, writer_to_str(&w));
}

b32 device_values_publish(Device *d)
{
    b32 ok = 1;
    for (u32 i = 1; i <= d->property_count; i++)
    {
        const DeviceProperty *p = &d->properties[i];
        if (p->target.is_known)
        {
            ok = device_publish(d, (DevicePropertyRef)i, HOMIE_TOPIC_TARGET);
        }
        if (ok && p->value.is_known)
        {
            ok = device_publish(d, (DevicePropertyRef)i, HOMIE_TOPIC_VALUE);
        }
    }
    return ok;
}

