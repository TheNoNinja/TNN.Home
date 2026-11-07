#include "base/base.h"
#include "homie/homie.h"
#include "json/json.h"

#include <stddef.h>

int LLVMFuzzerTestOneInput(const u8 *data, size_t size);

int LLVMFuzzerTestOneInput(const u8 *data, const size_t size)
{
    JsonReader r = json_reader_create(data, size);
    json_read_skip(&r);
    json_read_end(&r);
    ASSERT(r.position <= r.length);
    ASSERT(r.has_error || r.position == r.length);
    
    HomieDescription description;
    if (homie_description_parse((str){ (u8 *)data, size }, &description))
    {
        ASSERT(description.property_count <= HOMIE_PROPERTY_MAX);
        for (u32 i = 0; i < description.property_count; i++)
        {
            const HomieProperty *p = &description.properties[i];
            ASSERT(homie_id_valid(homie_id_str(&p->node)) && homie_id_valid(homie_id_str(&p->id)));
            ASSERT(p->datatype != HOMIE_DATATYPE_NONE);
        }
    }

    const str value = { (u8*)data, size };
    const HomieFormat none = {0};
    for (u32 d = HOMIE_DATATYPE_INTEGER; d <= HOMIE_DATATYPE_JSON; d++)
    {
        homie_payload_valid((HomieDatatype)d, &none, value);
    }
    ASSERT(!homie_payload_valid(HOMIE_DATATYPE_INTEGER, &none, value) || homie_payload_valid(HOMIE_DATATYPE_FLOAT, &none, value));

    str format = STR_EMPTY;
    str rest = STR_EMPTY;
    str_cut(value, '\n', &format, &rest);
    HomieFormat f = {0};
    for (u32 d = HOMIE_DATATYPE_INTEGER; d <= HOMIE_DATATYPE_JSON; d++)
    {
        if (homie_format_parse((HomieDatatype)d, format, &f))
        {
            ASSERT(str_equal(homie_format_str(&f), format));
            ASSERT(d == HOMIE_DATATYPE_ENUM || d == HOMIE_DATATYPE_COLOR || !homie_payload_valid((HomieDatatype)d, &f, rest) || homie_payload_valid((HomieDatatype)d, &none, rest));
        }
    }
    i64 integer = 0;
    if (homie_format_parse(HOMIE_DATATYPE_INTEGER, format, &f) && homie_integer_parse(&f, rest, &integer))
    {
        ASSERT(!f.has_min || integer >= f.integer_min);
        ASSERT(!f.has_max || integer <= f.integer_max);
    }
    f64 number = 0;
    if (homie_format_parse(HOMIE_DATATYPE_FLOAT, format, &f) && homie_float_parse(&f, rest, &number))
    {
        ASSERT(number == number);
        ASSERT(!f.has_min || !f.has_step || number >= f.float_min - f.float_step);
        ASSERT(!f.has_max || !f.has_step || number <= f.float_max + f.float_step);
        ASSERT(f.has_step || ((!f.has_min || number >= f.float_min) && (!f.has_max || number <= f.float_max)));
    }
    if (homie_format_parse(HOMIE_DATATYPE_ENUM, format, &f))
    {
        str values = format;
        i32 index = 0;
        b32 has_more = 1;
        while (has_more)
        {
            str v = STR_EMPTY;
            has_more = str_cut(values, ',', &v, &values);
            ASSERT(homie_enum_find(&f, v) == index);
            index += 1;
        }
    }
    HomieColor color = {0};
    if (homie_format_parse(HOMIE_DATATYPE_COLOR, format, &f) && homie_color_parse(&f, rest, &color))
    {
        const f64 most = color.model == HOMIE_COLOR_RGB ? 255 : color.model == HOMIE_COLOR_HSV ? 100 : 1;
        ASSERT(color.model != HOMIE_COLOR_NONE);
        ASSERT(color.values[0] >= 0 && color.values[0] <= (color.model == HOMIE_COLOR_HSV ? 360 : most));
        ASSERT(color.values[1] >= 0 && color.values[1] <= most);
        ASSERT(color.values[2] >= 0 && color.values[2] <= most);
    }
    const i64 day_ms = 86400000;
    i64       ms     = 0;
    if (datetime_str_to_ms(value, &ms))
    {
        ASSERT(ms >= -62167219200000 - day_ms && ms < 253402300800000 + day_ms);
    }
    i64 seconds = 0;
    if (duration_str_to_s(value, &seconds))
    {
        ASSERT(seconds >= 0);
    }
    str text = STR_EMPTY;
    if (homie_string_parse(value, &text))
    {
        ASSERT(str_equal(text, value) || (value.length == 1 && value.data[0] == 0 && text.length == 0));
    }

    HomieTopic t = {0};
    if (homie_topic_parse(value, &t))
    {
        u8 buffer[HOMIE_TOPIC_MAX];
        const str topic = homie_topic_build(buffer, sizeof(buffer), &t);
        ASSERT(str_equal(topic, value));
    }
    return 0;
}