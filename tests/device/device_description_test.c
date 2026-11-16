#include "test.h"
#include "device/device.h"

internal Device device_test_description_device;

internal str device_test_description_id(u8 *buffer, const str prefix, const u32 number)
{
    Writer w = writer_create(buffer, 16);
    write_bytes(&w, prefix);
    write_u64_str(&w, number);
    return writer_to_str(&w);
}

void device_test_add(void)
{
    Device *d = &device_test_description_device;
    device_create(d, STR("tnn-test-1"), STR("Test device"));
    TEST_EXPECT(!d->has_error && d->node_count == 0 && d->property_count == 0);
    TEST_EXPECT_STR(homie_id_str(&d->id), STR("tnn-test-1"));
    TEST_EXPECT(d->name_length == 11 && d->name[0] == 'T');

    const str long_name = STR("a name with too many bytes, a bit more than a device can keep.");
    device_create(d, STR("TNN Test"), STR_EMPTY);
    TEST_EXPECT(d->has_error);
    device_create(d, STR("tnn-test-1"), long_name);
    TEST_EXPECT(long_name.length == 62 && d->has_error);
    device_create(d, STR("tnn-test-1"), STR_EMPTY);
    TEST_EXPECT(!d->has_error && d->name_length == 0);

    const DeviceNodeRef light = device_add_node(d, STR("light"), STR("Light"));
    const DeviceNodeRef room = device_add_node(d, STR("room"), STR_EMPTY);
    TEST_EXPECT(light == 1 && room == 2 && d->node_count == 2 && !d->has_error);
    TEST_EXPECT_STR(homie_id_str(&d->nodes[room].id), STR("room"));
    TEST_EXPECT(d->nodes[light].name_length == 5 && d->nodes[room].name_length == 0);

    TEST_EXPECT(device_add_node(d, STR("Light"), STR_EMPTY) == DEVICE_NODE_NIL && d->has_error);
    d->has_error = 0;
    TEST_EXPECT(device_add_node(d, STR("light"), STR_EMPTY) == DEVICE_NODE_NIL && d->has_error);
    d->has_error = 0;
    TEST_EXPECT(device_add_node(d, STR("hall"), long_name) == DEVICE_NODE_NIL && d->has_error);
    TEST_EXPECT(d->node_count == 2 && d->nodes[DEVICE_NODE_NIL].name_length == 0);

    d->has_error = 0;
    const DevicePropertyRef on    = device_add_property(d, light, STR("on"), STR("On"), HOMIE_DATATYPE_BOOLEAN);
    const DevicePropertyRef level = device_add_property(d, light, STR("level"), STR("Level"), HOMIE_DATATYPE_INTEGER);
    const DevicePropertyRef mode  = device_add_property(d, room, STR("mode"), STR_EMPTY, HOMIE_DATATYPE_ENUM);
    TEST_EXPECT(on == 1 && level == 2 && mode == 3 && d->property_count == 3);
    TEST_EXPECT(d->properties[mode].node_ref == room && d->properties[mode].datatype == HOMIE_DATATYPE_ENUM);
    TEST_EXPECT_STR(homie_id_str(&d->properties[level].id), STR("level"));
    TEST_EXPECT(device_add_property(d, room, STR("on"), STR_EMPTY, HOMIE_DATATYPE_BOOLEAN) == 4 && !d->has_error);

    const DevicePropertyRef nil = DEVICE_PROPERTY_NIL;
    TEST_EXPECT(device_add_property(d, light, STR("on"), STR_EMPTY, HOMIE_DATATYPE_BOOLEAN) == nil);
    TEST_EXPECT(device_add_property(d, light, STR("o n"), STR_EMPTY, HOMIE_DATATYPE_BOOLEAN) == nil);
    TEST_EXPECT(device_add_property(d, light, STR("x"), long_name, HOMIE_DATATYPE_BOOLEAN) == nil);
    TEST_EXPECT(device_add_property(d, light, STR("x"), STR_EMPTY, HOMIE_DATATYPE_NONE) == nil);
    TEST_EXPECT(d->has_error && d->property_count == 4);

#ifdef NDEBUG
    d->has_error = 0;
    TEST_EXPECT(device_add_property(d, (DeviceNodeRef)3, STR("x"), STR_EMPTY, HOMIE_DATATYPE_BOOLEAN) == nil);
    TEST_EXPECT(d->has_error);
    d->has_error = 0;
    TEST_EXPECT(device_add_property(d, DEVICE_NODE_NIL, STR("x"), STR_EMPTY, HOMIE_DATATYPE_BOOLEAN) == nil);
    TEST_EXPECT(d->has_error && d->property_count == 4);
#endif

    device_create(d, STR("tnn-test-1"), STR_EMPTY);
    u8 id[16];
    for (u32 i = 1; i <= DEVICE_NODE_MAX; i++)
    {
        TEST_EXPECT(device_add_node(d, device_test_description_id(id, STR("node-"), i), STR_EMPTY) == i);
    }
    TEST_EXPECT(!d->has_error && device_add_node(d, STR("one-more"), STR_EMPTY) == DEVICE_NODE_NIL && d->has_error);

    d->has_error = 0;
    for (u32 i = 1; i <= DEVICE_PROPERTY_MAX; i++)
    {
        const DeviceNodeRef node        = (DeviceNodeRef)(i % DEVICE_NODE_MAX + 1); // nodes 2, 3 ... 8, 1, 2 ...
        const str           property_id = device_test_description_id(id, STR("p-"), i);
        TEST_EXPECT(device_add_property(d, node, property_id, STR_EMPTY, HOMIE_DATATYPE_FLOAT) == i);
    }
    TEST_EXPECT(!d->has_error);
    const DeviceNodeRef first = (DeviceNodeRef)1;
    TEST_EXPECT(device_add_property(d, first, STR("one-more"), STR_EMPTY, HOMIE_DATATYPE_FLOAT) == DEVICE_PROPERTY_NIL);
    TEST_EXPECT(d->has_error && d->property_count == DEVICE_PROPERTY_MAX);

    device_create(d, STR("tnn-test-1"), STR_EMPTY);
    const DeviceNodeRef     lamp = device_add_node(d, STR("lamp"), STR_EMPTY);
    const DevicePropertyRef dim  = device_add_property(d, lamp, STR("dim"), STR("Dimmer"), HOMIE_DATATYPE_INTEGER);
    TEST_EXPECT(!d->properties[dim].is_settable && !d->properties[dim].has_target);
    device_property_is_settable(d, dim, 1);
    device_property_has_target(d, dim, 1);
    device_property_set_format(d, dim, STR("0:100:5"));
    device_property_set_unit(d, dim, STR("%"));
    const DeviceProperty *p = &d->properties[dim];
    TEST_EXPECT(p->is_settable && p->has_target && !d->has_error);
    TEST_EXPECT(p->format.has_min && p->format.integer_max == 100 && p->format.integer_step == 5);
    TEST_EXPECT_STR(homie_format_str(&p->format), STR("0:100:5"));
    TEST_EXPECT(p->unit_length == 1 && p->unit[0] == '%');

    device_property_set_format(d, dim, STR("100:0"));
    TEST_EXPECT(d->has_error && p->format.text_length == 0);
    d->has_error = 0;
    device_property_set_unit(d, dim, STR("12345678901234567"));
    TEST_EXPECT(d->has_error && p->unit_length == 1);
#ifdef NDEBUG
    d->has_error = 0;
    device_property_is_settable(d, DEVICE_PROPERTY_NIL, 1);
    TEST_EXPECT(d->has_error && d->properties[DEVICE_PROPERTY_NIL].is_settable);
    d->has_error = 0;
    device_property_set_format(d, (DevicePropertyRef)2, STR("0:1"));
    TEST_EXPECT(d->has_error && !d->properties[DEVICE_PROPERTY_NIL].is_settable);
    TEST_EXPECT(d->property_count == 1 && p->is_settable && p->format.text_length == 0);
#endif
}

void device_test_description(void)
{
    Device *d = &device_test_description_device;
    device_create(d, STR("tnn-sim-1"), STR("TNN virtual light"));
    const DeviceNodeRef light = device_add_node(d, STR("lamp"), STR("Lamp"));
    const DevicePropertyRef on = device_add_property(d, light, STR("on"), STR("On"), HOMIE_DATATYPE_BOOLEAN);
    device_property_is_settable(d, on, 1);
    device_property_has_target(d, on, 1);

    u8 json[DEVICE_DESCRIPTION_MAX];
    str description = device_description_build(d, json, sizeof(json));
    TEST_EXPECT_STR(description, STR(
        "{"
            "\"homie\":\"5.0\","
            "\"version\":2302010852,"
            "\"name\":\"TNN virtual light\","
            "\"nodes\":{"
                "\"lamp\":{"
                    "\"name\":\"Lamp\","
                    "\"properties\":{"
                        "\"on\":{"
                            "\"name\":\"On\","
                            "\"datatype\":\"boolean\","
                            "\"settable\":true"
                        "}"
                    "}"
                "}"
            "}"
        "}"
    ));

    device_create(d, STR("tnn-test-1"), STR("Test \"device\""));
    const DeviceNodeRef lamp = device_add_node(d, STR("lamp"), STR("Lamp"));
    const DeviceNodeRef room = device_add_node(d, STR("room"), STR_EMPTY);
    const DevicePropertyRef level = device_add_property(d, lamp, STR("level"), STR("Level"), HOMIE_DATATYPE_INTEGER);
    const DevicePropertyRef mode = device_add_property(d, room, STR("mode"), STR_EMPTY, HOMIE_DATATYPE_ENUM);
    const DevicePropertyRef power = device_add_property(d, lamp, STR("power"), STR_EMPTY, HOMIE_DATATYPE_FLOAT);
    device_property_is_settable(d, level, 1);
    device_property_set_format(d, level, STR("0:100:5"));
    device_property_set_unit(d, level, STR("%"));
    device_property_set_format(d, mode, STR("eco,comfort"));
    device_property_set_unit(d, power, STR("W"));
    description = device_description_build(d, json, sizeof(json));
    TEST_EXPECT(description.length > 0);

    HomieDescription parsed = {0};
    TEST_EXPECT(homie_description_parse(description, &parsed) && parsed.property_count == 3);
    const i32 found_level = homie_property_find(&parsed, STR("lamp"), STR("level"));
    TEST_EXPECT(found_level >= 0);
    if (found_level < 0)
    {
        return;
    }
    const HomieProperty *p = &parsed.properties[found_level];
    TEST_EXPECT(p->datatype == HOMIE_DATATYPE_INTEGER && p->is_settable && p->is_retained);
    TEST_EXPECT_STR(homie_format_str(&p->format), STR("0:100:5"));
    TEST_EXPECT_STR(homie_property_unit(p), STR("%"));
    const i32 found_mode = homie_property_find(&parsed, STR("room"), STR("mode"));
    TEST_EXPECT(found_mode >= 0 && !parsed.properties[found_mode].is_settable);
    TEST_EXPECT(homie_property_find(&parsed, STR("lamp"), STR("power")) >= 0);
    TEST_EXPECT(homie_property_find(&parsed, STR("room"), STR("level")) < 0);
    u64 index = 0;
    TEST_EXPECT(str_find(description, STR("\"name\":\"Test \\\"device\\\"\""), &index));

    const i64 version = parsed.version;
    TEST_EXPECT(homie_description_parse(device_description_build(d, json, sizeof(json)), &parsed));
    TEST_EXPECT(version > 0 && parsed.version == version);
    device_property_set_unit(d, power, STR("kW"));
    TEST_EXPECT(homie_description_parse(device_description_build(d, json, sizeof(json)), &parsed));
    TEST_EXPECT(version > 0 && parsed.version != version);    

    TEST_EXPECT(device_description_build(d, json, 100).length == 0);
    device_add_property(d, room, STR("scene"), STR_EMPTY, HOMIE_DATATYPE_ENUM);
    TEST_EXPECT(!d->has_error && device_description_build(d, json, sizeof(json)).length == 0);
    device_create(d, STR("tnn-test-1"), STR_EMPTY);
    device_add_node(d, STR("Lamp"), STR_EMPTY);
    TEST_EXPECT(d->has_error && device_description_build(d, json, sizeof(json)).length == 0);
}