#include "homie/homie_format.h"
#include "json/json.h"

#include <float.h>
#include <stdlib.h>
#include <string.h>

internal b32 homie_payload_float(const str value)
{
    str rest = value;
    str_take(&rest, '-');
    if (str_take_digits(&rest) == 0)
    {
        return 0;
    }
    if (str_take(&rest, '.') && str_take_digits(&rest) == 0)
    {
        return 0;
    }
    if (str_take(&rest, 'e') || str_take(&rest, 'E'))
    {
        str_take(&rest, '-');
        if (str_take_digits(&rest) == 0)
        {
            return 0;
        }
    }
    return rest.length == 0;
}

internal b32 homie_payload_json(const str value)
{
    JsonReader r = json_reader_create(value.data, value.length);
    json_read_skip(&r);
    if (r.has_error)
    {
        return 0;
    }
    const u8 last = r.data[r.position - 1];
    json_read_end(&r);
    return !r.has_error && (last == '}' || last == ']');
}

internal b32 homie_float_read(const str text, f64 *out)
{
    if (!homie_payload_float(text))
    {
        return 0;
    }
    str digits = text;
    const b32 is_negative = str_take(&digits, '-');
    while (digits.length > 1 && digits.data[0] == '0' && digits.data[1] >= '0' && digits.data[1] <= '9')
    {
        digits = str_skip(digits, 1);
    }
    if(digits.length > HOMIE_VALUE_MAX)
    {
        return 0;
    }
    char copy[HOMIE_VALUE_MAX + 1];
    memcpy(copy, digits.data, digits.length);
    copy[digits.length] = 0;
    const f64 number = strtod(copy, 0);
    if (number > DBL_MAX)
    {
        return 0;
    }
    *out = is_negative ? -number : number;
    return 1;
}

internal b32 homie_format_number(const HomieDatatype datatype, const str text, i64 *integer, f64 *number)
{
    if (datatype == HOMIE_DATATYPE_INTEGER)
    {
        return str_to_i64(text, integer);
    }
    return homie_float_read(text, number);
}

internal b32 homie_format_range(const HomieDatatype datatype, const str text, HomieFormat *f)
{
    str min = STR_EMPTY;
    str rest = STR_EMPTY;
    if (!str_cut(text, ':', &min, &rest))
    {
        return 0;
    }
    str max = STR_EMPTY;
    str step = STR_EMPTY;
    str_cut(rest, ':', &max, &step);
    u64 index = 0;
    if (str_find(step, STR(":"), &index))
    {
        return 0;
    }

    f->has_min = min.length > 0;
    f->has_max = max.length > 0;
    f->has_step = step.length > 0;
    if((f->has_min && !homie_format_number(datatype, min, &f->integer_min, &f->float_min)) || (f->has_max && !homie_format_number(datatype, max, &f->integer_max, &f->float_max)) || (f->has_step && !homie_format_number(datatype, step, &f->integer_step, &f->float_step)))
    {
        return 0;
    }

    if (datatype == HOMIE_DATATYPE_INTEGER)
    {
        return (!f->has_step || f->integer_step > 0) && (!f->has_min || !f->has_max || f->integer_min <= f->integer_max);
    }
    return (!f->has_step || f->float_step > 0) && (!f->has_min || !f->has_max || f->float_min <= f->float_max);
}

internal i32 homie_format_find(const str list, const str value)
{
    str rest = list;
    i32 index = 0;
    b32 has_more = 1;
    while (has_more)
    {
        str item = STR_EMPTY;
        has_more = str_cut(rest, ',', &item, &rest);
        if (str_equal(item, value))
        {
            return index;
        }
        index += 1;
    }
    return -1;
}

internal u32 homie_format_list(const str text)
{
    str rest = text;
    u32 count = 0;
    b32 has_more = 1;
    while (has_more)
    {
        str value = STR_EMPTY;
        has_more = str_cut(rest, ',', &value, &rest);
        if (value.length == 0 || homie_format_find(text, value) != (i32)count)
        {
            return 0;
        }
        count += 1;
    }
    return count;
}

internal HomieColorModel homie_color_model(const str word)
{
    if (str_equal(word, STR("rgb"))) 
    {
        return HOMIE_COLOR_RGB;
    }
    if (str_equal(word, STR("hsv")))
    {
        return HOMIE_COLOR_HSV;
    }
    if (str_equal(word, STR("xyz")))
    {
        return HOMIE_COLOR_XYZ;
    }
    return HOMIE_COLOR_NONE;
}

internal b32 homie_format_colors(const str text)
{
    if (homie_format_list(text) == 0)
    {
        return 0;
    }
    str rest = text;
    b32 has_more = 1;
    while(has_more)
    {
        str word = STR_EMPTY;
        has_more = str_cut(rest, ',', &word, &rest);
        if (homie_color_model(word) == HOMIE_COLOR_NONE)
        {
            return 0;
        }
    }
    return 1;
}

b32 homie_format_parse(const HomieDatatype datatype, const str text, HomieFormat *out)
{
    *out = (HomieFormat){0};
    if (text.length > HOMIE_FORMAT_MAX)
    {
        return 0;
    }
    if (text.length >0)
    {
        memcpy(out->text, text.data, text.length);
    }
    out->text_length = (u8)text.length;

    switch(datatype)
    {
        case HOMIE_DATATYPE_NONE:    return 0;
        case HOMIE_DATATYPE_INTEGER:
        case HOMIE_DATATYPE_FLOAT:   return text.length == 0 || homie_format_range(datatype, text, out);
        case HOMIE_DATATYPE_ENUM:    return homie_format_list(text) > 0;
        case HOMIE_DATATYPE_BOOLEAN: return text.length == 0 || homie_format_list(text) == 2;
        case HOMIE_DATATYPE_COLOR:   return homie_format_colors(text);
        case HOMIE_DATATYPE_STRING:
        case HOMIE_DATATYPE_DATETIME:
        case HOMIE_DATATYPE_DURATION:
        case HOMIE_DATATYPE_JSON:    return 1;
    }
    return 0;
}

str homie_format_str(const HomieFormat *f)
{
    return (str){ (u8 *)f->text, f->text_length };
}

internal b32 homie_integer_round(const i64 value, const i64 base, const i64 step, i64 *out)
{
    const u64 size = step;
    if (value >= base)
    {
        const u64 distance = (u64)value - (u64)base;
        u64 steps = distance / size;
        if ((distance % size) * 2 >= size)
        {
            steps += 1;
        } 
        const u64 room = (u64)INT64_MAX - (u64)base;
        if(steps > room / size)
        {
            return 0;
        }
        *out = (i64)((u64)base + steps * size);
    }
    else 
    {
        const u64 distance = (u64) base - (u64)value;
        u64 steps = distance / size;
        if ((distance % size) * 2 > size)
        {
            steps += 1;
        }
        const u64 room = (u64)base - (u64)INT64_MIN;
        if (steps > room / size)
        {
            return 0;
        }
        *out = (i64)((u64)base - steps * size);
    }
    return 1;
}

b32 homie_integer_parse(const HomieFormat *f, const str value, i64 *out)
{
    i64 number = 0;
    if (!str_to_i64(value, &number))
    {
        return 0;
    }
    if (f->has_step && (f->has_min || f->has_max))
    {
        const i64 base = f->has_min ? f->integer_min : f->integer_max;
        if (!homie_integer_round(number, base, f->integer_step, &number))
        {
            return 0;
        }
    }
    if ((f->has_min && number < f->integer_min) || (f->has_max && number > f->integer_max))
    {
        return 0;
    }
    *out = number;
    return 1;
}

internal f64 homie_floor(const f64 x)
{
    if (x >= 4503599627370496.0 || x <= -4503599627370496.0)
    {
        return x;
    }
    const f64 cut = (f64)(i64)x;
    return cut > x ? cut - 1 : cut;
}

b32 homie_float_parse(const HomieFormat *f, const str value, f64 *out)
{
    f64 number = 0;
    if (!homie_float_read(value, &number))
    {
        return 0;
    }
    if (f->has_step && (f->has_min || f->has_max))
    {
        const f64 base = f->has_min ? f->float_min : f->float_max;
        number = homie_floor((number - base) / f->float_step + 0.5) * f->float_step + base;
        if (number > DBL_MAX || number < -DBL_MAX)
        {
            return 0;
        }
    }
    const f64 slack = f->has_step ? f->float_step / 1000000 : 0;
    if ((f->has_min && number < f->float_min - slack) || (f->has_max && number > f->float_max + slack))
    {
        return 0;
    }
    *out = number;
    return 1;
}

i32 homie_enum_find(const HomieFormat *f, const str value)
{
    if (value.length == 0)
    {
        return -1;
    }
    return homie_format_find(homie_format_str(f), value);
}

internal const f64 homie_color_max[][3] = {
    [HOMIE_COLOR_RGB] = { 255, 255, 255 },
    [HOMIE_COLOR_HSV] = { 360, 100, 100 },
    [HOMIE_COLOR_XYZ] = { 1, 1 },
};

b32 homie_color_parse(const HomieFormat *f, const str value, HomieColor *out)
{
    str word = STR_EMPTY;
    str rest = STR_EMPTY;
    str_cut(value, ',', &word, &rest);
    HomieColor color = { .model = homie_color_model(word) };
    if (color.model == HOMIE_COLOR_NONE || homie_format_find(homie_format_str(f), word) < 0)
    {
        return 0;
    }

    const u32 count = color.model == HOMIE_COLOR_XYZ ? 2 : 3;
    for (u32 i = 0; i < count; i++)
    {
        str number = STR_EMPTY;
        const b32 has_more = str_cut(rest, ',', &number, &rest);
        if (has_more != (i + 1 < count))
        {
            return 0;
        }
        f64 x = 0;
        if (!homie_float_read(number, &x) || x < 0 || x > homie_color_max[color.model][i])
        {
            return 0;
        }
        color.values[i] = x;
    }
    if (color.model == HOMIE_COLOR_XYZ)
    {
        color.values[2] = 1 - color.values[0] - color.values[1];
        if (color.values[2] < 0)
        {
            return 0;
        }
    }
    *out = color;
    return 1;
}

void homie_color_write(Writer *w, const HomieColor *color)
{
    str name = STR_EMPTY;
    switch (color->model)
    {
        case HOMIE_COLOR_NONE: return;
        case HOMIE_COLOR_RGB: name = STR("rgb"); break;
        case HOMIE_COLOR_HSV: name = STR("hsv"); break;
        case HOMIE_COLOR_XYZ: name = STR("xyz"); break;
    }
    write_bytes(w, name);
    const u32 count = color->model == HOMIE_COLOR_XYZ ? 2 : 3;
    for (u32 i = 0; i < count; i++)
    {
        write_u8(w, ',');
        write_f64_str(w, color->values[i]);
    }
}

b32 homie_string_parse(const str value, str *text)
{
    if (value.length == 0)
    {
        return 0;
    }
    const b32 is_empty = value.length == 1 && value.data[0] == 0;
    *text = is_empty ? STR_EMPTY : value;
    return 1;
}

b32 homie_payload_valid(const HomieDatatype datatype, const HomieFormat *f, const str value)
{
    if (value.length == 0)
    {
        return 0;
    }
    i64 integer = 0;
    f64 number = 0;
    HomieColor color = {0};
    str text = STR_EMPTY;
    switch (datatype)
    {
        case HOMIE_DATATYPE_NONE:     return 0;
        case HOMIE_DATATYPE_BOOLEAN:  return str_equal(value, STR("true")) || str_equal(value, STR("false"));
        case HOMIE_DATATYPE_INTEGER:  return homie_integer_parse(f, value, &integer);
        case HOMIE_DATATYPE_FLOAT:    return homie_float_parse(f, value, &number);
        case HOMIE_DATATYPE_ENUM:     return homie_enum_find(f, value) >= 0;
        case HOMIE_DATATYPE_JSON:     return homie_payload_json(value);
        case HOMIE_DATATYPE_STRING:   return homie_string_parse(value, &text);
        case HOMIE_DATATYPE_COLOR:    return homie_color_parse(f, value, &color);
        case HOMIE_DATATYPE_DATETIME: return datetime_str_to_ms(value, &integer);
        case HOMIE_DATATYPE_DURATION: return duration_str_to_s(value, &integer);
    }

    return 0;
}