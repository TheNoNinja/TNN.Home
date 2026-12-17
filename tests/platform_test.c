#include "test.h"
#include "platform/platform.h"
#define PLATFORM_TEST_PORT 18871

void platform_test_time(void)
{
    const u64 before = platform_time_raw_ns();
    platform_wait(0, 0, 2);
    const u64 after = platform_time_raw_ns();

    TEST_EXPECT(after > before);
    TEST_EXPECT(after - before > 1 * TIME_NS_PER_MS && after - before < 1 * TIME_NS_PER_S);
}

void platform_test_time_mono(void)
{
    const u64 before = platform_time_mono_ns();
    platform_wait(0, 0, 2);
    const u64 after = platform_time_mono_ns();
    TEST_EXPECT(after > before);
    TEST_EXPECT(after - before > 1 * TIME_NS_PER_MS && after - before < 1 * TIME_NS_PER_S);
}

void platform_test_socket_pair(void)
{
    PlatformHandle ends[2];
    TEST_EXPECT(platform_socket_pair(ends) && ends[0].value != 0 && ends[1].value != 0);

    u8 bytes[8];
    const str space = { bytes, sizeof(bytes) };
    TEST_EXPECT(platform_receive(ends[1], space) == PLATFORM_NOTHING);

    TEST_EXPECT(platform_send(ends[0], STR("abc")) == 3);
    PlatformWatch watch = { .handle = ends[1] };
    TEST_EXPECT(platform_wait(&watch, 1, 1000) && watch.is_readable);
    TEST_EXPECT(platform_receive(ends[1], space) == 3);
    const str got = { bytes, 3 };
    TEST_EXPECT_STR(got, STR("abc"));

    platform_close(&ends[0]);
    TEST_EXPECT(ends[0].value == 0);
    TEST_EXPECT(platform_receive(ends[1], space) == 0);
    i64 sent = 0;
    for (u32 i = 0; i < 10 && sent != PLATFORM_FAILED; i++)
    {
        sent = platform_send(ends[1], STR("X"));
        platform_wait(0, 0, 1);
    }
    TEST_EXPECT(sent == PLATFORM_FAILED && platform_error() != 0);
    platform_close(&ends[1]);
    platform_close(&ends[1]);
}

void platform_test_ticker(void)
{
    PlatformHandle ticker = {0};
    TEST_EXPECT(platform_ticker_start(20 * TIME_NS_PER_MS, &ticker));
    PlatformWatch watch = { .handle = ticker };
    TEST_EXPECT(platform_wait(&watch, 1, 1000) && watch.is_readable);
    u64 ticks = 0;
    TEST_EXPECT(platform_ticker_take(ticker, &ticks) && ticks >= 1);
    TEST_EXPECT(platform_ticker_take(ticker, &ticks) && ticks == 0);
    platform_close(&ticker);
}

void platform_test_tcp_connect(void)
{
    PlatformHandle listener = {0};
    TEST_EXPECT(platform_tcp_listen("127.0.0.1", PLATFORM_TEST_PORT, &listener));
    PlatformHandle h = {0};
    TEST_EXPECT(platform_tcp_connect("127.0.0.1", PLATFORM_TEST_PORT, &h) && h.value != 0);
    PlatformWatch watch = { .handle = h, .should_write = 1 };
    TEST_EXPECT(platform_wait(&watch, 1, 1000) && watch.is_writable);
    TEST_EXPECT(platform_tcp_connected(h));
    PlatformWatch waiting = { .handle = listener };
    TEST_EXPECT(platform_wait(&waiting, 1, 1000) && waiting.is_readable);
    PlatformHandle peer = {0};
    TEST_EXPECT(platform_tcp_accept(listener, &peer));
    platform_close(&peer);
    platform_close(&h);
    platform_close(&listener);
    if (platform_tcp_connect("127.0.0.1", PLATFORM_TEST_PORT, &h))
    {
        watch.handle = h;
        TEST_EXPECT(platform_wait(&watch, 1, 1000) && watch.is_writable);
        TEST_EXPECT(!platform_tcp_connected(h) && platform_error() != 0);
        platform_close(&h);
    }
    TEST_EXPECT(h.value == 0);
    TEST_EXPECT(!platform_tcp_connect("no.such.address", PLATFORM_TEST_PORT, &h) && h.value == 0);
}