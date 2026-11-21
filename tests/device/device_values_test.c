#include "test.h"
#include "device/device_test.h"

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