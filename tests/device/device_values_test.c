#include "test.h"
#include "device/device_test.h"

#include <string.h>

internal Device device_test_values_device;

internal b32 device_test_values_sent(DeviceTestBroker *broker, const str topic, const str payload)
{
    const MqttPublish m = device_test_take_publish(broker);
    const str prefix = STR("homie/5/tnn-test-1/");
    return str_starts_with(m.topic, prefix) && str_equal(str_skip(m.topic, prefix.length), topic) && str_equal(m.payload, payload) && m.is_retained;
}

void device_test_values(void)
{
    Device *d = &device_test_values_device;
    DeviceTestBroker broker = {0};
    device_create(d, STR("tnn-test-1"), STR_EMPTY);
    const DeviceNodeRef light = device_add_node(d, STR("light"), STR_EMPTY);
    const DevicePropertyRef on = device_add_property(d, light, STR("on"), STR_EMPTY, HOMIE_DATATYPE_BOOLEAN);
    const DevicePropertyRef level = device_add_property(d, light, STR("level"), STR_EMPTY, HOMIE_DATATYPE_INTEGER);
    const DevicePropertyRef label = device_add_property(d, light, STR("label"), STR_EMPTY, HOMIE_DATATYPE_STRING);
    device_property_has_target(d, on, 1);
    device_property_set_format(d, level, STR("0:100:5"));

    TEST_EXPECT(device_set_bool(d, on, 0));
    TEST_EXPECT_STR(homie_value_str(&d->properties[on].value), STR("false"));
    TEST_EXPECT(!d->properties[level].value.is_known);

    device_test_start(d, &broker);
    TEST_EXPECT(device_announce(d));
    TEST_EXPECT(device_test_values_sent(&broker, STR("$state"), STR("init")));
    TEST_EXPECT(str_equal(device_test_take_publish(&broker).topic, STR("homie/5/tnn-test-1/$description")));
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/on/$target"), STR("false")));
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/on"), STR("false")));
    TEST_EXPECT(device_test_values_sent(&broker, STR("$state"), STR("ready")));

    TEST_EXPECT(device_set_bool(d, on, 1));
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/on/$target"), STR("true")));
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/on"), STR("true")));
    TEST_EXPECT(device_set_i64(d, level, 42));
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/level"), STR("42")));
    TEST_EXPECT(device_set_str(d, label, STR("Desk lamp")));
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/label"), STR("Desk lamp")));

    TEST_EXPECT(device_set_str(d, label, STR_EMPTY));
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/label"), STR("\0")));
    TEST_EXPECT(device_set_str(d, level, STR("100")));
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/level"), STR("100")));
    const str long_text = STR("abcdefghijklmnopqrstuvwxyz0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ123");
    TEST_EXPECT(!device_set_i64(d, level, 150));
    TEST_EXPECT(!device_set_str(d, on, STR("maybe")));
    TEST_EXPECT(!device_set_bool(d, level, 1));
    TEST_EXPECT(long_text.length == HOMIE_VALUE_MAX + 1 && !device_set_str(d, label, long_text));
#ifdef NDEBUG
    TEST_EXPECT(!d->has_error && !device_set_bool(d, DEVICE_PROPERTY_NIL, 1) && d->has_error);
    d->has_error = 0;
#endif
    TEST_EXPECT(device_test_take_publish(&broker).topic.length == 0);
    TEST_EXPECT_STR(homie_value_str(&d->properties[level].value), STR("100"));
    TEST_EXPECT_STR(homie_value_str(&d->properties[on].value), STR("true"));
    platform_close(&d->client.sock);
    platform_close(&broker.end);

    device_test_start(d, &broker);
    TEST_EXPECT(device_announce(d));
    device_test_take_publish(&broker);
    device_test_take_publish(&broker);
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/on/$target"), STR("true")));
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/on"), STR("true")));
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/level"), STR("100")));
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/label"), STR("\0")));
    TEST_EXPECT(device_test_values_sent(&broker, STR("$state"), STR("ready")));
    platform_close(&d->client.sock);
    platform_close(&broker.end);
}

internal void device_test_values_ready(Device *d, DeviceTestBroker *broker, DevicePropertyRef *properties)
{
    device_create(d, STR("tnn-test-1"), STR_EMPTY);
    const DeviceNodeRef light = device_add_node(d, STR("light"), STR_EMPTY);
    const str ids[] = {
        STR("on"),
        STR("level"),
        STR("warmth"),
        STR("mode"),
        STR("color"),
        STR("wake"),
        STR("timer"),
        STR("label"),
        STR("scene"),
    };
    const HomieDatatype datatypes[] = {
        HOMIE_DATATYPE_BOOLEAN,
        HOMIE_DATATYPE_INTEGER,
        HOMIE_DATATYPE_FLOAT,
        HOMIE_DATATYPE_ENUM,
        HOMIE_DATATYPE_COLOR,
        HOMIE_DATATYPE_DATETIME,
        HOMIE_DATATYPE_DURATION,
        HOMIE_DATATYPE_STRING,
        HOMIE_DATATYPE_JSON,
    };

    for(u32 i = 0; i < ARRAY_COUNT(ids); i++)
    {
        properties[i] = device_add_property(d, light, ids[i], STR_EMPTY, datatypes[i]);
        device_property_is_settable(d, properties[i], 1);
    }
    device_property_has_target(d, properties[0], 1);
    device_property_set_format(d, properties[1], STR("0:100:5"));
    device_property_set_format(d, properties[2], STR("0:1:0.25"));
    device_property_set_format(d, properties[3], STR("eco,comfort"));
    device_property_set_format(d, properties[4], STR("rgb,hsv"));
    device_add_property(d, light, STR("power"), STR_EMPTY, HOMIE_DATATYPE_FLOAT);
    device_test_start(d, broker);
    const u8 suback[] = { 0x90, 0x03, 0x00, 0x01, 0x00 };
    DeviceEvent event = {0};
    TEST_EXPECT(device_announce(d));
    TEST_EXPECT(platform_send(broker->end, (str){ (u8*)suback, sizeof(suback) }) == sizeof(suback));
    TEST_EXPECT(device_wait(d) && !device_next(d, &event));
    MqttFixedHeader header = {0};
    str body = STR_EMPTY;
    u32 count = 0;
    while (device_test_take(broker, &header, &body))
    {
        count += 1;
    }
    TEST_EXPECT(count == 4);
}

internal b32 device_test_values_set(Device *d, const DeviceTestBroker *broker, const str topic, const str payload, DeviceEvent *event)
{
    device_test_publish(broker, topic, payload);
    return device_wait(d) && device_next(d, event);
}

void device_test_set_invalid(void)
{
    Device *d = &device_test_values_device;
    DeviceTestBroker broker = {0};
    DeviceEvent event = {0};
    DevicePropertyRef p[9];
    device_test_values_ready(d, &broker, p);

    const str refused[][2] = {
        { STR("homie/5/tnn-test-1/light/on/set"), STR("maybe") },
        { STR("homie/5/tnn-test-1/light/on/set"), STR_EMPTY },
        { STR("homie/5/tnn-test-1/light/level/set"), STR("150") },
        { STR("homie/5/tnn-test-1/light/mode/set"), STR("Eco") },
        { STR("homie/5/tnn-test-1/light/color/set"), STR("xyz,0.25,0.34") },
        { STR("homie/5/tnn-test-1/light/label/set"), STR("abcdefghijklmnopqrstuvwxyz0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ123") },
        { STR("homie/5/tnn-test-1/light/power/set"), STR("21.5") },
        { STR("homie/5/tnn-test-1/light/dim/set"), STR("5") },
        { STR("homie/5/tnn-test-1/attic/on/set"), STR("true") },
        { STR("homie/5/tnn-test-9/light/on/set"), STR("true") },
        { STR("homie/5/tnn-test-1/light/on"), STR("true") },
    };

    for (u32 i = 0; i < ARRAY_COUNT(refused); i++)
    {
        TEST_EXPECT(!device_test_values_set(d, &broker, refused[i][0], refused[i][1], &event));
        TEST_EXPECT(event.property_ref == DEVICE_PROPERTY_NIL);
        TEST_EXPECT(device_test_take_publish(&broker).topic.length == 0);
    }
    TEST_EXPECT(!d->properties[p[0]].is_target_pending);

    const u8 suback[] = { 0x90, 0x03, 0x00, 0x07, 0x00 };
    TEST_EXPECT(platform_send(broker.end, (str){ (u8*)suback, sizeof(suback) }) == sizeof(suback));
    TEST_EXPECT(device_wait(d) && !device_next(d, &event));
    TEST_EXPECT(device_test_take_publish(&broker).topic.length == 0);

    TEST_EXPECT(device_test_values_set(d, &broker, STR("homie/5/tnn-test-1/light/level/set"), STR("42"), &event));
    TEST_EXPECT(event.property_ref == p[1]);
    TEST_EXPECT_STR(event.payload, STR("42"));

    TEST_EXPECT(device_close(d, 1) == 0);
    platform_close(&broker.end);
}

void device_test_set(void)
{
    Device *d = &device_test_values_device;
    DeviceTestBroker broker = {0};
    DeviceEvent event = {0};
    DevicePropertyRef p[9];
    device_test_values_ready(d, &broker, p);

    TEST_EXPECT(device_test_values_set(d, &broker, STR("homie/5/tnn-test-1/light/on/set"), STR("true"), &event));
    TEST_EXPECT(event.property_ref == p[0] && event.boolean == 1);
    TEST_EXPECT_STR(event.payload, STR("true"));
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/on/$target"), STR("true")));
    TEST_EXPECT(device_test_take_publish(&broker).topic.length == 0);
    TEST_EXPECT(!device_next(d, &event));
    TEST_EXPECT(device_set_bool(d, p[0], 1));
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/on"), STR("true")));
    TEST_EXPECT(device_test_take_publish(&broker).topic.length == 0);
    TEST_EXPECT(device_set_bool(d, p[0], 0));
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/on/$target"), STR("false")));
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/on"), STR("false")));

    const str set = STR("homie/5/tnn-test-1/light/");
    u8 topic[HOMIE_TOPIC_MAX];
    const str values[] = {
        STR("false"),
        STR("7"),
        STR("0.6"),
        STR("comfort"),
        STR("hsv,300,50,75"),
        STR("1970-01-01T00:00:01.5Z"),
        STR("PT1M30S"),
        STR("\0"),
        STR("{\"a\":[1,2]}"),
    };
    const str ids[] = {
        STR("on"),
        STR("level"),
        STR("warmth"),
        STR("mode"),
        STR("color"),
        STR("wake"),
        STR("timer"),
        STR("label"),
        STR("scene"),
    };
    DeviceEvent events[9];
    for (u32 i = 0; i < ARRAY_COUNT(values); i++)
    {
        Writer w = writer_create(topic, sizeof(topic));
        write_bytes(&w, set);
        write_bytes(&w, ids[i]);
        write_bytes(&w, STR("/set"));
        TEST_EXPECT(device_test_values_set(d, &broker, writer_to_str(&w), values[i], &events[i]));
        TEST_EXPECT(events[i].property_ref == p[i]);
        TEST_EXPECT_STR(events[i].payload, values[i]);
    }
    TEST_EXPECT(events[0].boolean == 0);
    TEST_EXPECT(events[1].integer == 5);
    TEST_EXPECT(events[2].number == 0.5);
    TEST_EXPECT(events[3].integer == 1);
    TEST_EXPECT(events[4].color.model == HOMIE_COLOR_HSV && events[4].color.values[0] == 300 && events[4].color.values[1] == 50 && events[4].color.values[2] == 75);
    TEST_EXPECT(events[5].integer == 1500);
    TEST_EXPECT(events[6].integer == 90);
    TEST_EXPECT(events[7].text.length == 0);
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/on/$target"), STR("false")));
    TEST_EXPECT(device_test_take_publish(&broker).topic.length == 0);

    device_test_publish(&broker, STR("homie/5/tnn-test-1/light/level/set"), STR("10"));
    device_test_publish(&broker, STR("homie/5/tnn-test-1/light/level/set"), STR("20"));
    TEST_EXPECT(device_wait(d));
    TEST_EXPECT(device_next(d, &event) && event.integer == 10);
    TEST_EXPECT(device_next(d, &event) && event.integer == 20);
    TEST_EXPECT(!device_next(d, &event));
    TEST_EXPECT(device_close(d, 1) == 0);
    platform_close(&broker.end);
}

void device_test_set_typed(void)
{
    Device *d = &device_test_values_device;
    DeviceTestBroker broker = {0};
    DeviceEvent event = {0};
    DevicePropertyRef p[9];
    device_test_values_ready(d, &broker, p);

    TEST_EXPECT(device_set_f64(d, p[2], 0.75));
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/warmth"), STR("0.75")));
    TEST_EXPECT(device_set_f64(d, p[2], 1.0 / 3.0));
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/warmth"), STR("0.333333")));
    const HomieColor violet = { HOMIE_COLOR_HSV, { 300, 50, 75 }};
    TEST_EXPECT(device_set_color(d, p[4], violet));
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/color"), STR("hsv,300,50,75")));
    TEST_EXPECT(device_set_datetime(d, p[5], 1767229261000));
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/wake"), STR("2026-01-01T01:01:01Z")));
    TEST_EXPECT(device_set_duration(d, p[6], 5405));
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/timer"), STR("PT1H30M5S")));

    const HomieColor xyz = { HOMIE_COLOR_XYZ, {0.25, 0.5, 0.25 } };
    f64 huge = 1e308;
    TEST_EXPECT(!device_set_f64(d, p[2], 1.5));
    TEST_EXPECT(!device_set_color(d, p[4], xyz));
    TEST_EXPECT(!device_set_f64(d, p[2], huge * 10.0));
    TEST_EXPECT(!device_set_duration(d, p[6], -1));
    TEST_EXPECT(!device_set_datetime(d, p[5], 2534023008000000));
    TEST_EXPECT(device_test_take_publish(&broker).topic.length == 0);
    TEST_EXPECT_STR(homie_value_str(&d->properties[p[2]].value), STR("0.333333"));

    TEST_EXPECT(device_test_values_set(d, &broker, STR("homie/5/tnn-test-1/light/timer/set"), STR("PT90M"), &event));
    TEST_EXPECT(event.integer == 5400 && device_set_duration(d, p[6], event.integer));
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/timer"), STR("PT1H30M")));
    TEST_EXPECT(device_close(d, 1) == 0);
    platform_close(&broker.end);
}

void device_test_not_retained(void)
{
    Device *d = &device_test_values_device;
    DeviceTestBroker broker = {0};
    device_create(d, STR("tnn-test-1"), STR_EMPTY);
    const DeviceNodeRef panel = device_add_node(d, STR("panel"), STR_EMPTY);
    const DevicePropertyRef button = device_add_property(d, panel, STR("button"), STR_EMPTY, HOMIE_DATATYPE_ENUM);
    const DevicePropertyRef count = device_add_property(d, panel, STR("count"), STR_EMPTY, HOMIE_DATATYPE_INTEGER);
    device_property_set_format(d, button, STR("pressed,held"));
    TEST_EXPECT(d->properties[button].is_retained && d->properties[count].is_retained);
    device_property_is_retained(d, button, 0);

    TEST_EXPECT(device_set_i64(d, count, 1));
    TEST_EXPECT(device_set_str(d, button, STR("pressed")));

    device_test_start(d, &broker);
    TEST_EXPECT(device_announce(d));
    TEST_EXPECT(device_test_values_sent(&broker, STR("$state"), STR("init")));
    const MqttPublish description = device_test_take_publish(&broker);
    u64 index = 0;
    TEST_EXPECT(str_find(description.payload, STR("\"button\":{\"datatype\":\"enum\",\"format\":\"pressed,held\",\"retained\":false}"), &index));
    TEST_EXPECT(str_find(description.payload, STR("\"count\":{\"datatype\":\"integer\"}"), &index));
    TEST_EXPECT(device_test_values_sent(&broker, STR("panel/count"), STR("1")));
    TEST_EXPECT(device_test_values_sent(&broker, STR("$state"), STR("ready")));

    TEST_EXPECT(device_set_str(d, button, STR("pressed")));
    const MqttPublish press = device_test_take_publish(&broker);
    TEST_EXPECT_STR(press.topic, STR("homie/5/tnn-test-1/panel/button"));
    TEST_EXPECT_STR(press.payload, STR("pressed"));
    TEST_EXPECT(!press.is_retained);
    TEST_EXPECT(!device_set_str(d, button, STR("clicked")));
    TEST_EXPECT(device_test_take_publish(&broker).topic.length == 0);
    platform_close(&d->client.sock);
    platform_close(&broker.end);

    device_test_start(d, &broker);
    TEST_EXPECT(device_announce(d));
    device_test_take_publish(&broker);
    device_test_take_publish(&broker);
    TEST_EXPECT(device_test_values_sent(&broker, STR("panel/count"), STR("1")));
    TEST_EXPECT(device_test_values_sent(&broker, STR("$state"), STR("ready")));
    TEST_EXPECT(device_test_take_publish(&broker).topic.length == 0);
    platform_close(&d->client.sock);
    platform_close(&broker.end);
}

void device_test_target_ramp(void)
{
    Device *d = &device_test_values_device;
    DeviceTestBroker broker = {0};
    DeviceEvent event = {0};
    DevicePropertyRef p[9];
    device_test_values_ready(d, &broker, p);
    const DevicePropertyRef level = p[1];
    const DevicePropertyRef warmth = p[2];
    device_property_has_target(d, level, 1);
    device_property_has_target(d, warmth, 1);
    const str level_set = STR("homie/5/tnn-test-1/light/level/set");

    TEST_EXPECT(device_test_values_set(d, &broker, level_set, STR("100"), &event) && event.integer == 100);
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/level/$target"), STR("100")));
    const str steps[] = { STR("20"), STR("40"), STR("60"), STR("80"), STR("100") };
    for (u32 i = 0; i < ARRAY_COUNT(steps); i++)
    {
        TEST_EXPECT(device_set_i64(d, level, 20 * ((i64)i + 1)));
        TEST_EXPECT(device_test_values_sent(&broker, STR("light/level"), steps[i]));
        TEST_EXPECT(device_test_take_publish(&broker).topic.length == 0);
        TEST_EXPECT(d->properties[level].is_target_pending == (i + 1 < ARRAY_COUNT(steps)));
    }
    TEST_EXPECT(device_set_i64(d, level, 0));
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/level/$target"), STR("0")));
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/level"), STR("0")));

    TEST_EXPECT(device_test_values_set(d, &broker, level_set, STR("7"), &event) && event.integer == 5);
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/level/$target"), STR("7")));
    TEST_EXPECT(device_set_i64(d, level, 5));
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/level"), STR("5")));
    TEST_EXPECT(!d->properties[level].is_target_pending);

    TEST_EXPECT(device_test_values_set(d, &broker, level_set, STR("100"), &event));
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/level/$target"), STR("100")));
    TEST_EXPECT(device_set_i64(d, level, 25));
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/level"), STR("25")));
    TEST_EXPECT(device_test_values_set(d, &broker, level_set, STR("40"), &event));
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/level/$target"), STR("40")));
    TEST_EXPECT(device_set_i64(d, level, 40));
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/level"), STR("40")));
    TEST_EXPECT(!d->properties[level].is_target_pending);

    TEST_EXPECT(device_test_values_set(d, &broker, STR("homie/5/tnn-test-1/light/warmth/set"), STR("0.50"), &event));
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/warmth/$target"), STR("0.50")));
    TEST_EXPECT(device_set_f64(d, warmth, 0.25) && d->properties[warmth].is_target_pending);
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/warmth"), STR("0.25")));
    TEST_EXPECT(device_set_f64(d, warmth, event.number) && !d->properties[warmth].is_target_pending);
    TEST_EXPECT(device_test_values_sent(&broker, STR("light/warmth"), STR("0.5")));
    TEST_EXPECT(device_test_take_publish(&broker).topic.length == 0);

    TEST_EXPECT(device_close(d, 1) == 0);
    platform_close(&broker.end);
}

void device_test_full_queue(void)
{
    Device *d = &device_test_values_device;
    DeviceTestBroker broker = {0};
    device_create(d, STR("tnn-test-1"), STR_EMPTY);
    const DeviceNodeRef lamp = device_add_node(d, STR("lamp"), STR_EMPTY);
    const DevicePropertyRef label = device_add_property(d, lamp, STR("label"), STR_EMPTY, HOMIE_DATATYPE_STRING);
    device_test_start(d, &broker);
    TEST_EXPECT(device_announce(d));
    device_test_take_publish(&broker);
    device_test_take_publish(&broker);
    u8 filler[1024] = {0};
    u64 filled = 0;
    i64 sent = 0;
    while((sent = platform_send(d->client.sock, (str){ filler, sizeof(filler) })) > 0)
    {
        filled += (u64)sent;
    }
    u32 count = 0;
    while(!d->properties[label].is_unsent && count < 1000)
    {
        count += 1;
        u8 text[24];
        Writer w = writer_create(text, sizeof(text));
        write_bytes(&w, STR("value "));
        write_u64_str(&w, count);
        TEST_EXPECT(device_set_str(d, label, writer_to_str(&w)));
    }
    TEST_EXPECT(d->properties[label].is_unsent && count > 10);
    TEST_EXPECT(device_set_str(d, label, STR("the newest")) && d->properties[label].is_unsent);
    TEST_EXPECT(device_log(d, DEVICE_LOG_INFO, STR("dropped")));

    u8 got[1024];
    while (filled > 0)
    {
        const i64 count_read = platform_receive(broker.end, (str){ got, filled < sizeof(got) ? filled : sizeof(got) });
        TEST_EXPECT(count_read > 0);
        filled -= count_read > 0 ? (u64)count_read : filled;
    }

    const u32 tick = loop_timer_add(&d->client.loop);
    for (u32 i = 0; i < 4 && d->properties[label].is_unsent; i++)
    {
        loop_timer_start(&d->client.loop, tick, 1);
        TEST_EXPECT(device_wait(d));
        MqttPublish m = {0};
        while ((m = device_test_take_publish(&broker)).topic.length > 0)
        {
            TEST_EXPECT(m.is_retained);
        }
    }
    TEST_EXPECT(!d->properties[label].is_unsent);
    TEST_EXPECT_STR(homie_value_str(&d->properties[label].value), STR("the newest"));
    u8 big[DEVICE_TX_MAX];
    memset(big, 'x', sizeof(big));
    TEST_EXPECT(!device_log(d, DEVICE_LOG_INFO, (str){ big, sizeof(big) }));
    TEST_EXPECT(device_close(d, 1) == 0);
    platform_close(&broker.end);
}

void device_test_get_bool(void)
{
    Device *d = &device_test_values_device;
    DeviceTestBroker broker = {0};
    DeviceEvent event = {0};
    DevicePropertyRef p[9];
    device_test_values_ready(d, &broker, p);
    const DevicePropertyRef on = p[0];

    TEST_EXPECT(!device_get_bool(d, on));
    TEST_EXPECT(device_set_bool(d, on, 1) && device_get_bool(d, on));
    TEST_EXPECT(device_set_bool(d, on, 0) && !device_get_bool(d, on));
    TEST_EXPECT(device_set_bool(d, on, 1) && !device_set_str(d, on, STR("maybe")) && device_get_bool(d, on));
    TEST_EXPECT(device_test_values_set(d, &broker, STR("homie/5/tnn-test-1/light/on/set"), STR("false"), &event));
    TEST_EXPECT(device_get_bool(d, on));
    TEST_EXPECT(device_set_bool(d, on, event.boolean) && !device_get_bool(d, on));
#ifdef NDEBUG
    TEST_EXPECT(device_set_str(d, p[7], STR("true")) && !device_get_bool(d, p[7]));
    TEST_EXPECT(!device_get_bool(d, DEVICE_PROPERTY_NIL));
    d->has_error = 0;
#endif

    TEST_EXPECT(device_close(d, 1) == 0);
    platform_close(&broker.end);
}