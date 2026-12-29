#include "test.h"
#include "bench/bench.h"

void bench_test_value_parse(void)
{
    BenchValue value;
    TEST_EXPECT(bench_value_parse("  p50        217.5 us", &value));
    TEST_EXPECT_STR(str_from_cstr(value.name), STR("p50"));
    TEST_EXPECT(value.value == 217.5);
    TEST_EXPECT_STR(str_from_cstr(value.unit), STR("us"));
    TEST_EXPECT(bench_value_parse("  p99.9    10240.0 us", &value));
    TEST_EXPECT_STR(str_from_cstr(value.name), STR("p99.9"));
    TEST_EXPECT(value.value == 10240.0);
    TEST_EXPECT(bench_value_parse("  lost           3", &value));
    TEST_EXPECT_STR(str_from_cstr(value.name), STR("lost"));
    TEST_EXPECT(value.value == 3.0);
    TEST_EXPECT(value.unit[0] == '\0');
}

void bench_test_value_invalid(void)
{
    BenchValue value;
    TEST_EXPECT(!bench_value_parse("latency: 60000 samples", &value));
    TEST_EXPECT(!bench_value_parse("lost 3", &value));
    TEST_EXPECT(!bench_value_parse("", &value));
    TEST_EXPECT(!bench_value_parse("  ", &value));
    TEST_EXPECT(!bench_value_parse("  min", &value));
    TEST_EXPECT(!bench_value_parse("  min us", &value));
    TEST_EXPECT(!bench_value_parse("  a-name-that-is-too-long 3", &value));
}