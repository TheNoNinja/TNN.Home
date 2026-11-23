#include "base/base_datetime.h"
#include "base/base_assert.h"

internal const u16 days_before_month_list[13] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334, 365 };
u16 days_before_month(const u16 month) 
{
    ASSERT(month <= 12);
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

b32 datetime_str_to_ms(const str value, i64 *ms)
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

    const u8 separator = rest.length > 0 ? rest.data[0] : 0;
    if (separator != 'T' && separator != 't' && separator != ' ')
    {
        return 0;
    }
    rest = str_skip(rest, 1);

    u32 hour = 0;
    u32 minute = 0;
    u32 second = 0;
    if (!str_take_to_u32(&rest, 2, &hour) || !str_take(&rest, ':') || !str_take_to_u32(&rest, 2, &minute))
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

    const u8 zone = rest.length > 0 ? rest.data[0] : 0;
    i64 offset = 0;
    if (zone == 'Z' || zone == 'z')
    {
        rest = str_skip(rest, 1);
    }
    else if (zone == '+' || zone == '-')
    {
        rest = str_skip(rest, 1);
        u32 zone_hour = 0;
        u32 zone_minute = 0;
        if (!str_take_to_u32(&rest, 2, &zone_hour) || !str_take(&rest, ':') || !str_take_to_u32(&rest, 2, &zone_minute) || zone_hour > 23 || zone_minute > 59)
        {
            return 0;
        }
        offset = zone_hour * TIME_M_PER_H + zone_minute;
        if (zone == '-')
        {
            offset = -offset;
        }
    }

    const b32 is_rfc3339 = has_seconds && zone != 0;
    if (!is_rfc3339 && (separator != 'T' || (zone != 0 && zone != 'Z')))
    {
        return 0;
    }
    
    if (rest.length > 0)
    {
        return 0;
    }

    i64 days = days_before_year(year) - days_before_year(1970) + days_before_month(month - 1) + day - 1;
    if (month > 2 && is_leap_year(year))
    {
        days += 1;
    }
    const i64 seconds = ((days * TIME_H_PER_D + hour) * TIME_M_PER_H + minute) * TIME_S_PER_M + second - offset * TIME_S_PER_M;
    *ms = seconds * TIME_MS_PER_S + millisecond;
    return 1;
}

b32 duration_str_to_s(const str value, i64 *s)
{
    str rest = value;
    if (!str_take(&rest, 'P') || !str_take(&rest, 'T') ||  rest.length == 0)
    {
        return 0;
    }

    const u8  letters[3] = { 'H',  'M', 'S' };
    const i64 sizes[3]   = { 3600, 60,  1   };
    i64 total = 0;
    for (u32 i = 0; i < 3; i++)
    {
        str after = rest;
        const u64 count = str_take_digits(&after);
        if (count == 0 || !str_take(&after, letters[i]))
        {
            continue;
        }
        i64 number = 0;
        if (!str_to_i64((str){ rest.data, count }, &number) || number > (INT64_MAX - total) / sizes[i])
        {
            return 0;
        }
        total += number * sizes[i];
        rest = after;
    }
    if (rest.length > 0)
    {
        return 0;
    }
    *s = total;
    return 1;
}