#include "mqtt/mqtt_client.h"

MqttClient mqtt_client_create(Loop *loop, u8 *in_buffer, const u64 in_capacity, const u64 packet_max, u8 *out_buffer, const u64 out_capacity)
{
    MqttClient c = {0};
    c.connection = mqtt_connection_create(in_buffer, in_capacity, packet_max, out_buffer, out_capacity);
    c.loop = loop;
    c.ping_timer = loop_timer_add(c.loop);
    c.retry_timer = loop_timer_add(c.loop);
    return c;
}

internal b32 mqtt_client_send_pending(MqttClient *c)
{
    const str out = mqtt_connection_output(&c->connection);
    if (out.length == 0)
    {
        return 1;
    }
    const i64 sent = platform_send(c->sock, out);
    if (sent < 0)
    {
        LOG_ERROR("send: %s", platform_error());
        return 0;
    }
    mqtt_connection_sent(&c->connection, (u64)sent);
    return 1;
}

internal b32 mqtt_client_receive(MqttClient *c)
{
    const str space = mqtt_framer_space(&c->connection.in);
    const i64 received = platform_receive(c->sock, space);
    if (received > 0)
    {
        mqtt_framer_received(&c->connection.in, received);
        return 1;
    }
    if (received == 0)
    {
        LOG_ERROR("the broker closed the connection");
        return 0;
    }

    if (received == PLATFORM_NOTHING)
    {
        return 1;
    }

    LOG_ERROR("recv: %s", platform_error());
    return 0;
}

internal b32 mqtt_client_try(MqttClient *c)
{
    if (!platform_tcp_connect(c->ip, c->port, &c->sock))
    {
        LOG_ERROR("error connecting to %s:%d: %s", c->ip, c->port, platform_error());
        return 0;
    }
    c->is_opening = 1;
    loop_watch(c->loop, c->sock);
    loop_watch_write(c->loop, c->sock, 1);
    loop_timer_start(c->loop, c->retry_timer, MQTT_CLIENT_TRY_MS);
    return 1;
}

internal b32 mqtt_client_greet(MqttClient *c)
{
    c->is_opening = 0;
    if (!platform_tcp_connected(c->sock))
    {
        LOG_ERROR("error connecting to %s:%d: %s", c->ip, c->port, platform_error());
        return 0;
    }
    LOG_INFO("connected to %s:%d", c->ip, c->port);
    return mqtt_connection_connect(&c->connection, c->client_id, c->keep_alive_seconds, c->will_topic, c->will_payload) && mqtt_client_send_pending(c);
}

internal void mqtt_client_connected(MqttClient *c)
{
    loop_timer_stop(c->loop, c->retry_timer);
    c->reconnect_attempt = 0;
    loop_timer_repeat(c->loop, c->ping_timer, (u64)c->keep_alive_seconds * TIME_MS_PER_S);
}

internal b32 mqtt_client_lost(MqttClient *c)
{
    loop_unwatch(c->loop, c->sock);
    platform_close(&c->sock);
    c->is_opening = 0;
    loop_timer_stop(c->loop, c->ping_timer);
    loop_timer_stop(c->loop, c->retry_timer);
    if (!c->should_reconnect)
    {
        c->has_failed = 1;
        return 0;
    }
    mqtt_connection_reset(&c->connection);
    const u64 delay = mqtt_client_backoff_ms(c->reconnect_attempt, &c->random);
    c->reconnect_attempt += 1;
    LOG_INFO("next connection try in %u.%us", (unsigned)(delay / TIME_MS_PER_S), (unsigned)(delay % TIME_MS_PER_S / 100));
    loop_timer_start(c->loop, c->retry_timer, delay);
    return 1;
}

b32 mqtt_client_connect(MqttClient *c, const char *ip, const u16 port, const str client_id, const u16 keep_alive_seconds, const str will_topic, const str will_payload)
{
    c->ip = ip;
    c->port = port;
    c->client_id = client_id;
    c->keep_alive_seconds = keep_alive_seconds;
    c->will_topic = will_topic;
    c->will_payload = will_payload;
    c->random = random_create(platform_random_seed());
    platform_signals_catch();

    if (!mqtt_client_try(c) && !mqtt_client_lost(c))
    {
        return 0;
    }

    if (c->should_reconnect)
    {
        return 1;
    }

    while(c->connection.state != MQTT_CONNECTION_CONNECTED)
    {
        MqttPacket packet = {0};
        if (!mqtt_client_wait(c))
        {
            return 0;
        }
        mqtt_connection_next(&c->connection, &packet);
    }
    mqtt_client_connected(c);
    return 1;
}

b32 mqtt_client_before_wait(MqttClient *c)
{
    if (c->has_failed)
    {
        return 0;
    }
    if (c->loop->timers[c->retry_timer].is_running && c->connection.state == MQTT_CONNECTION_CONNECTED)
    {
        mqtt_client_connected(c);
    }
    if (c->connection.has_error)
    {
        return mqtt_client_lost(c);
    }
    if (c->sock.value != 0 && !c->is_opening)
    {
        if (!mqtt_client_send_pending(c))
        {
            return mqtt_client_lost(c);
        }
        loop_watch_write(c->loop, c->sock, mqtt_connection_output(&c->connection).length > 0);
    }
    return 1;
}

b32 mqtt_client_after_wait(MqttClient *c)
{
    if (c->has_failed)
    {
        return 0;
    }

    if (loop_has_timer_fired(c->loop, c->retry_timer))
    {
        if (c->sock.value == 0)
        {
            return mqtt_client_try(c) || mqtt_client_lost(c);
        }
        LOG_ERROR("connecting to %s:%d failed. no answer within %d s", c->ip, c->port, MQTT_CLIENT_TRY_MS / TIME_MS_PER_S);
        return mqtt_client_lost(c);
    }
    if (c->sock.value == 0)
    {
        return 1;
    }

    if (c->is_opening)
    {
        return !loop_is_writable(c->loop, c->sock) || mqtt_client_greet(c) || mqtt_client_lost(c);
    }

    if ((loop_has_timer_fired(c->loop, c->ping_timer) && !(mqtt_connection_ping(&c->connection) && mqtt_client_send_pending(c))) ||
        (loop_is_writable(c->loop, c->sock) && !mqtt_client_send_pending(c)) ||
        (loop_is_readable(c->loop, c->sock) && !mqtt_client_receive(c)))
    {
        return mqtt_client_lost(c);
    }
    return 1;
}

b32 mqtt_client_wait(MqttClient *c)
{
    if (!mqtt_client_before_wait(c))
    {
        return 0;
    }
    if (!loop_wait(c->loop))
    {
        c->has_failed = c->loop->stop_signal == 0;
        return 0;
    }
    return mqtt_client_after_wait(c);
}

internal b32 mqtt_client_is_connected(const MqttClient *c, const str topic)
{
    if (c->connection.state != MQTT_CONNECTION_CONNECTED)
    {
        LOG_WARN("not connected to mqtt broker: %.*s not send", STR_FMT(topic));
        return 0;
    }
    return 1;
}

internal b32 mqtt_client_send(MqttClient *c)
{
    if (mqtt_client_send_pending(c))
    {
        return 1;
    }
    mqtt_client_lost(c);
    return 0;
}

b32 mqtt_client_subscribe(MqttClient *c, const str topic_filter)
{
    return mqtt_client_is_connected(c, topic_filter) && mqtt_connection_subscribe(&c->connection, topic_filter) != 0 && mqtt_client_send(c);
}

b32 mqtt_client_unsubscribe(MqttClient *c, const str topic_filter)
{
    return mqtt_client_is_connected(c, topic_filter) && mqtt_connection_unsubscribe(&c->connection, topic_filter) != 0 && mqtt_client_send(c);
}

b32 mqtt_client_publish(MqttClient *c, const str topic, const str payload, const b32 retain)
{
    return mqtt_client_is_connected(c, topic) && mqtt_connection_publish(&c->connection, topic, payload, retain) && mqtt_client_send(c);
}

int mqtt_client_close(MqttClient *c, const b32 ok)
{
    if (c->loop->stop_signal != 0)
    {
        LOG_INFO("signal %d (%s): disconnecting", c->loop->stop_signal, platform_signal_name(c->loop->stop_signal));
    }

    int exit_code = 1;
    if (ok && !c->has_failed && c->connection.state == MQTT_CONNECTION_CONNECTED && mqtt_connection_disconnect(&c->connection) && mqtt_client_send_pending(c) && mqtt_connection_output(&c->connection).length == 0)
    {
        exit_code = 0;
    }
    loop_unwatch(c->loop, c->sock);
    loop_timer_stop(c->loop, c->ping_timer);
    loop_timer_stop(c->loop, c->retry_timer);
    platform_close(&c->sock);
    return exit_code;
}

u64 mqtt_client_backoff_ms(const u32 attempt, Random *random)
{
    u64 delay = MQTT_CLIENT_BACKOFF_MIN_MS;
    for (u32 i = 0; i < attempt && delay < MQTT_CLIENT_BACKOFF_MAX_MS; i++)
    {
        delay *= 2;
    }
    if (delay > MQTT_CLIENT_BACKOFF_MAX_MS)
    {
        delay = MQTT_CLIENT_BACKOFF_MAX_MS;
    }
    const u64 quater = delay / 4;
    return delay - quater + random_below(random, 2 * quater + 1);
}