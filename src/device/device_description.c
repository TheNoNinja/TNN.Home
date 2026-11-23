#include "device/device_description.h"
#include "json/json.h"

#include <string.h>

internal b32 device_text_copy(u8 *field, u8 *field_length, const u64 capacity, const str text)
{
    if (text.length > capacity)
    {
        return 0;
    }
    if (text.length > 0)
    {
        memcpy(field, text.data, text.length);
    }
    *field_length = (u8)text.length;
    return 1;
}

void device_create(Device *d, const str id, const str name)
{
    memset(d, 0, sizeof(*d));
    if (!homie_id_valid(id))
    {
        LOG_ERROR("device '%.*s': deviceid is not a valid homie id(a-z, 0-9, and '-', with at most %d bytes)", STR_FMT(id), HOMIE_ID_MAX);
        d->has_error = 1;
        return;
    }
    d->id = homie_id_copy(id);
    if (!device_text_copy(d->name, &d->name_length, DEVICE_NAME_MAX, name))
    {
        LOG_ERROR("device '%.*s': name is longer than %d bytes", STR_FMT(id), DEVICE_NAME_MAX);
        d->has_error = 1;
    }
}

internal DeviceNodeRef device_node_find(const Device *d, const str id)
{
    for (u32 i = 1; i <= d->node_count; i++)
    {
        if (str_equal(homie_id_str(&d->nodes[i].id), id))
        {
            return (DeviceNodeRef)i;
        }
    }
    return DEVICE_NODE_NIL;
}

DevicePropertyRef device_property_find(const Device *d, const str node, const str property)
{
    for (u32 i = 1; i <= d->property_count; i++)
    {
        const DeviceProperty *p = &d->properties[i];
        if (str_equal(homie_id_str(&d->nodes[p->node_ref].id), node) && str_equal(homie_id_str(&p->id), property))
        {
            return (DevicePropertyRef)i;
        }
    }
    return DEVICE_PROPERTY_NIL;
}

DeviceNodeRef device_add_node(Device *d, const str id, const str name)
{
    if (d->node_count == DEVICE_NODE_MAX)
    {
        LOG_ERROR("device '%.*s' has no room for another node. Increase DEVICE_NODE_MAX (now %d)", STR_FMT(homie_id_str(&d->id)), DEVICE_NODE_MAX);
        goto error_handling;
    }
    else if (!homie_id_valid(id))
    {
        LOG_ERROR("device '%.*s' node '%.*s' id is invalid (a-z, 0-9, or '-' with at most %d bytes)", STR_FMT(homie_id_str(&d->id)), STR_FMT(id), HOMIE_ID_MAX);
        goto error_handling;
    }
    else if (device_node_find(d, id) != DEVICE_NODE_NIL)
    {
        LOG_ERROR("device '%.*s' already has a node with id '%.*s'", STR_FMT(homie_id_str(&d->id)), STR_FMT(id));
        goto error_handling;
    }
    else if (name.length > DEVICE_NAME_MAX)
    {
        LOG_ERROR("device '%.*s' node name '%.*s' can have %d bytes at most. Now it has %u", STR_FMT(homie_id_str(&d->id)), STR_FMT(name), DEVICE_NAME_MAX, (unsigned)name.length);
        goto error_handling;
    }

    d->node_count += 1;
    DeviceNode *n = &d->nodes[d->node_count];
    n->id = homie_id_copy(id);
    device_text_copy(n->name, &n->name_length, DEVICE_NAME_MAX, name);
    return (DeviceNodeRef)d->node_count;

    error_handling:
    d->has_error = 1;
    return DEVICE_NODE_NIL;
}

DevicePropertyRef device_add_property(Device *d, const DeviceNodeRef node_ref, const str id, const str name, const HomieDatatype datatype)
{
    if (node_ref == DEVICE_NODE_NIL || (u32)node_ref > d->node_count)
    {
        LOG_ERROR("device '%.*s' property '%.*s' node index %u does not exist (did device_add_node fail?)", STR_FMT(homie_id_str(&d->id)), STR_FMT(id), (unsigned)node_ref);
        ASSERT_DEBUG(0);
        goto error_handling;
    }
    else if (d->property_count == DEVICE_PROPERTY_MAX)
    {
        LOG_ERROR("device '%.*s' has no room for another property. Increase DEVICE_PROPERTY_MAX (now %d)", STR_FMT(homie_id_str(&d->id)), DEVICE_PROPERTY_MAX);
        goto error_handling;
    } 
    else if (!homie_id_valid(id))
    {
        LOG_ERROR("device '%.*s' property '%.*s' id is invalid (a-z, 0-9, or '-' with at most %d bytes)", STR_FMT(homie_id_str(&d->id)), STR_FMT(id), HOMIE_ID_MAX);
        goto error_handling;
    }
    else if (device_property_find(d, homie_id_str(&d->nodes[node_ref].id), id) != DEVICE_PROPERTY_NIL)
    {
        LOG_ERROR("device '%.*s' property '%.*s' is already added to node '%.*s'", STR_FMT(homie_id_str(&d->id)), STR_FMT(id), STR_FMT(homie_id_str(&d->nodes[node_ref].id)));
        goto error_handling;
    }
    else if (name.length > DEVICE_NAME_MAX)
    {
        LOG_ERROR("device '%.*s' property name '%.*s' can have %d bytes at most. Now it has %u", STR_FMT(homie_id_str(&d->id)), STR_FMT(name), DEVICE_NAME_MAX, (unsigned)name.length);
        goto error_handling;
    }
    else if (datatype == HOMIE_DATATYPE_NONE)
    {
        LOG_ERROR("device '%.*s' property name '%.*s' has no datatype", STR_FMT(homie_id_str(&d->id)), STR_FMT(name));
        goto error_handling;
    }

    d->property_count += 1;
    DeviceProperty *p = &d->properties[d->property_count];
    p->node_ref = node_ref;
    p->id = homie_id_copy(id);
    p->datatype = datatype;
    p->is_retained = 1;
    device_text_copy(p->name, &p->name_length, DEVICE_NAME_MAX, name);
    return (DevicePropertyRef)d->property_count;

    error_handling:
    d->has_error = 1;
    return DEVICE_PROPERTY_NIL;
}

internal b32 device_is_zero(const void *memory, const u64 count)
{
    const u8 *bytes = memory;
    for (u64 i = 0; i < count; i++)
    {
        if (bytes[i] != 0)
        {
            return 0;
        }
    }
    return 1;
}

void device_nil_check(Device *d)
{
    DeviceNode *node = &d->nodes[DEVICE_NODE_NIL];
    DeviceProperty *property = &d->properties[DEVICE_PROPERTY_NIL];
    if (!device_is_zero(node, sizeof(*node)) || !device_is_zero(property, sizeof(*property)))
    {
        LOG_ERROR("device %.*s: its nil node or nil property was written to", STR_FMT(homie_id_str(&d->id)));
        ASSERT_DEBUG(0);
        d->has_error = 1;
        memset(node, 0, sizeof(*node));
        memset(property, 0, sizeof(*property));
    }
}

DeviceProperty *device_property_at(Device *d, const DevicePropertyRef property_ref)
{
    device_nil_check(d);
    if (property_ref == DEVICE_PROPERTY_NIL || (u32)property_ref > d->property_count)
    {
        LOG_ERROR("device %.*s property %u does not exist (did device_add_property fail?)", STR_FMT(homie_id_str(&d->id)), (unsigned)property_ref);
        ASSERT_DEBUG(0);
        d->has_error = 1;
        return &d->properties[DEVICE_PROPERTY_NIL];
    }
    return &d->properties[property_ref];
}

void device_property_is_settable(Device *d, const DevicePropertyRef property_ref, const b32 is_settable)
{
    device_property_at(d, property_ref)->is_settable = is_settable;
}

void device_property_has_target(Device *d, const DevicePropertyRef property_ref, const b32 has_target)
{
    device_property_at(d, property_ref)->has_target = has_target;
}

void device_property_is_retained(Device *d, const DevicePropertyRef property_ref, const b32 is_retained)
{
    device_property_at(d, property_ref)->is_retained = is_retained;
}

void device_property_set_format(Device *d, const DevicePropertyRef property_ref, const str format)
{
    DeviceProperty *p = device_property_at(d, property_ref);
    if (p == &d->properties[DEVICE_PROPERTY_NIL])
    {
        return;
    }

    if (!homie_format_parse(p->datatype, format, &p->format))
    {
        LOG_ERROR("device '%.*s' property '%.*s' format '%.*s' is invalid for datatype %.*s", STR_FMT(homie_id_str(&d->id)), STR_FMT(homie_id_str(&p->id)), STR_FMT(format), STR_FMT(homie_datatype_name(p->datatype)));
        p->format = (HomieFormat){0};
        d->has_error = 1;
    }
}

void device_property_set_unit(Device *d, const DevicePropertyRef property_ref, const str unit)
{
    DeviceProperty *p = device_property_at(d, property_ref);
    if (!device_text_copy(p->unit, &p->unit_length, HOMIE_UNIT_MAX, unit))
    {
        LOG_ERROR("device '%.*s' property '%.*s' unit '%.*s' is longer than %d bytes", STR_FMT(homie_id_str(&d->id)), STR_FMT(homie_id_str(&p->id)), STR_FMT(unit), HOMIE_UNIT_MAX);
        d->has_error = 1;
    }
}

internal str device_text(const u8 *field, const u8 length)
{
    return (str) { (u8 *)field, length };
}

internal void device_description_write(const Device *d, JsonWriter *w, const i64 version)
{
    json_write_object_begin(w, STR_EMPTY);
    json_write_str(w, STR("homie"), STR("5.0"));
    json_write_i64(w, STR("version"), version);
    if (d->name_length > 0)
    {
        json_write_str(w, STR("name"), device_text(d->name, d->name_length));
    }
    json_write_object_begin(w, STR("nodes"));
    for(u32 n = 1; n <= d->node_count; n++)
    {
        const DeviceNode *node = &d->nodes[n];
        json_write_object_begin(w, homie_id_str(&node->id));
        if(node->name_length)
        {
            json_write_str(w, STR("name"), device_text(node->name, node->name_length));
        }

        json_write_object_begin(w, STR("properties"));
        for(u32 i = 1; i <= d->property_count; i++)
        {
            const DeviceProperty *p = &d->properties[i];
            if ((u32)p->node_ref != n)
            {
                continue;   
            }
            json_write_object_begin(w, homie_id_str(&p->id));
            if (p->name_length > 0)
            {
                json_write_str(w, STR("name"), device_text(p->name, p->name_length));
            }
            json_write_str(w, STR("datatype"), homie_datatype_name(p->datatype));
            if (p->format.text_length > 0)
            {
                json_write_str(w, STR("format"), homie_format_str(&p->format));
            }
            if (p->unit_length > 0)
            {
                json_write_str(w, STR("unit"), device_text(p->unit, p->unit_length));
            }
            if (p->is_settable)
            {
                json_write_bool(w, STR("settable"), 1);
            }
            if (!p->is_retained)
            {
                json_write_bool(w, STR("retained"), 0);
            }
            json_write_object_end(w);
        }        
        json_write_object_end(w);
        json_write_object_end(w);
    }
    json_write_object_end(w);
    json_write_object_end(w);
}

// http://www.isthe.com/chongo/tech/comp/fnv/
internal u32 device_hash(const str bytes)
{
    u32 hash = 2166136261u;
    for (u64 i = 0; i < bytes.length; i++)
    {
        hash ^= bytes.data[i];
        hash *= 16777619u;
    }
    return hash;
}

str device_description_build(const Device *d, u8 *buffer, const u64 capacity)
{
    if (d->has_error)
    {
        return STR_EMPTY;
    }
    for (u32 i = 1; i <= d->property_count; i++)
    {
        const DeviceProperty *p = &d->properties[i];
        const b32 needs_format = p->datatype == HOMIE_DATATYPE_ENUM || p->datatype == HOMIE_DATATYPE_COLOR;
        if (needs_format && p->format.text_length == 0)
        {
            LOG_ERROR("device '%.*s' property '%.*s' of type '%.*s' needs a format (device_property_set_format(...))", STR_FMT(homie_id_str(&d->id)), STR_FMT(homie_id_str(&p->id)), STR_FMT(homie_datatype_name(p->datatype)));
            return STR_EMPTY;
        }
    }

    JsonWriter w = json_writer_create(buffer, capacity);
    device_description_write(d, &w, 0);
    const u32 version_hash = device_hash(writer_to_str(&w.out));
     w = json_writer_create(buffer, capacity);
    device_description_write(d, &w, version_hash);
    if (w.out.has_overflown)
    {
        LOG_ERROR("device '%.*s' description does not fit in %u bytes", STR_FMT(homie_id_str(&d->id)), (unsigned)capacity);
        return STR_EMPTY;
    }
    return writer_to_str(&w.out);
}

str device_topic(const Device *d, u8 *buffer, const HomieTopicKind kind, const DevicePropertyRef property)
{
    HomieTopic t = { .kind = kind, .domain = STR(DEVICE_DOMAIN), .device = homie_id_str(&d->id) };
    if (property != DEVICE_PROPERTY_NIL && (u32)property <= d->property_count)
    {
        const DeviceProperty *p = &d->properties[property];
        t.node = homie_id_str(&d->nodes[p->node_ref].id);
        t.property = homie_id_str(&p->id);
    }
    return homie_topic_build(buffer, HOMIE_TOPIC_MAX, &t);
}