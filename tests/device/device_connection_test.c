#include "test.h"
#include "device/device_test.h"

internal Device device_test_connection_device;

void device_test_publish(const DeviceTestBroker *broker, const str topic, const str payload)
{
    u8 bytes[256];
    Writer w = writer_create(bytes, sizeof(bytes));
    mqtt_write_publish(&w, topic, payload, 0);
    TEST_EXPECT(!w.has_overflown && platform_send(broker->end, writer_to_str(&w)) == (i64)w.length);
}

void device_test_start(Device *d, DeviceTestBroker *broker)
{
    PlatformHandle ends[2];
    TEST_EXPECT(platform_socket_pair(ends));
    d->client = mqtt_client_create(d->rx, DEVICE_RX_MAX, DEVICE_RX_PACKET_MAX, d->tx, DEVICE_TX_MAX);
    d->client.connection.state = MQTT_CONNECTION_CONNECTED;
    d->client.sock = ends[0];
    loop_watch(&d->client.loop, ends[0]);
    broker->end = ends[1];
    broker->framer = mqtt_framer_create(broker->bytes, sizeof(broker->bytes), sizeof(broker->bytes));
}

b32 device_test_take(DeviceTestBroker *broker, MqttFixedHeader *header, str *body)
{
    if (mqtt_framer_next(&broker->framer, header, body))
    {
        return 1;
    }
    const i64 count = platform_receive(broker->end, mqtt_framer_space(&broker->framer));
    if (count > 0)
    {
        mqtt_framer_received(&broker->framer, (u64)count);
    }
    return mqtt_framer_next(&broker->framer, header, body);
}

MqttPublish device_test_take_publish(DeviceTestBroker *broker)
{
    MqttFixedHeader header = {0};
    str body = STR_EMPTY;
    MqttPacket packet = {0};
    if (!device_test_take(broker, &header, &body) || header.type != MQTT_PUBLISH || !mqtt_packet_parse(header, body, &packet))
    {
        return (MqttPublish){0};
    }
    return packet.publish;
}

void device_test_lifecycle(void)
{
    Device *d = &device_test_connection_device;
    DeviceTestBroker broker = {0};
    device_create(d, STR("tnn-test-1"), STR("Test device"));
    const DeviceNodeRef light = device_add_node(d, STR("light"), STR("Light"));
    const DevicePropertyRef on = device_add_property(d, light, STR("on"), STR("On"), HOMIE_DATATYPE_BOOLEAN);
    device_property_is_settable(d, on, 1);
    device_test_start(d, &broker);

    TEST_EXPECT(device_announce(d));
    MqttPublish m = device_test_take_publish(&broker);
    TEST_EXPECT_STR(m.topic, STR("homie/5/tnn-test-1/$state"));
    TEST_EXPECT_STR(m.payload, STR("init"));
    TEST_EXPECT(m.is_retained);
    m = device_test_take_publish(&broker);
    TEST_EXPECT_STR(m.topic, STR("homie/5/tnn-test-1/$description"));
    TEST_EXPECT(str_starts_with(m.payload, STR("{\"homie\":\"5.0\",\"version\":")) && m.is_retained);
    TEST_EXPECT(d->set_subscription == 1 && device_test_take_publish(&broker).topic.length == 0);

    const u8 suback[] = { 0x90, 0x03, 0x00, 0x01, 0x00 };
    TEST_EXPECT(platform_send(broker.end, (str){ (u8*)suback, sizeof(suback) }) == sizeof(suback));
    TEST_EXPECT(device_wait(d));
    MqttFixedHeader header = {0};
    str body = STR_EMPTY;
    TEST_EXPECT(device_test_take(&broker, &header, &body) && header.type == MQTT_SUBSCRIBE);
    Reader r = reader_create(body.data, body.length);
    TEST_EXPECT(read_u16_be(&r) == 1);
    TEST_EXPECT_STR(mqtt_read_str(&r), STR("homie/5/tnn-test-1/+/+/set"));

    DeviceEvent event = {0};
    TEST_EXPECT(device_test_take_publish(&broker).topic.length == 0);
    TEST_EXPECT(!device_next(d, &event) && d->set_subscription == 0);
    m = device_test_take_publish(&broker);
    TEST_EXPECT_STR(m.topic, STR("homie/5/tnn-test-1/$state"));
    TEST_EXPECT_STR(m.payload, STR("ready"));
    TEST_EXPECT(m.is_retained);

    TEST_EXPECT(device_close(d, 1) == 0 && d->client.sock.value == 0);
    m = device_test_take_publish(&broker);
    TEST_EXPECT_STR(m.topic, STR("homie/5/tnn-test-1/$state"));
    TEST_EXPECT_STR(m.payload, STR("disconnected"));
    TEST_EXPECT(device_test_take(&broker, &header, &body) && header.type == MQTT_DISCONNECT);
    platform_close(&broker.end);

    device_test_start(d, &broker);
    TEST_EXPECT(device_announce(d));
    d->has_failed = 1;
    TEST_EXPECT(!device_wait(d) && device_close(d, 1) == 1);
    device_test_take_publish(&broker);
    device_test_take_publish(&broker);
    TEST_EXPECT(!device_test_take(&broker, &header, &body));
    platform_close(&broker.end);

    device_create(d, STR("tnn-test-2"), STR_EMPTY);
    device_add_property(d, device_add_node(d, STR("sensor"), STR_EMPTY), STR("temperature"), STR_EMPTY, HOMIE_DATATYPE_FLOAT);
    device_test_start(d, &broker);
    TEST_EXPECT(device_announce(d) && d->set_subscription == 0);
    device_test_take_publish(&broker);
    device_test_take_publish(&broker);
    m = device_test_take_publish(&broker);
    TEST_EXPECT_STR(m.topic, STR("homie/5/tnn-test-2/$state"));
    TEST_EXPECT_STR(m.payload, STR("ready"));
    platform_close(&d->client.sock);
    platform_close(&broker.end);

    device_create(d, STR("tnn-test-3"), STR_EMPTY);
    device_add_node(d, STR("Bad id"), STR_EMPTY);
    device_test_start(d, &broker);
    TEST_EXPECT(!device_announce(d) && device_test_take_publish(&broker).topic.length == 0);
    platform_close(&d->client.sock);
    platform_close(&broker.end);
}

void device_test_log(void)
{
    Device *d = &device_test_connection_device;
    DeviceTestBroker broker = {0};
    device_create(d, STR("tnn-test-1"), STR_EMPTY);
    TEST_EXPECT(!device_log(d, DEVICE_LOG_INFO, STR("hello")));
    device_test_start(d, &broker);

    const DeviceLogLevel levels[] = {
        DEVICE_LOG_DEBUG,
        DEVICE_LOG_INFO,
        DEVICE_LOG_WARN,
        DEVICE_LOG_ERROR,
        DEVICE_LOG_FATAL,
    };
    const str topics[] = {
        STR("homie/5/tnn-test-1/$log/debug"),
        STR("homie/5/tnn-test-1/$log/info"),
        STR("homie/5/tnn-test-1/$log/warn"),
        STR("homie/5/tnn-test-1/$log/error"),
        STR("homie/5/tnn-test-1/$log/fatal"),
    };
    for (u32 i = 0; i < ARRAY_COUNT(levels); i++)
    {
        TEST_EXPECT(device_log(d, levels[i], STR("lamp is hot")));
        const MqttPublish m = device_test_take_publish(&broker);
        TEST_EXPECT_STR(m.topic, topics[i]);
        TEST_EXPECT_STR(m.payload, STR("lamp is hot"));
        TEST_EXPECT(!m.is_retained);
    }
    TEST_EXPECT(!device_log(d, DEVICE_LOG_WARN, STR_EMPTY));
    platform_close(&d->client.sock);
    platform_close(&broker.end);
}

void device_test_alert(void)
{
    Device *d = &device_test_connection_device;
    DeviceTestBroker broker = {0};
    device_create(d, STR("tnn-test-1"), STR_EMPTY);
    TEST_EXPECT(!device_alert(d, STR("overheat"), STR("The lamp is too hot")));
    device_test_start(d, &broker);

    TEST_EXPECT(device_alert(d, STR("overheat"), STR("The lamp is too hot")));
    MqttPublish m = device_test_take_publish(&broker);
    TEST_EXPECT_STR(m.topic, STR("homie/5/tnn-test-1/$alert/overheat"));
    TEST_EXPECT_STR(m.payload, STR("The lamp is too hot"));
    TEST_EXPECT(m.is_retained);
    TEST_EXPECT(device_alert_clear(d, STR("overheat")));
    m = device_test_take_publish(&broker);
    TEST_EXPECT_STR(m.topic, STR("homie/5/tnn-test-1/$alert/overheat"));
    TEST_EXPECT(m.payload.length == 0 && m.is_retained);
    TEST_EXPECT(!device_alert(d, STR("Over Heat"), STR("The lamp is too hot")));
    TEST_EXPECT(!device_alert(d, STR("overheat"), STR_EMPTY));
    TEST_EXPECT(!device_alert_clear(d, STR("$state")));
    TEST_EXPECT(device_test_take_publish(&broker).topic.length == 0);
    platform_close(&d->client.sock);
    platform_close(&broker.end);
}