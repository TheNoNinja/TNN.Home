#include "apps/controller/controller.h"

#include <stdio.h>

ControllerDevice *controller_device_find(Controller *c, const HomieTopic *t)
{
    for (u32 i = 0; i < CONTROLLER_DEVICE_MAX; i++)
    {
        ControllerDevice *d = &c->devices[i];
        if (d->id.length > 0 && str_equal(homie_id_str(&d->id), t->device) && str_equal(homie_id_str(&d->domain), t->domain))
        {
            return d;
        }
    }
    return 0;
}

ControllerDevice *controller_device_add(Controller *c, const HomieTopic *t)
{
    for (u32 i = 0; i < CONTROLLER_DEVICE_MAX; i++)
    {
        ControllerDevice *d = &c->devices[i];
        if (d->id.length == 0)
        {
            d->domain = homie_id_copy(t->domain);
            d->id = homie_id_copy(t->device);
            return d;
        }
    }
    LOG_WARN("the device table is full (%d devices): %.*s ignored", CONTROLLER_DEVICE_MAX, STR_FMT(t->device));
    return 0;
}

ControllerDevice * controller_device_find_id(Controller *c, const str id)
{
    for (u32 i = 0; i < CONTROLLER_DEVICE_MAX; i++)
    {
        ControllerDevice *d = &c->devices[i];
        if (d->id.length > 0 && str_equal(homie_id_str(&d->id), id))
        {
            return d;
        }
    }    
    return 0;
}

internal void controller_devices_list_property(const HomieProperty *p, const HomieValue *v)
{
    const str node = homie_id_str(&p->node);
    const str id = homie_id_str(&p->id);
    const str datatype = homie_datatype_name(p->datatype);
    const str format = homie_format_str(&p->format);
    const str unit = homie_property_unit(p);

    printf("  %.*s/%.*s %.*s", STR_FMT(node), STR_FMT(id), STR_FMT(datatype));
    if (format.length > 0)
    {
        printf(" format %.*s", STR_FMT(format));
    }
    if (unit.length > 0)
    {
        printf(" unit %.*s", STR_FMT(unit));
    }
    printf("%s%s", p->is_settable ? " settable" : "", p->is_retained ? "" : " not retained");

    if (v->is_known)
    {
        str text = homie_value_str(v);
        if (p->datatype == HOMIE_DATATYPE_STRING)
        {
            homie_string_parse(text, &text);
        }
        printf(" = %.*s\n", STR_FMT(text));
    }
    else
    {
        printf(" (no value)\n"); 
    }
}

void controller_devices_list(const Controller *c)
{
    u32 count = 0;
    for (u32 i = 0; i < CONTROLLER_DEVICE_MAX; i++)
    {
        const ControllerDevice *d = &c->devices[i];
        if (d->id.length == 0)
        {
            continue;
        }
        const str id = homie_id_str(&d->id);
        const str domain = homie_id_str(&d->domain);
        const str state = homie_state_name(d->state);

        if(d->is_described)
        {
            const u32 properties = d->description.property_count;
            printf("%.*s %.*s (domain %.*s, description version %lld, %u propert%s)\n", STR_FMT(id), STR_FMT(state), STR_FMT(domain), (long long)d->description.version, properties, properties == 1 ? "y" : "ies");
        }
        else 
        {
            printf("%.*s %.*s (domain %.*s, no $description yet)\n", STR_FMT(id), STR_FMT(state), STR_FMT(domain));
        }
        for (u32 p = 0; p < d->description.property_count; p++)
        {
            controller_devices_list_property(&d->description.properties[p], &d->values[p]);
        }
        count += 1;
    }
    printf("%u device%s\n", count, count == 1 ? "" : "s");
}

void controller_devices_clear(Controller *c)
{
    for (u32 i = 0; i < CONTROLLER_DEVICE_MAX; i++)
    {
        ControllerDevice *d = &c->devices[i];
        if (d->id.length > 0)
        {
            controller_events_device_removed(c, d);
            *d = (ControllerDevice){0};
        }
    }
}