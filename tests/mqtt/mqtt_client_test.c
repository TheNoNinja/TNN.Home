#include "test.h"
#include "mqtt/mqtt.h"
#include "platform/platform.h"

#define MQTT_TEST_CLIENT_PORT 18872
#define MQTT_TEST_CLIENT_COUNT 3

internal u64 mqtt_test_client_sent(const PlatformHandle end, u8 *bytes, const u64 capacity)
{
    const i64 count = platform_receive(end, (str){bytes, capacity});
    return count > 0 ? (u64)count : 0;
}

void mqtt_test_client(void)
{
    PlatformHandle ends[2];
    TEST_EXPECT(platform_socket_pair(ends));
    u8 in[16];
    u8 out[16];
    Loop loop = loop_create();
    MqttClient c = mqtt_client_create(&loop, in, sizeof(in), sizeof(in), out, sizeof(out));
    c.connection.state = MQTT_CONNECTION_CONNECTED;
    c.sock = ends[0];
    loop_watch(&loop, ends[0]);
    loop_timer_repeat(&loop, c.ping_timer, 20);
    u8 got[16];

    const u8 pingreq[] = { 0xC0, 0x00 };
    TEST_EXPECT(mqtt_client_wait(&c) && loop_has_timer_fired(&loop, c.ping_timer));
    u64 length = mqtt_test_client_sent(ends[1], got, sizeof(got));
    TEST_EXPECT_BYTES(got, length, pingreq, sizeof(pingreq));

    const u8 pingresp[] = { 0xD0, 0x00 };
    TEST_EXPECT(platform_send(ends[1], (str){ (u8 *)pingresp, sizeof(pingresp) }) == sizeof(pingresp));
    TEST_EXPECT(mqtt_client_wait(&c) && !loop_has_timer_fired(&loop, c.ping_timer));
    MqttPacket p = {0};
    TEST_EXPECT(mqtt_connection_next(&c.connection, &p) && p.type == MQTT_PINGRESP && !c.connection.is_waiting_on_ping);

    const u8 subscribe[] = { 0x82, 0x08, 0x00, 0x01, 0x00, 0x03, 'a', '/', '#', 0x00 };
    TEST_EXPECT(mqtt_client_subscribe(&c, STR("a/#")) && c.connection.packet_id == 1);
    length = mqtt_test_client_sent(ends[1], got, sizeof(got));
    TEST_EXPECT_BYTES(got, length, subscribe, sizeof(subscribe));

    const u8 disconnect[] = { 0xE0, 0x00 };
    TEST_EXPECT(mqtt_client_close(&c, 1) == 0 && c.sock.value == 0);
    length = mqtt_test_client_sent(ends[1], got, sizeof(got));
    TEST_EXPECT_BYTES(got, length, disconnect, sizeof(disconnect));
    platform_close(&ends[1]);

    TEST_EXPECT(platform_socket_pair(ends));
    loop = loop_create();
    c = mqtt_client_create(&loop, in, sizeof(in), sizeof(in), out, sizeof(out));
    c.sock = ends[0];
    loop_watch(&loop, ends[0]);
    loop_timer_repeat(&loop, c.ping_timer, 20);
    TEST_EXPECT(mqtt_client_wait(&c) && !c.has_failed);
    TEST_EXPECT(!mqtt_client_wait(&c) && c.has_failed);
    TEST_EXPECT(mqtt_client_close(&c, 1) == 1 && c.sock.value == 0);
    mqtt_test_client_sent(ends[1], got, sizeof(got));
    TEST_EXPECT(mqtt_test_client_sent(ends[1], got, sizeof(got)) == 0);
    platform_close(&ends[1]);
}

void mqtt_test_client_drain(void)
{
    PlatformHandle ends[2];
    TEST_EXPECT(platform_socket_pair(ends));
    u8 filler[1024] = {0};
    while (platform_send(ends[0], (str){ filler, sizeof(filler) }) > 0)
    {
    }
    u8 in[16];
    u8 out[64];
    Loop loop = loop_create();
    MqttClient c = mqtt_client_create(&loop, in, sizeof(in), sizeof(in), out, sizeof(out));
    c.connection.state = MQTT_CONNECTION_CONNECTED;
    c.sock = ends[0];
    loop_watch(&loop, ends[0]);

    const str payload = STR("number of bytes of a value that must wait...");
    TEST_EXPECT(mqtt_client_publish(&c, STR("a/b"), payload, 0));
    TEST_EXPECT(mqtt_connection_output(&c.connection).length == 51);
    TEST_EXPECT(!mqtt_client_publish(&c, STR("a/b"), payload, 0));

    const u32 t = loop_timer_add(&loop);
    loop_timer_start(&loop, t, 1);
    TEST_EXPECT(mqtt_client_wait(&c) && loop.watches[0].should_write);
    TEST_EXPECT(mqtt_connection_output(&c.connection).length == 51);

    u8 got[1024];
    while (mqtt_test_client_sent(ends[1], got, sizeof(got)) > 0)
    {
    }
    const u8 pingresp[] = { 0xD0, 0x00 };
    TEST_EXPECT(platform_send(ends[1], (str){ (u8 *)pingresp, sizeof(pingresp) }) == sizeof(pingresp));
    TEST_EXPECT(mqtt_client_wait(&c) && !loop.watches[0].should_write);
    TEST_EXPECT(mqtt_connection_output(&c.connection).length == 0);
    const u64 length = mqtt_test_client_sent(ends[1], got, sizeof(got));
    TEST_EXPECT(length == 51 && got[0] == 0x30 && got[50] == '.');
    TEST_EXPECT(mqtt_client_close(&c, 1) == 0);
    platform_close(&ends[1]);
}

void mqtt_test_client_backoff(void)
{
    Random r = random_create(42);
    const u64 middle[] = { 1000, 2000, 4000, 8000, 16000, 30000, 30000 };
    for (u32 attempt = 0; attempt < ARRAY_COUNT(middle); attempt++)
    {
        for (u32 i = 0; i < 100; i++)
        {
            const u64 delay = mqtt_client_backoff_ms(attempt, &r);
            TEST_EXPECT(delay >= middle[attempt] - middle[attempt] / 4 && delay <= middle[attempt] + middle[attempt] / 4);
        }
    }

    TEST_EXPECT(mqtt_client_backoff_ms(1000, &r) <= 30000 + 30000 / 4);
    const u64 first = mqtt_client_backoff_ms(0, &r);
    b32 has_other = 0;
    for (u32 i = 0; i < 20; i++)
    {
        has_other = has_other || mqtt_client_backoff_ms(0, &r) != first;
    }
    TEST_EXPECT(has_other);
}

internal b32 mqtt_test_client_readable(const PlatformHandle h)
{
    PlatformWatch watch = { .handle = h };
    return platform_wait(&watch, 1, 1000) && watch.is_readable;
}

void mqtt_test_client_reconnect(void)
{
    PlatformHandle listener = {0};
    TEST_EXPECT(platform_tcp_listen("127.0.0.1", MQTT_TEST_CLIENT_PORT, &listener));
    u8 in[64];
    u8 out[64];
    Loop loop = loop_create();
    MqttClient c = mqtt_client_create(&loop, in, sizeof(in), sizeof(in), out, sizeof(out));
    c.should_reconnect = 1;
    TEST_EXPECT(mqtt_client_connect(&c, "127.0.0.1", MQTT_TEST_CLIENT_PORT, STR("tnn-test"), 10, STR_EMPTY, STR_EMPTY));
    TEST_EXPECT(c.is_opening && !mqtt_client_publish(&c, STR("a/b"), STR("x"), 0));
    const u32 tick = loop_timer_add(&loop);
    const u32 guard = loop_timer_add(&loop);
    loop_timer_repeat(&loop, guard, 3000);
    for (u32 session = 0; session < 2; session++)
    {
        TEST_EXPECT(mqtt_test_client_readable(listener));
        PlatformHandle end = {0};
        TEST_EXPECT(platform_tcp_accept(listener, &end));
        TEST_EXPECT(mqtt_client_wait(&c) && !c.is_opening);
        u8 got[64];
        TEST_EXPECT(mqtt_test_client_readable(end));
        const u64 length = mqtt_test_client_sent(end, got, sizeof(got));
        TEST_EXPECT(length > 2 && got[0] == 0x10);

        const u8 connack[] = { 0x20, 0x02, 0x00, 0x00 };
        TEST_EXPECT(platform_send(end, (str){ (u8 *)connack, sizeof(connack) }) == sizeof(connack));
        MqttPacket packet = {0};
        TEST_EXPECT(mqtt_client_wait(&c) && mqtt_connection_next(&c.connection, &packet));
        TEST_EXPECT(packet.type == MQTT_CONNACK && c.connection.state == MQTT_CONNECTION_CONNECTED);
        TEST_EXPECT(mqtt_client_publish(&c, STR("a/b"), STR("x"), 0));
        loop_timer_start(&loop, tick, 1);
        TEST_EXPECT(mqtt_client_wait(&c) && c.reconnect_attempt == 0 && loop.timers[c.ping_timer].is_running);
        
        platform_close(&end);
        TEST_EXPECT(mqtt_client_wait(&c));
        TEST_EXPECT(c.sock.value == 0 && c.reconnect_attempt == 1 && c.connection.state != MQTT_CONNECTION_CONNECTED);
        TEST_EXPECT(loop.timers[c.retry_timer].is_running && !loop.timers[c.ping_timer].is_running);
        TEST_EXPECT(mqtt_connection_output(&c.connection).length == 0);

        loop_timer_start(&loop, c.retry_timer, 0);
        TEST_EXPECT(mqtt_client_wait(&c) && c.is_opening && c.sock.value != 0);
    }

    platform_close(&listener);
    for (u32 i = 0; i < 2 && c.reconnect_attempt == 1; i++)
    {
        TEST_EXPECT(mqtt_client_wait(&c));
    }
    TEST_EXPECT(c.reconnect_attempt == 2 && c.sock.value == 0);
    TEST_EXPECT(mqtt_client_close(&c, 1) == 1);
}

internal u32 mqtt_test_client_round(Loop *loop, MqttClient *clients, const u32 count)
{
    for (u32 i = 0; i < count; i++)
    {
        mqtt_client_before_wait(&clients[i]);
    }
    if (!loop_wait(loop))
    {
        return 0;
    }
    u32 running = 0;
    for (u32 i = 0; i < count; i++)
    {
        running += mqtt_client_after_wait(&clients[i]) ? 1 : 0;
    }
    return running;
}

void mqtt_test_client_shared_loop(void)
{
    Loop           loop = loop_create();
    MqttClient     clients[MQTT_TEST_CLIENT_COUNT];
    PlatformHandle brokers[MQTT_TEST_CLIENT_COUNT];
    u8             in[MQTT_TEST_CLIENT_COUNT][16];
    u8             out[MQTT_TEST_CLIENT_COUNT][16];
    for (u32 i = 0; i < MQTT_TEST_CLIENT_COUNT; i++)
    {
        PlatformHandle ends[2];
        TEST_EXPECT(platform_socket_pair(ends));
        clients[i] = mqtt_client_create(&loop, in[i], sizeof(in[i]), sizeof(in[i]), out[i], sizeof(out[i]));
        clients[i].connection.state = MQTT_CONNECTION_CONNECTED;
        clients[i].sock             = ends[0];
        loop_watch(&loop, ends[0]);
        brokers[i] = ends[1];
    }

    const u32 guard = loop_timer_add(&loop);
    loop_timer_repeat(&loop, guard, 3000);
    u8 got[16];
    const u8 pingreq[] = { 0xC0, 0x00 };
    loop_timer_start(&loop, clients[1].ping_timer, 20);
    TEST_EXPECT(mqtt_test_client_round(&loop, clients, MQTT_TEST_CLIENT_COUNT) == 3);
    u64 length = mqtt_test_client_sent(brokers[1], got, sizeof(got));
    TEST_EXPECT_BYTES(got, length, pingreq, sizeof(pingreq));
    TEST_EXPECT(mqtt_test_client_sent(brokers[0], got, sizeof(got)) == 0);
    TEST_EXPECT(mqtt_test_client_sent(brokers[2], got, sizeof(got)) == 0);

    const u8   pingresp[] = { 0xD0, 0x00 };
    MqttPacket p          = {0};
    TEST_EXPECT(platform_send(brokers[1], (str){ (u8 *)pingresp, sizeof(pingresp) }) == sizeof(pingresp));
    TEST_EXPECT(mqtt_test_client_round(&loop, clients, MQTT_TEST_CLIENT_COUNT) == 3);
    TEST_EXPECT(mqtt_connection_next(&clients[1].connection, &p) && p.type == MQTT_PINGRESP);
    TEST_EXPECT(!mqtt_connection_next(&clients[0].connection, &p) && !mqtt_connection_next(&clients[2].connection, &p));
    platform_close(&brokers[0]);
    TEST_EXPECT(mqtt_test_client_round(&loop, clients, MQTT_TEST_CLIENT_COUNT) == 2); // prints "the broker closed the connection"
    TEST_EXPECT(clients[0].has_failed && clients[0].sock.value == 0 && loop.watch_count == 2);

    const u8 publish[] = { 0x30, 0x04, 0x00, 0x01, 'a', 'x' };
    TEST_EXPECT(platform_send(brokers[2], (str){ (u8 *)publish, sizeof(publish) }) == sizeof(publish));
    TEST_EXPECT(mqtt_test_client_round(&loop, clients, MQTT_TEST_CLIENT_COUNT) == 2);
    TEST_EXPECT(mqtt_connection_next(&clients[2].connection, &p) && p.type == MQTT_PUBLISH);
    TEST_EXPECT_STR(p.publish.topic, STR("a"));
    TEST_EXPECT(!mqtt_connection_next(&clients[1].connection, &p));

    const u8 disconnect[] = { 0xE0, 0x00 };
    TEST_EXPECT(mqtt_client_close(&clients[1], 1) == 0 && loop.watch_count == 1);
    length = mqtt_test_client_sent(brokers[1], got, sizeof(got));
    TEST_EXPECT_BYTES(got, length, disconnect, sizeof(disconnect));
    TEST_EXPECT(mqtt_client_close(&clients[2], 1) == 0 && loop.watch_count == 0);
    TEST_EXPECT(mqtt_client_close(&clients[0], 1) == 1);
    platform_close(&brokers[1]);
    platform_close(&brokers[2]);
}