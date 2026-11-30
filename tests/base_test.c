#include "test.h"

#include <string.h>

void base_test_arena_push(void)
{
    _Alignas(8) u8 memory[32];
    memset(memory, 0xAB, sizeof(memory));
    Arena arena = arena_create(memory, sizeof(memory));
    u8 *bytes = ARENA_PUSH_ARRAY(&arena, u8, 3);
    u32 *numbers = ARENA_PUSH_ARRAY(&arena, u32, 2);
    TEST_EXPECT(bytes == memory);
    TEST_EXPECT((u8*)numbers == memory + 4);
    TEST_EXPECT(arena.position == 12);
    TEST_EXPECT(bytes[2] == 0 && numbers[0] == 0 && numbers[1] == 0); 
}

void base_test_arena_full(void) 
{
    u8 memory[16];
    Arena arena = arena_create(memory, sizeof(memory));
    TEST_EXPECT(ARENA_PUSH_ARRAY(&arena, u8, 16) != 0);
    TEST_EXPECT(ARENA_PUSH_ARRAY(&arena, u8, 1) == 0);
    TEST_EXPECT(arena.has_overflown);
    TEST_EXPECT(arena.position == 16);
}

void base_test_arena_pop(void)
{
    u8 memory[16];
    Arena arena = arena_create(memory, sizeof(memory));
    TEST_EXPECT(ARENA_PUSH_ARRAY(&arena, u8, 4) != 0);

    const u64 mark = arena.position;
    u8 *first = ARENA_PUSH_ARRAY(&arena, u8, 8);
    arena_pop_to(&arena, mark);
    u8 *second = ARENA_PUSH_ARRAY(&arena, u8, 8);
    TEST_EXPECT(first == second);
    TEST_EXPECT(arena.position == 12);
}

void base_test_str_equal(void)
{
    const str light = STR("light");
    TEST_EXPECT(str_equal(light, STR("light")));
    TEST_EXPECT(!str_equal(light, STR("Light")));
    TEST_EXPECT(!str_equal(light, STR("lights")));
    TEST_EXPECT(!str_equal(light, STR("ligh")));

    const str nothing = {0};
    TEST_EXPECT(str_equal(nothing, STR_EMPTY));
    TEST_EXPECT(!str_equal(nothing, light));
}

void base_test_str_cut(void)
{
    str before = STR_EMPTY;
    str after = STR_EMPTY;

    TEST_EXPECT(str_cut(STR("homie/5/tnn-sim-1"), '/', &before, &after));
    TEST_EXPECT(str_equal(before, STR("homie")) && str_equal(after, STR("5/tnn-sim-1")));

    TEST_EXPECT(str_cut(STR("/x"), '/', &before, &after));
    TEST_EXPECT(before.length == 0 && str_equal(after, STR("x")));
    TEST_EXPECT(str_cut(STR("x/"), '/', &before, &after));
    TEST_EXPECT(str_equal(before, STR("x")) && after.length == 0);

    TEST_EXPECT(!str_cut(STR("$state"), '/', &before, &after));
    TEST_EXPECT(str_equal(before, STR("$state")) && after.length == 0);
}

void base_test_str_from_cstr(void)
{
    TEST_EXPECT_STR(str_from_cstr("1884"), STR("1884"));
}

void base_test_str_to_u64(void)
{
    u64 value = 42;
    TEST_EXPECT(str_to_u64(STR("1884"), &value) && value == 1884);
    TEST_EXPECT(str_to_u64(STR("0"), &value) && value == 0);
    TEST_EXPECT(str_to_u64(STR("18446744073709551615"), &value) && value == UINT64_MAX);

    value = 42;
    TEST_EXPECT(!str_to_u64(STR("18446744073709551616"), &value));
    TEST_EXPECT(!str_to_u64(STR_EMPTY, &value));
    TEST_EXPECT(!str_to_u64(STR("-1"), &value));
    TEST_EXPECT(!str_to_u64(STR("12a"), &value));
    TEST_EXPECT(!str_to_u64(STR(" 1"), &value));
    TEST_EXPECT(value == 42);
}

void base_test_str_to_u64_range(void)
{
    u64 port = 1883;
    TEST_EXPECT(str_to_u64_range(STR("1"), 1, 65535, &port) && port == 1);
    TEST_EXPECT(str_to_u64_range(STR("65535"), 1, 65535, &port) && port == 65535);

    port = 1883;
    TEST_EXPECT(!str_to_u64_range(STR("0"), 1, 65535, &port));
    TEST_EXPECT(!str_to_u64_range(STR("65536"), 1, 65535, &port));
    TEST_EXPECT(!str_to_u64_range(STR("18a3"), 1, 65535, &port));
    TEST_EXPECT(!str_to_u64_range(STR_EMPTY, 1, 65535, &port));
    TEST_EXPECT(port == 1883);
}

void base_test_cstr_to_u64_range(void)
{
    u64 port = 1883;
    TEST_EXPECT(cstr_to_u64_range("1884", 1, 65535, &port) && port == 1884);

    port = 1883;
    TEST_EXPECT(!cstr_to_u64_range("65536", 1, 65535, &port));
    TEST_EXPECT(!cstr_to_u64_range("", 1, 65535, &port));
    TEST_EXPECT(port == 1883);
}

void base_test_str_find(void)
{
    const str url = STR("http://127.0.0.1:8080");
    TEST_EXPECT(str_starts_with(url, STR("http://")));
    TEST_EXPECT(str_starts_with(url, STR_EMPTY));
    TEST_EXPECT(!str_starts_with(url, STR("https://")));
    TEST_EXPECT(!str_starts_with(STR("http"), STR("http://")));

    u64 index = 42;
    TEST_EXPECT(str_find(STR("a\r\nb\r\n\r\n"), STR("\r\n"), &index) && index == 1);
    TEST_EXPECT(str_find(STR("a\r\nb\r\n\r\n"), STR("\r\n\r\n"), &index) && index == 4);
    index = 42;
    TEST_EXPECT(!str_find(STR("a\r\nb\r\n"), STR("\r\n\r\n"), &index) && index == 42);
    TEST_EXPECT(!str_find(STR_EMPTY, STR("x"), &index) && index == 42);

    TEST_EXPECT_STR(str_skip(url, 7), STR("127.0.0.1:8080"));
    TEST_EXPECT_STR(str_skip(url, url.length), STR_EMPTY);
    TEST_EXPECT_STR(str_skip(url, 1000), STR_EMPTY);
    const str nothing = {0};
    TEST_EXPECT_STR(str_skip(nothing, 0), STR_EMPTY);
}

void base_test_str_next(void)
{
    str rest = STR("set tnn-sim-1 light/on hello world");
    TEST_EXPECT_STR(str_next(&rest, ' '), STR("set"));
    TEST_EXPECT_STR(str_next(&rest, ' '), STR("tnn-sim-1"));
    TEST_EXPECT_STR(str_next(&rest, ' '), STR("light/on"));
    TEST_EXPECT_STR(rest, STR("hello world"));

    rest = STR("list");
    TEST_EXPECT_STR(str_next(&rest, ' '), STR("list"));
    TEST_EXPECT(rest.length == 0);
    TEST_EXPECT(str_next(&rest, ' ').length == 0);

    rest = STR("a  b");
    TEST_EXPECT_STR(str_next(&rest, ' '), STR("a"));
    TEST_EXPECT_STR(str_next(&rest, ' '), STR_EMPTY);
    TEST_EXPECT_STR(rest, STR("b"));
}

void base_test_str_to_i64(void)
{
    i64 value = 0;
    TEST_EXPECT(str_to_i64(STR("42"), &value) && value == 42);
    TEST_EXPECT(str_to_i64(STR("-5"), &value) && value == -5);
    TEST_EXPECT(str_to_i64(STR("-0"), &value) && value == 0);
    TEST_EXPECT(str_to_i64(STR("9223372036854775807"), &value) && value == INT64_MAX);
    TEST_EXPECT(str_to_i64(STR("-9223372036854775808"), &value) && value == INT64_MIN);

    value = 42;
    TEST_EXPECT(!str_to_i64(STR("9223372036854775808"), &value));
    TEST_EXPECT(!str_to_i64(STR("-9223372036854775809"), &value));
    TEST_EXPECT(!str_to_i64(STR("-"), &value));
    TEST_EXPECT(!str_to_i64(STR("+5"), &value));
    TEST_EXPECT(!str_to_i64(STR("--5"), &value));
    TEST_EXPECT(!str_to_i64(STR("1.5"), &value));
    TEST_EXPECT(!str_to_i64(STR_EMPTY, &value));
    TEST_EXPECT(value == 42);
}

void base_test_str_trim(void)
{
    TEST_EXPECT_STR(str_trim(STR(" \t on \t")), STR("on"));
    TEST_EXPECT_STR(str_trim(STR("a b")), STR("a b"));
    TEST_EXPECT_STR(str_trim_start(STR(" \t on \t")), STR("on \t"));
    TEST_EXPECT_STR(str_trim_end(STR(" \t on \t")), STR(" \t on"));
    TEST_EXPECT_STR(str_trim(STR(" \t ")), STR_EMPTY);
    TEST_EXPECT_STR(str_trim(STR("\non\r")), STR("\non\r"));
    const str nothing = {0};
    TEST_EXPECT_STR(str_trim(nothing), STR_EMPTY);
}

void base_test_writer(void)
{
    u8 buffer[8];
    Writer w = writer_create(buffer, sizeof(buffer));
    write_bytes(&w, STR("abc"));
    write_u8(&w, '-');
    write_bytes(&w, STR_EMPTY);
    write_bytes(&w, (str){0});
    TEST_EXPECT_STR(writer_to_str(&w), STR("abc-"));
    TEST_EXPECT(!w.has_overflown);

    write_bytes(&w, STR("12345"));
    TEST_EXPECT(w.has_overflown && w.length == 4);
    write_bytes(&w, STR("1234"));
    TEST_EXPECT(w.has_overflown);
    TEST_EXPECT_STR(writer_to_str(&w), STR("abc-1234"));
    write_u8(&w, '!');
    TEST_EXPECT(w.has_overflown && w.length == 8);
}

void base_test_write_numbers(void)
{
    u8 buffer[128];
    Writer w = writer_create(buffer, sizeof(buffer));
    write_u64_str(&w, 0);
    write_u8(&w, ' ');
    write_u64_str(&w, UINT64_MAX);
    write_u8(&w, ' ');
    write_i64_str(&w, INT64_MIN);
    write_u8(&w, ' ');
    write_i64_str(&w, INT64_MAX);
    write_u8(&w, ' ');
    write_i64_str(&w, -42);
    TEST_EXPECT_STR(writer_to_str(&w), STR("0 18446744073709551615 -9223372036854775808 9223372036854775807 -42"));

    w = writer_create(buffer, 8);
    write_u64_str(&w, 123456789);
    TEST_EXPECT(w.has_overflown && w.length == 0);
}

void base_test_reader(void)
{
    const u8 expected[] = { 0x01, 0x02, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08 };
    u8 buffer[10];
    Writer w = writer_create(buffer, sizeof(buffer));
    write_u16_be(&w, 0x0102);
    write_u64_be(&w, 0x0102030405060708);
    TEST_EXPECT_BYTES(w.data, w.length, expected, sizeof(expected));

    Reader r = reader_create(buffer, sizeof(buffer));
    TEST_EXPECT(read_u16_be(&r) == 0x0102);
    TEST_EXPECT(read_u64_be(&r) == 0x0102030405060708 && !r.has_error);
    TEST_EXPECT(read_u8(&r) == 0 && r.has_error);
    TEST_EXPECT(read_bytes(&r, 0).length == 0 && r.has_error && r.position == sizeof(buffer));
}

void base_test_datetime_parse(void)
{
    i64 ms = 1;
    TEST_EXPECT(datetime_str_to_ms(STR("1970-01-01T00:00:00Z"), &ms) && ms == 0);
    TEST_EXPECT(datetime_str_to_ms(STR("1970-01-02T00:00:01.5"), &ms) && ms == 86401500);
    TEST_EXPECT(datetime_str_to_ms(STR("1969-12-31T23:59:59.999"), &ms) && ms == -1);
    TEST_EXPECT(datetime_str_to_ms(STR("2026-11-05T14:30:00Z"), &ms) && ms == 1793889000000);
    TEST_EXPECT(datetime_str_to_ms(STR("2026-11-05T14:30"), &ms) && ms == 1793889000000);
    TEST_EXPECT(datetime_str_to_ms(STR("2026-11-05T14:30:00.2509"), &ms) && ms == 1793889000250);
    TEST_EXPECT(datetime_str_to_ms(STR("2024-02-29T00:00:00"), &ms) && ms == 1709164800000);
    TEST_EXPECT(datetime_str_to_ms(STR("2000-02-29T00:00:00"), &ms) && ms == 951782400000);
    TEST_EXPECT(datetime_str_to_ms(STR("2016-12-31T23:59:60Z"), &ms) && ms == 1483228800000);
    TEST_EXPECT(datetime_str_to_ms(STR("0000-01-01T00:00:00Z"), &ms) && ms == -62167219200000);
    TEST_EXPECT(datetime_str_to_ms(STR("9999-12-31T23:59:59Z"), &ms) && ms == 253402300799000);
    TEST_EXPECT(datetime_str_to_ms(STR("2026-11-05T15:30:00+01:00"), &ms) && ms == 1793889000000);
    TEST_EXPECT(datetime_str_to_ms(STR("2026-11-05T09:00:00-05:30"), &ms) && ms == 1793889000000);
    TEST_EXPECT(datetime_str_to_ms(STR("2026-11-05T14:30:00-00:00"), &ms) && ms == 1793889000000);
    TEST_EXPECT(datetime_str_to_ms(STR("2026-11-05 14:30:00z"), &ms) && ms == 1793889000000);
    TEST_EXPECT(datetime_str_to_ms(STR("2026-11-05t14:30:00Z"), &ms) && ms == 1793889000000);
    TEST_EXPECT(datetime_str_to_ms(STR("2026-11-05T14:30Z"), &ms) && ms == 1793889000000);

    const str not_datetimes[] = {
        STR("2026-02-29T00:00:00Z"),
        STR("1900-02-29T00:00:00Z"),
        STR("2026-04-31T00:00:00Z"),
        STR("2026-13-01T00:00:00Z"),
        STR("2026-00-10T00:00:00Z"),
        STR("2026-11-00T00:00:00Z"),
        STR("2026-11-05T24:00:00Z"),
        STR("2026-11-05T14:60:00Z"),
        STR("2026-11-05T14:30:61Z"),
        STR("2026-11-05"),
        STR("2026-1-5T07:05:00Z"),
        STR("2026-11-05T7:05:00Z"),
        STR("20261105T143000Z"),
        STR("2026-W45-4T14:30:00Z"),
        STR("2026-11-05T14:30:00.Z"),
        STR("2026-11-05T14:30.5"),
        STR("2026-11-05T14:30:00+0100"),
        STR("2026-11-05T14:30:00+24:00"),
        STR("2026-11-05 14:30:00"),
        STR("2026-11-05t14:30:00"),
        STR("2026-11-05T14:30+01:00"),
        STR("2026-11-05T14:30z"),
        STR("2026-11-05T14:30:00Z "),
        STR(" 2026-11-05T14:30:00Z"),
        STR_EMPTY,
    };
    for (u32 i = 0; i < ARRAY_COUNT(not_datetimes); i++)
    {
        TEST_EXPECT(!datetime_str_to_ms(not_datetimes[i], &ms));
    }
}

void base_test_duration_parse(void)
{
    i64 s = -1;
    TEST_EXPECT(duration_str_to_s(STR("PT12H5M46S"), &s) && s == 43546);
    TEST_EXPECT(duration_str_to_s(STR("PT5M"), &s) && s == 300);
    TEST_EXPECT(duration_str_to_s(STR("PT90M"), &s) && s == 5400);
    TEST_EXPECT(duration_str_to_s(STR("PT1H30S"), &s) && s == 3630);
    TEST_EXPECT(duration_str_to_s(STR("PT0S"), &s) && s == 0);
    TEST_EXPECT(duration_str_to_s(STR("PT2562047788015215H"), &s) && s == 2562047788015215 * 3600);

    const str not_durations[] = {
        STR("PT2562047788015216H"),
        STR("PT"),
        STR("P1D"),
        STR("P1DT2H"),
        STR("PT1.5S"),
        STR("PT-5S"),
        STR("PT5M3H"),
        STR("PT1H1H"),
        STR("pt5m"),
        STR("5M"),
        STR("PT5"),
        STR("PT5M "),
        STR_EMPTY,
    };
    for (u32 i = 0; i < ARRAY_COUNT(not_durations); i++)
    {
        TEST_EXPECT(!duration_str_to_s(not_durations[i], &s));
    }
}

internal str base_test_f64_str(u8 *buffer, const f64 value, const u32 decimals)
{
    Writer w = writer_create(buffer, 32);
    write_f64_str_rounded(&w, value, decimals);
    return writer_to_str(&w);
}

void base_test_write_f64(void)
{
    u8 buffer[32];
    TEST_EXPECT_STR(base_test_f64_str(buffer, 21.5, 6), STR("21.5"));
    TEST_EXPECT_STR(base_test_f64_str(buffer, -42.75, 6), STR("-42.75"));
    TEST_EXPECT_STR(base_test_f64_str(buffer, 100.0, 6), STR("100"));
    TEST_EXPECT_STR(base_test_f64_str(buffer, 0.05, 6), STR("0.05"));
    TEST_EXPECT_STR(base_test_f64_str(buffer, 123456789.125, 6), STR("123456789.125"));
    TEST_EXPECT_STR(base_test_f64_str(buffer, 1.0 / 3.0, 6), STR("0.333333"));
    TEST_EXPECT_STR(base_test_f64_str(buffer, 2.0 / 3.0, 6), STR("0.666667"));
    TEST_EXPECT_STR(base_test_f64_str(buffer, 0.1 + 0.2, 6), STR("0.3"));
    TEST_EXPECT_STR(base_test_f64_str(buffer, 3.14159, 2), STR("3.14"));
    TEST_EXPECT_STR(base_test_f64_str(buffer, 2.5, 0), STR("3"));
    TEST_EXPECT_STR(base_test_f64_str(buffer, 0.9999996, 6), STR("1"));
    TEST_EXPECT_STR(base_test_f64_str(buffer, 0.0, 6), STR("0"));
    TEST_EXPECT_STR(base_test_f64_str(buffer, -0.0, 6), STR("0"));
    TEST_EXPECT_STR(base_test_f64_str(buffer, -0.0000001, 6), STR("0"));

    f64 huge = 1e308;
    const f64 infinity = huge * 10.0;
    const f64 nan = infinity - infinity;
    TEST_EXPECT(base_test_f64_str(buffer, infinity, 6).length == 0);
    TEST_EXPECT(base_test_f64_str(buffer, -infinity, 6).length == 0);
    TEST_EXPECT(base_test_f64_str(buffer, nan, 6).length == 0);
    TEST_EXPECT(base_test_f64_str(buffer, 1.9e19, 6).length == 0);
    TEST_EXPECT_STR(base_test_f64_str(buffer, 1.8e19, 6), STR("18000000000000000000"));

    Writer w = writer_create(buffer, 3);
    write_f64_str_rounded(&w, 21.5, 6);
    TEST_EXPECT(w.has_overflown);
}

void base_test_duration_write(void)
{
    const i64 seconds[] = { 0, 5, 60, 3600, 5405, 3605, 43546, INT64_MAX };
    const str texts[] = {
        STR("PT0S"),
        STR("PT5S"),
        STR("PT1M"),
        STR("PT1H"),
        STR("PT1H30M5S"),
        STR("PT1H5S"),
        STR("PT12H5M46S"),
        STR("PT2562047788015215H30M7S"),
    };

    for (u32 i = 0; i < ARRAY_COUNT(seconds); i++)
    {
        u8 buffer[32];
        Writer w = writer_create(buffer, sizeof(buffer));
        write_duration_str(&w, seconds[i]);
        TEST_EXPECT_STR(writer_to_str(&w), texts[i]);
        i64 back = -1;
        TEST_EXPECT(duration_str_to_s(writer_to_str(&w), &back) && back == seconds[i]);
    }
    u8 buffer[32];
    Writer w = writer_create(buffer, sizeof(buffer));
    write_duration_str(&w, -1);
    TEST_EXPECT(w.length == 0 && !w.has_overflown);
}

void base_test_datetime_write(void)
{
    const i64 moments[] = {
        0,
        1793889000250,
        -1,
        951782400000,
        1735689599000,
        -62167219200000,
        253402300799000,
    };
    const str texts[] = {
        STR("1970-01-01T00:00:00Z"),     
        STR("2026-11-05T14:30:00.250Z"),
        STR("1969-12-31T23:59:59.999Z"), 
        STR("2000-02-29T00:00:00Z"),
        STR("2024-12-31T23:59:59Z"),
        STR("0000-01-01T00:00:00Z"),
        STR("9999-12-31T23:59:59Z")
    };

    for (u32 i = 0; i < ARRAY_COUNT(moments); i++)
    {
        u8 buffer[32];
        Writer w = writer_create(buffer, sizeof(buffer));
        write_datetime_utc_str(&w, moments[i]);
        TEST_EXPECT_STR(writer_to_str(&w), texts[i]);
        i64 back = 1;
        TEST_EXPECT(datetime_str_to_ms(writer_to_str(&w), &back) && back == moments[i]);
    }
    i64 year_2024 = 0;
    TEST_EXPECT(datetime_str_to_ms(STR("2024-01-01T00:00:00Z"), &year_2024));
    for (i64 day = 0; day < 731; day++)
    {
        u8 buffer[32];
        Writer w = writer_create(buffer, sizeof(buffer));
        write_datetime_utc_str(&w, year_2024 + day * TIME_MS_PER_D);
        i64 back = 0;
        TEST_EXPECT(datetime_str_to_ms(writer_to_str(&w), &back) && back == year_2024 + day * TIME_MS_PER_D);
    }
    u8 buffer[32];
    Writer w = writer_create(buffer, sizeof(buffer));
    write_datetime_utc_str(&w, -62167219200001);
    write_datetime_utc_str(&w, 253402300800000);
    TEST_EXPECT(w.length == 0 && !w.has_overflown);
}

void base_test_random(void)
{
    Random r = random_create(1);
    TEST_EXPECT(random_u64(&r) == 0x47E4CE4B896CDD1Dull);
    TEST_EXPECT(random_u64(&r) == 0xABCFA6A8E079651Dull);
    TEST_EXPECT(random_u64(&r) == 0xB9D10D8FEB731F57ull);

    Random zero = random_create(0);
    TEST_EXPECT(zero.state != 0 && random_u64(&zero) != 0);

    u32 counts[10] = {0};
    for (u32 i = 0; i < 1000; i++)
    {
        const u64 n = random_below(&r, 10);
        TEST_EXPECT(n < 10);
        counts[n < 10 ? n : 0] += 1;
    }
    for (u32 i = 0; i < 10; i++)
    {
        TEST_EXPECT(counts[i] > 50);
    }

}