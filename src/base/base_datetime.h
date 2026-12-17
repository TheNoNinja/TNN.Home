#ifndef BASE_DATETIME_H
#define BASE_DATETIME_H

#include "base/base_types.h"
#include "base/base_str.h"

#define TIME_H_PER_D   24
#define TIME_M_PER_H   60
#define TIME_S_PER_H   3600
#define TIME_S_PER_M   60
#define TIME_MS_PER_D  86400000
#define TIME_MS_PER_H  3600000
#define TIME_MS_PER_M  60000
#define TIME_MS_PER_S  1000
#define TIME_US_PER_MS 1000
#define TIME_NS_PER_S  1000000000
#define TIME_NS_PER_MS 1000000
#define TIME_NS_PER_US 1000

u16 days_before_month(const u16 month);
i64 days_before_year(const i64 year);
b32 is_leap_year(const u32 year);
b32 datetime_str_to_ms(const str value, i64 *ms);
b32 duration_str_to_s(const str value, i64 *s);

#endif