#ifndef BENCH_H
#define BENCH_H

#include "base/base.h"

#define BENCH_NAME_MAX 16
#define BENCH_UNIT_MAX 8

typedef struct BenchValue BenchValue;
struct BenchValue
{
    char name[BENCH_NAME_MAX];
    f64 value;
    char unit[BENCH_UNIT_MAX];
};

void bench_print_header(const char *program, const char *format, ...) __attribute__((format(printf, 2, 3)));
void bench_print_count(const char *name, u64 count);

b32 bench_value_parse(const char *line, BenchValue *value);
b32 bench_compare(const char *before_path, const char *after_path);

#endif