#include "test.h"
#include "device/device_test.h"

#include <string.h>

#define DEVICE_TEST_PORT 18873

internal Device device_test_connection_device;
internal Device device_test_shared_device;
internal Loop device_test_loop;

void device_test_publish(const DeviceTestBroker *broker, const str topic, const str payload)
{
    u8 bytes[256];
    Writer w = writer_create(bytes, sizeof(bytes));
    mqtt_write_publish(&w, topic, payload, 0);
    TEST_EXPECT(!w.has_overflown && platform_send(broker->end, writer_to_str(&w)) == (i64)w.length);
}

void device_test_start_on(Device *d, Loop *loop, DeviceTestBroker *broker)
{
    PlatformHandle ends[2];
    TEST_EXPECT(platform_socket_pair(ends));
    d->client = mqtt_client_create(loop, d->rx, DEVICE_RX_MAX, DEVICE_RX_PACKET_MAX, d->tx, DEVICE_TX_MAX);
    d->client.connection.state = MQTT_CONNECTION_CONNECTED;
    d->client.sock = ends[0];
    loop_watch(loop, ends[0]);
    broker->end = ends[1];
    broker->framer = mqtt_framer_create(broker->bytes, sizeof(broker->bytes), sizeof(broker->bytes));
}

void device_test_start(Device *d, DeviceTestBroker *broker)
{
    device_test_loop = loop_create();
    device_test_start_on(d, &device_test_loop, broker);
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
    TEST_EXPECT(device_close(d, 0) == 1);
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
    TEST_EXPECT(device_log(d, DEVICE_LOG_INFO, STR("hello")));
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
    TEST_EXPECT(device_alert(d, STR("overheat"), STR("The lamp is too hot")));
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

internal b32 device_test_accept(Device *d, const PlatformHandle listener, DeviceTestBroker *broker)
{
    *broker = (DeviceTestBroker){0};
    for (u32 i = 0; i < 10 && (broker->end.value == 0 || d->client.is_opening); i++)
    {
        TEST_EXPECT(device_wait(d));
        if (broker->end.value == 0)
        {
            platform_tcp_accept(listener, &broker->end);
        }
    }
    broker->framer = mqtt_framer_create(broker->bytes, sizeof(broker->bytes), sizeof(broker->bytes));
    MqttFixedHeader header = {0};
    str body = STR_EMPTY;
    u64 index = 0;
    return device_test_take(broker, &header, &body) && header.type == MQTT_CONNECT && str_find(body, STR("homie/5/tnn-test-1/$state"), &index) && str_find(body, STR("lost"), &index);
}

void device_test_reconnect(void)
{
    PlatformHandle listener = {0};
    TEST_EXPECT(platform_tcp_listen("127.0.0.1", DEVICE_TEST_PORT, &listener));
    Device *d = &device_test_connection_device;
    device_create(d, STR("tnn-test-1"), STR_EMPTY);
    const DeviceNodeRef light = device_add_node(d, STR("light"), STR_EMPTY);
    const DevicePropertyRef on = device_add_property(d, light, STR("on"), STR_EMPTY, HOMIE_DATATYPE_BOOLEAN);
    TEST_EXPECT(device_set_bool(d, on, 1));
    device_test_loop = loop_create();
    TEST_EXPECT(device_connect(d, &device_test_loop, "127.0.0.1", DEVICE_TEST_PORT) && d->client.is_opening);
    const u32 guard = loop_timer_add(d->client.loop);
    loop_timer_repeat(d->client.loop, guard, 3000);
    const u32 tick = loop_timer_add(d->client.loop);
    const str values[] = { STR("true"), STR("false") };
    for (u32 session = 0; session < 2; session++)
    {
        DeviceTestBroker broker = {0};
        TEST_EXPECT(device_test_accept(d, listener, &broker));
        const u8 connack[] = { 0x20, 0x02, 0x00, 0x00 };
        TEST_EXPECT(platform_send(broker.end, (str){ (u8 *)connack, sizeof(connack) }) == sizeof(connack));
        DeviceEvent event = {0};
        TEST_EXPECT(device_wait(d) && !device_next(d, &event) && d->should_announce);
        loop_timer_start(d->client.loop, tick, 1);
        TEST_EXPECT(device_wait(d) && !d->should_announce);
        MqttPublish m = device_test_take_publish(&broker);
        TEST_EXPECT_STR(m.payload, STR("init"));
        m = device_test_take_publish(&broker);
        TEST_EXPECT_STR(m.topic, STR("homie/5/tnn-test-1/$description"));
        m = device_test_take_publish(&broker);
        TEST_EXPECT_STR(m.topic, STR("homie/5/tnn-test-1/light/on"));
        TEST_EXPECT_STR(m.payload, values[session]);
        m = device_test_take_publish(&broker);
        TEST_EXPECT_STR(m.payload, STR("ready"));

        platform_close(&broker.end);
        TEST_EXPECT(device_wait(d) && !device_is_connected(d) && d->client.sock.value == 0);
        TEST_EXPECT(device_set_bool(d, on, 0));
        loop_timer_start(d->client.loop, d->client.retry_timer, 0);
    }
    platform_close(&listener);
    TEST_EXPECT(device_close(d, 1) == 1);
}

void device_test_alerts_kept(void)
{
    Device *d = &device_test_connection_device;
    DeviceTestBroker broker = {0};
    device_create(d, STR("tnn-test-1"), STR_EMPTY);

    TEST_EXPECT(device_alert(d, STR("hot"), STR("The lamp is too hot")));
    TEST_EXPECT(device_alert(d, STR("dim"), STR("The lamp is dim")));
    TEST_EXPECT(device_alert_clear(d, STR("dim")) && device_alert_clear(d, STR("old")));
    TEST_EXPECT(d->alert_count == 2 && d->alerts[0].is_raised && !d->alerts[1].is_raised);

    TEST_EXPECT(device_alert(d, STR("fan"), STR("The fan is slow")) && device_alert(d, STR("bulb"), STR("Old")));
    TEST_EXPECT(!device_alert(d, STR("door"), STR("The door is open")) && d->alert_count == DEVICE_ALERT_MAX);
    u8 message[DEVICE_ALERT_MESSAGE_MAX +1];
    memset(message, 'x', sizeof(message));
    TEST_EXPECT(!device_alert(d, STR("hot"), (str){ message, sizeof(message) }));
    TEST_EXPECT(device_alert(d, STR("bulb"), STR("The bulb is old")));

    device_test_start(d, &broker);
    TEST_EXPECT(device_announce(d));
    device_test_take_publish(&broker);
    device_test_take_publish(&broker);
    const str topics[] = {
        STR("homie/5/tnn-test-1/$alert/bulb"),
        STR("homie/5/tnn-test-1/$alert/fan"),
        STR("homie/5/tnn-test-1/$alert/dim"),
        STR("homie/5/tnn-test-1/$alert/hot"),
    };
    const str messages[] = {
        STR("The bulb is old"),
        STR("The fan is slow"),
        STR_EMPTY,
        STR("The lamp is too hot"),
    };
    for (u32 i = 0; i < ARRAY_COUNT(topics); i++)
    {
        const MqttPublish m = device_test_take_publish(&broker);
        TEST_EXPECT_STR(m.topic, topics[i]);
        TEST_EXPECT_STR(m.payload, messages[i]);
        TEST_EXPECT(m.is_retained);
    }
    TEST_EXPECT_STR(device_test_take_publish(&broker).payload, STR("ready"));
    TEST_EXPECT(d->alert_count == 3);

    TEST_EXPECT(device_alert_clear(d, STR("fan")) && device_alert_clear(d, STR("bulb")) && d->alert_count == 1);
    TEST_EXPECT(device_test_take_publish(&broker).payload.length == 0);
    TEST_EXPECT(device_test_take_publish(&broker).payload.length == 0);
    platform_close(&d->client.sock);
    platform_close(&broker.end);

    device_test_start(d, &broker);
    TEST_EXPECT(device_announce(d));
    device_test_take_publish(&broker);
    device_test_take_publish(&broker);
    const MqttPublish m = device_test_take_publish(&broker);
    TEST_EXPECT_STR(m.topic, STR("homie/5/tnn-test-1/$alert/hot"));
    TEST_EXPECT_STR(m.payload, STR("The lamp is too hot"));
    platform_close(&d->client.sock);
    platform_close(&broker.end);
}

internal b32 device_test_round(Loop *loop, Device **devices, const u32 count)
{
    for (u32 i = 0; i < count; i++)
    {
        device_before_wait(devices[i]);
    }
    if (!loop_wait(loop))
    {
        return 0;
    }
    for (u32 i = 0; i < count; i++)
    {
        device_after_wait(devices[i]);
    }
    return 1;
}

void device_test_shared_loop(void)
{
    Loop              loop       = loop_create();
    Device           *devices[2] = { &device_test_connection_device, &device_test_shared_device };
    DeviceTestBroker  brokers[2] = {0};
    DevicePropertyRef on[2]      = {0};
    const str         ids[2]     = { STR("tnn-test-1"), STR("tnn-test-2") };
    const str         states[2]  = { STR("homie/5/tnn-test-1/$state"), STR("homie/5/tnn-test-2/$state") };
    for (u32 i = 0; i < 2; i++)
    {
        device_create(devices[i], ids[i], STR_EMPTY);
        const DeviceNodeRef light = device_add_node(devices[i], STR("light"), STR_EMPTY);
        on[i] = device_add_property(devices[i], light, STR("on"), STR_EMPTY, HOMIE_DATATYPE_BOOLEAN);
        device_property_is_settable(devices[i], on[i], 1);
        device_test_start_on(devices[i], &loop, &brokers[i]);
        devices[i]->should_announce = 1;
    }
    const u32 guard = loop_timer_add(&loop);
    loop_timer_repeat(&loop, guard, 3000);
    const u8        suback[] = { 0x90, 0x03, 0x00, 0x01, 0x00 };
    DeviceEvent     event    = {0};
    MqttFixedHeader header   = {0};
    str             body     = STR_EMPTY;
    TEST_EXPECT(platform_send(brokers[0].end, (str){ (u8 *)suback, sizeof(suback) }) == sizeof(suback));
    TEST_EXPECT(device_test_round(&loop, devices, 2));
    for (u32 i = 0; i < 2; i++)
    {
        TEST_EXPECT(!device_next(devices[i], &event));
        MqttPublish m = device_test_take_publish(&brokers[i]);
        TEST_EXPECT_STR(m.topic, states[i]);
        TEST_EXPECT_STR(m.payload, STR("init"));
        TEST_EXPECT(device_test_take_publish(&brokers[i]).payload.length > 0); // the $description
        TEST_EXPECT(device_test_take(&brokers[i], &header, &body) && header.type == MQTT_SUBSCRIBE);
    }
    TEST_EXPECT_STR(device_test_take_publish(&brokers[0]).payload, STR("ready"));
    TEST_EXPECT(device_test_take_publish(&brokers[1]).topic.length == 0 && devices[1]->set_subscription != 0);
    TEST_EXPECT(platform_send(brokers[1].end, (str){ (u8 *)suback, sizeof(suback) }) == sizeof(suback));
    TEST_EXPECT(device_test_round(&loop, devices, 2) && !device_next(devices[1], &event));
    TEST_EXPECT_STR(device_test_take_publish(&brokers[1]).payload, STR("ready"));

    device_test_publish(&brokers[1], STR("homie/5/tnn-test-2/light/on/set"), STR("true"));
    TEST_EXPECT(device_test_round(&loop, devices, 2));
    TEST_EXPECT(!device_next(devices[0], &event));
    TEST_EXPECT(device_next(devices[1], &event) && event.property_ref == on[1] && event.boolean == 1);
    TEST_EXPECT(device_set_bool(devices[1], on[1], 1));
    MqttPublish m = device_test_take_publish(&brokers[1]);
    TEST_EXPECT_STR(m.topic, STR("homie/5/tnn-test-2/light/on"));
    TEST_EXPECT_STR(m.payload, STR("true"));
    TEST_EXPECT(device_test_take_publish(&brokers[0]).topic.length == 0);

    for (u32 i = 0; i < 2; i++)
    {
        TEST_EXPECT(device_close(devices[i], 1) == 0);
        m = device_test_take_publish(&brokers[i]);
        TEST_EXPECT_STR(m.topic, states[i]);
        TEST_EXPECT_STR(m.payload, STR("disconnected"));
        platform_close(&brokers[i].end);
    }
    TEST_EXPECT(loop.watch_count == 0);
}