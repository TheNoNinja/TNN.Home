#include <stdarg.h>
#include <stdio.h>
#include <time.h>

#include "bench/bench.h"

#ifdef NDEBUG
#define BENCH_BUILD "release"
#else
#define BENCH_BUILD "debug"
#endif

void bench_print_header(const char *program, const char *format, ...)
{
    char date[32];
    const time_t now = time(0);
    strftime(date, sizeof(date), "%Y-%m-%d %H:%M", localtime(&now));
    printf("%s: ", program);
    va_list arguments;
    va_start(arguments, format);
    vprintf(format, arguments);
    va_end(arguments);
    printf(", %s build, %s\n", BENCH_BUILD, date);
}

void bench_print_count(const char *name, const u64 count)
{
    printf("  %-5s %10llu\n", name, (unsigned long long)count);
}

b32 bench_value_parse(const char *line, BenchValue *value)
{
    *value = (BenchValue){0};
    if (line[0] != ' ')
    {
        return 0;
    }
    return sscanf(line, "%15s %lf %7s", value->name, &value->value, value->unit) >= 2;
}