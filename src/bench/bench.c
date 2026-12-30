#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "bench/bench.h"

#define BENCH_LINE_MAX 256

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

internal b32 bench_compare_line(const char *before_line, const char *after_line)
{
    BenchValue before;
    BenchValue after;
    if (!bench_value_parse(before_line, &before) || !bench_value_parse(after_line, &after) || strcmp(before.name, after.name) != 0)
    {
        return 0;
    }
    const int decimals = before.unit[0] != '\0' ? 1 : 0;
    printf("  %-6s %10.*f %-2s -> %10.*f", before.name, decimals, before.value, before.unit, decimals, after.value);
    if (before.value > 0.0)
    {
        printf(" %-2s %+8.1f %%", before.unit, (after.value - before.value) / before.value * 100.0);
    }
    printf("\n");
    return 1;
}

b32 bench_compare(const char *before_path, const char *after_path)
{
    FILE *before = fopen(before_path, "r");
    if (!before)
    {
        LOG_ERROR("cannot open %s: %s", before_path, strerror(errno));
        return 0;
    }

    FILE *after = fopen(after_path, "r");
    if (!after)
    {
        LOG_ERROR("cannot open %s: %s", after_path, strerror(errno));
        fclose(before);
        return 0;
    }

    char a[BENCH_LINE_MAX];
    char b[BENCH_LINE_MAX];
    b32 ok = 1;
    for (u32 line = 1; ok; line++)
    {
        const b32 more_a = fgets(a, sizeof(a), before) != 0;
        const b32 more_b = fgets(b, sizeof(b), after) != 0;
        if (!more_a || !more_b)
        {
            if(more_a != more_b)
            {
                LOG_ERROR("%s ends at line %u, the other file goes on", more_a ? after_path : before_path, (unsigned)line);
                ok = 0;
            }
            break;
        }

        a[strcspn(a, "\n")] = '\0';
        b[strcspn(b, "\n")] = '\0';
        if (a[0] == ' ')
        {
            ok = bench_compare_line(a, b);
        }
        else
        {
            const u64 name = strcspn(a, ":");
            ok = name == strcspn(b, ":") && strncmp(a, b, name) == 0;
            if (ok && strcmp(a, b) == 0)
            {
                printf("%s\n", a);
            }
            else if (ok)
            {
                printf("before: %s\nafter:  %s\n", a, b);
            }
        }
        if (!ok)
        {
            LOG_ERROR("line %u does not match: '%s' and '%s'", (unsigned)line, a, b);
        }
    }
    fclose(before);
    fclose(after);
    return ok;
}