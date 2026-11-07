#include "base/base_datetime.h"

internal const u16 days_before_month_list[13] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334, 365 };
u16 days_before_month(const u16 month) 
{
    return days_before_month_list[month];
}

i64 days_before_year(const i64 year)
{
    return 365 * year + (year + 3) / 4 - (year + 99) / 100 + (year + 399) / 400;
}

b32 is_leap_year(const u32 year)
{
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

b32 datetime_str_to_ms_utc(const str value, i64 *ms)
{
    str rest = value;
    u32 year = 0;
    u32 month = 0;
    u32 day = 0;

    if (!str_take_to_u32(&rest, 4, &year) || !str_take(&rest, '-') || !str_take_to_u32(&rest, 2, &month) || !str_take(&rest, '-') || !str_take_to_u32(&rest, 2, &day) || month < 1 || month > 12 || day < 1)
    {
        return 0;
    }
    u32 days_in_month = days_before_month(month) - days_before_month(month - 1); // 31
    if (month == 2 && is_leap_year(year))
    {
        days_in_month += 1;
    }
    if (day > days_in_month)
    {
        return 0;
    }

    u32 hour = 0;
    u32 minute = 0;
    u32 second = 0;
    if (!str_take(&rest, 'T') || !str_take_to_u32(&rest, 2, &hour) || !str_take(&rest, ':') || !str_take_to_u32(&rest, 2, &minute))
    {
        return 0;
    }
    const b32 has_seconds = str_take(&rest, ':');
    if(has_seconds && !str_take_to_u32(&rest, 2, &second))
    {
        return 0;
    }
    if (hour > 23 || minute > 59 || second > 60)
    {
        return 0;
    }

    u32 millisecond = 0;
    if (has_seconds && str_take(&rest, '.'))
    {
        const str fraction = rest;
        const u64 count = str_take_digits(&rest);
        if (count == 0)
        {
            return 0;
        }
        for (u64 i = 0; i < 3; i++)
        {
            millisecond = millisecond * 10 + (i < count ? (u32)(fraction.data[i] - '0') : 0);
        }
    }
    str_take(&rest, 'Z');
    if (rest.length > 0)
    {
        return 0;
    }

    i64 days = days_before_year(year) - days_before_year(1970) + days_before_month(month - 1) + day - 1;
    if (month > 2 && is_leap_year(year))
    {
        days += 1;
    }
    const i64 seconds = ((days * TIME_H_PER_D + hour) * TIME_M_PER_H + minute) * TIME_S_PER_M + second;
    *ms = seconds * TIME_MS_PER_S + millisecond;
    return 1;
}