#include "base/base_writer.h"
#include "base/base_assert.h"
#include "base/base_datetime.h"

#include <string.h>

Writer writer_create(u8 *buffer, const u64 capacity)
{
    ASSERT(buffer != 0);

    Writer w = {0};
    w.data = buffer;
    w.capacity = capacity;
    return w;
}

str writer_to_str(const Writer *w)
{
    return (str){ w->data, w->length };
}

internal void write_digits(Writer *w, const i64 value, const u32 count)
{
    i64 divisor = 1;
    for (u32 i = 1; i < count; i++)
    {
        divisor *= 10;
    }
    for (; divisor > 0; divisor /= 10)
    {
        write_u8(w, (u8)('0' + value / divisor % 10));
    }
}

void write_u8(Writer *w, const u8 value)
{
    if (w->length + 1 > w->capacity)
    {
        w->has_overflown = 1;
        return;
    }
    w->data[w->length] = value;
    w->length += 1;
}

void write_bytes(Writer *w, const str bytes)
{
    if (w->length + bytes.length > w->capacity)
    {
        w->has_overflown = 1;
        return;
    }
    if (bytes.length > 0)
    {
        memcpy(w->data + w->length, bytes.data, bytes.length);
    }
    w->length += bytes.length;
}

void write_u16_be(Writer *w, const u16 value)
{
    write_u8(w, (u8)(value >> 8));
    write_u8(w, (u8)(value & 0xFF));
}

void write_u64_be(Writer *w, const u64 value)
{
    for (i32 i = 7; i >= 0; i--)
    {
        write_u8(w, (u8)(value >> (8 * i)));
    }
}

void write_u64_str(Writer *w, const u64 value)
{
    u8 digits[20];
    u32 count = 0;
    u64 left = value;
    do 
    {
        digits[sizeof(digits) - 1 - count] = (u8)('0' + left % 10);
        left = left / 10;
        count += 1;
    } while (left > 0);
    write_bytes(w, (str){ digits + sizeof(digits) - count, count });
}

void write_i64_str(Writer *w, const i64 value)
{
    const u64 magnitude = value < 0 ? 0 - (u64)value : (u64)value;
    if(value < 0)
    {
        write_u8(w, '-');
    }
    write_u64_str(w, magnitude);
}

void write_f64_str(Writer *w, const f64 value)
{
    write_f64_str_rounded(w, value, 6);
}

void write_f64_str_rounded(Writer *w, const f64 value, const u32 decimals)
{
    ASSERT(decimals <= 15);

    const f64 magnitude = value < 0 ? -value : value;
    if (!(magnitude < 18446744073709551616.0))
    {
        return;
    }

    u64 scale = 1;
    for (u32 i = 0; i < decimals; i++)
    {
        scale *= 10;
    }

    u64 whole = (u64)magnitude;
    u64 fraction = (u64)((magnitude - (f64)whole) * (f64)scale + 0.5);
    if (fraction >= scale)
    {
        whole += 1;
        fraction = 0;
    }

    if (value < 0 && (whole > 0 || fraction > 0))
    {
        write_u8(w, '-');
    }
    write_u64_str(w, whole);
    if (fraction == 0)
    {
        return;
    }

    write_u8(w, '.');
    u64 divisor = scale / 10;
    while (fraction > 0)
    {
        write_u8(w, (u8)('0' + fraction / divisor));
        fraction = fraction % divisor;
        divisor = divisor / 10;
    }
}

void write_duration_str(Writer *w, const i64 seconds)
{
    if (seconds < 0)
    {
        return;
    }

    
    const u8 letters[3] = { 'H', 'M', 'S' };
    const i64 parts[3] = { seconds / TIME_S_PER_H, seconds / TIME_S_PER_M % TIME_M_PER_H, seconds % TIME_S_PER_M };
    write_bytes(w, STR("PT"));
    for (u32 i = 0; i < 3; i++)
    {
        if (parts[i] > 0)
        {
            write_i64_str(w, parts[i]);
            write_u8(w, letters[i]);
        }
    }
    if (seconds == 0)
    {
        write_bytes(w, STR("0S"));
    }
}

void write_datetime_utc_str(Writer *w, const i64 ms)
{
    const i64 first = (days_before_year(0) - days_before_year(1970)) * TIME_MS_PER_D;
    const i64 end = (days_before_year(10000) - days_before_year(1970)) * TIME_MS_PER_D;
    if (ms < first || ms >= end)
    {
        return;
    }

    i64 days = ms / TIME_MS_PER_D;
    i64 rest = ms % TIME_MS_PER_D;
    if (rest < 0)
    {
        days -= 1;
        rest += TIME_MS_PER_D;
    }

    days += days_before_year(1970);
    i64 year = days / 366;
    while (days_before_year(year + 1) <= days)
    {
        year += 1;
    }
    days -= days_before_year(year);

    const b32 is_leap = is_leap_year((u32)year);
    u16 month = 0;
    i64 start = 0;
    while (month < 11)
    {
        const i64 next = days_before_month((u16)(month + 1)) + (is_leap && month + 1 >= 2 ? 1 : 0);
        if (next > days)
        {
            break;
        }
        month += 1;
        start = next;
    }

    write_digits(w, year, 4);
    write_u8(w, '-');
    write_digits(w, month + 1, 2);
    write_u8(w, '-');
    write_digits(w, days - start + 1, 2);
    write_u8(w, 'T');
    write_digits(w, rest / TIME_MS_PER_H, 2);
    write_u8(w, ':');
    write_digits(w, rest / TIME_MS_PER_M % TIME_M_PER_H, 2);
    write_u8(w, ':');
    write_digits(w, rest / TIME_MS_PER_S % TIME_S_PER_M, 2);
    if (rest % TIME_MS_PER_S != 0)
    {
        write_u8(w, '.');
        write_digits(w, rest % TIME_MS_PER_S, 3);
    }
    write_u8(w, 'Z');
}