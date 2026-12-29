#ifndef BENCH_H
#define BENCH_H

#include "base/base.h"

void bench_print_header(const char *program, const char *format, ...) __attribute__((format(printf, 2, 3)));
void bench_print_count(const char *name, u64 count);

#endif