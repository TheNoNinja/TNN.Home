#ifndef HOMIE_FORMAT_H
#define HOMIE_FORMAT_H

#include "base/base.h"
#include "homie/homie_payload.h"

#define HOMIE_FORMAT_MAX 128

typedef struct HomieFormat HomieFormat;
struct HomieFormat
{
    b32 has_min;
    b32 has_max;
    b32 has_step;
    i64 integer_min;
    i64 integer_max;
    i64 integer_step;
    f64 float_min;
    f64 float_max;
    f64 float_step;
    u8 text[HOMIE_FORMAT_MAX];
    u8 text_length;
};

enum HomieColorModel 
{
    HOMIE_COLOR_NONE,
    HOMIE_COLOR_RGB,
    HOMIE_COLOR_HSV,
    HOMIE_COLOR_XYZ
};
typedef enum HomieColorModel HomieColorModel;

typedef struct HomieColor HomieColor;
struct HomieColor 
{
    HomieColorModel model;
    f64 values[3];
};

b32 homie_format_parse(HomieDatatype datatype, str text, HomieFormat *out);
str homie_format_str(const HomieFormat *f);
b32 homie_integer_parse(const HomieFormat *f, str value, i64 *out);
b32 homie_float_parse(const HomieFormat *f, str value, f64 *out);
i32 homie_enum_find(const HomieFormat *f, str value);
b32 homie_color_parse(const HomieFormat *f, str value, HomieColor *out);
void homie_color_write(Writer *w, const HomieColor *color);
b32 homie_string_parse(str value, str *text);
b32 homie_payload_valid(HomieDatatype datatype, const HomieFormat *f, str value);

#endif