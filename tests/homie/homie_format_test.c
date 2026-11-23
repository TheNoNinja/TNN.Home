#include "test.h"
#include "homie/homie.h"

#include <string.h>

internal const HomieFormat homie_test_no_format = {0};

void homie_test_payload(void)
{
    TEST_EXPECT(!homie_payload_valid(HOMIE_DATATYPE_NONE, &homie_test_no_format, STR("true")));
    TEST_EXPECT(homie_payload_valid(HOMIE_DATATYPE_STRING, &homie_test_no_format, STR("hello world")));
    TEST_EXPECT(!homie_payload_valid(HOMIE_DATATYPE_ENUM, &homie_test_no_format, STR("low")));
    TEST_EXPECT(!homie_payload_valid(HOMIE_DATATYPE_COLOR, &homie_test_no_format, STR("rgb,255,0,0")));
    TEST_EXPECT(homie_payload_valid(HOMIE_DATATYPE_DATETIME, &homie_test_no_format, STR("1999-10-23T07:00:00Z")));
    TEST_EXPECT(homie_payload_valid(HOMIE_DATATYPE_DURATION, &homie_test_no_format, STR("PT12M30S")));
    TEST_EXPECT(!homie_payload_valid(HOMIE_DATATYPE_STRING, &homie_test_no_format, STR_EMPTY));
    TEST_EXPECT(!homie_payload_valid(HOMIE_DATATYPE_DURATION, &homie_test_no_format, STR_EMPTY));
}

void homie_test_payload_bool(void)
{
    TEST_EXPECT(homie_payload_valid(HOMIE_DATATYPE_BOOLEAN, &homie_test_no_format, STR("true")));
    TEST_EXPECT(homie_payload_valid(HOMIE_DATATYPE_BOOLEAN, &homie_test_no_format, STR("false")));
    const str not_booleans[] = { STR("True"), STR("FALSE"), STR("1"), STR("tru"), STR("true "), STR("maybe") };
    for (u32 i = 0; i < ARRAY_COUNT(not_booleans); i++)
    {
        TEST_EXPECT(!homie_payload_valid(HOMIE_DATATYPE_BOOLEAN, &homie_test_no_format, not_booleans[i]));
    }
}

void homie_test_payload_integer(void)
{
    const str integers[] = { STR("0"), STR("42"), STR("-5"), STR("007"), STR("-0"), STR("9223372036854775807"), STR("-9223372036854775808") };
    for (u32 i = 0; i < ARRAY_COUNT(integers); i++)
    {
        TEST_EXPECT(homie_payload_valid(HOMIE_DATATYPE_INTEGER, &homie_test_no_format, integers[i]));
    }
    const str not_integers[] = { STR("21.5"), STR("1e3"), STR("+5"), STR(" 5"), STR("-"), STR("5-"), STR("--5"), STR("9223372036854775808"), STR("-9223372036854775809") };
    for (u32 i = 0; i < ARRAY_COUNT(not_integers); i++)
    {
        TEST_EXPECT(!homie_payload_valid(HOMIE_DATATYPE_INTEGER, &homie_test_no_format, not_integers[i]));
    }
}

void homie_test_payload_float(void)
{
    const str floats[] = { STR("21.5"), STR("-0.25"), STR("21"), STR("1e3"), STR("1.5E-3"), STR("-7e-2"), STR("007.50") };
    for (u32 i = 0; i < ARRAY_COUNT(floats); i++)
    {
        TEST_EXPECT(homie_payload_valid(HOMIE_DATATYPE_FLOAT, &homie_test_no_format, floats[i]));
    }

    const str not_floats[] = { STR(".5"), STR("5."), STR("-"), STR("1e"), STR("1e-"), STR("1e+3"), STR("+1"), STR("1.2.3"), STR("1,5"), STR(" 1"), STR("1 "), STR("NaN"), STR("Infinity"), STR("0x10"), STR_EMPTY };
    for (u32 i = 0; i < ARRAY_COUNT(not_floats); i++)
    {
        TEST_EXPECT(!homie_payload_valid(HOMIE_DATATYPE_FLOAT, &homie_test_no_format, not_floats[i]));
    }
}

void homie_test_payload_json(void)
{
    const str jsons[] = { STR("{}"), STR("[]"), STR("{\"on\":true,\"level\":[1,2.5]}"), STR(" [ 1 ] ") };
    for (u32 i = 0; i < ARRAY_COUNT(jsons); i++)
    {
        TEST_EXPECT(homie_payload_valid(HOMIE_DATATYPE_JSON, &homie_test_no_format, jsons[i]));
    }

    const str not_jsons[] = { STR("true"), STR("21"), STR("\"text\""), STR("null"), STR("{"), STR("[1,]"),  STR("{} x"), STR_EMPTY };
    for (u32 i = 0; i < ARRAY_COUNT(not_jsons); i++)
    {
        TEST_EXPECT(!homie_payload_valid(HOMIE_DATATYPE_JSON, &homie_test_no_format, not_jsons[i]));
    }
}

void homie_test_format_range(void)
{
    HomieFormat f = {0};
    TEST_EXPECT(homie_format_parse(HOMIE_DATATYPE_INTEGER, STR("0:100:5"), &f));
    TEST_EXPECT(f.has_min && f.has_max && f.has_step);
    TEST_EXPECT(f.integer_min == 0 && f.integer_max == 100 && f.integer_step == 5);
    TEST_EXPECT_STR(homie_format_str(&f), STR("0:100:5"));

    TEST_EXPECT(homie_format_parse(HOMIE_DATATYPE_INTEGER, STR(":10"), &f));
    TEST_EXPECT(!f.has_min && f.has_max && f.integer_max == 10 && !f.has_step);
    TEST_EXPECT(homie_format_parse(HOMIE_DATATYPE_INTEGER, STR("-5:"), &f));
    TEST_EXPECT(f.has_min && f.integer_min == -5 && !f.has_max  && !f.has_step);
    TEST_EXPECT(homie_format_parse(HOMIE_DATATYPE_INTEGER, STR_EMPTY, &f));
    TEST_EXPECT(!f.has_min && !f.has_max  && !f.has_step);
    TEST_EXPECT_STR(homie_format_str(&f), STR_EMPTY);

    TEST_EXPECT(homie_format_parse(HOMIE_DATATYPE_FLOAT, STR("10.125:15.5:0.25"), &f));
    TEST_EXPECT(f.has_min && f.has_max && f.has_step);
    TEST_EXPECT(f.float_min == 10.125 && f.float_max == 15.5 && f.float_step == 0.25);
    TEST_EXPECT_STR(homie_format_str(&f), STR("10.125:15.5:0.25"));
}

void homie_test_format_invalid(void)
{
    HomieFormat f = {0};
    const str invalid_ranges[] = {
        STR("5"),
        STR("10:0"),
        STR("0:10:0"),
        STR("0:10:-1"),
        STR("0:1.5"),
        STR("a:b"),
        STR(" 0:10"),
        STR("0:10:2:1")
    };
    for (u32 i = 0; i < ARRAY_COUNT(invalid_ranges); i++)
    {
        TEST_EXPECT(!homie_format_parse(HOMIE_DATATYPE_INTEGER, invalid_ranges[i], &f));
    }
    TEST_EXPECT(!homie_format_parse(HOMIE_DATATYPE_FLOAT, STR("0:1e999"), &f));
    TEST_EXPECT(!homie_format_parse(HOMIE_DATATYPE_NONE, STR_EMPTY, &f));
    u8 many[HOMIE_FORMAT_MAX + 1];
    memset(many, 'a', sizeof(many));
    TEST_EXPECT(homie_format_parse(HOMIE_DATATYPE_STRING, (str){ many, HOMIE_FORMAT_MAX }, &f));
    TEST_EXPECT(!homie_format_parse(HOMIE_DATATYPE_STRING, (str){ many, sizeof(many) }, &f));
}

void homie_test_format_integer(void)
{
    HomieFormat f = {0};
    i64 n = 0;
    TEST_EXPECT(homie_format_parse(HOMIE_DATATYPE_INTEGER, STR("0:100:5"), &f));
    TEST_EXPECT(homie_integer_parse(&f, STR("7"), &n) && n == 5);
    TEST_EXPECT(homie_integer_parse(&f, STR("8"), &n) && n == 10);
    TEST_EXPECT(homie_integer_parse(&f, STR("102"), &n) && n == 100);
    TEST_EXPECT(homie_integer_parse(&f, STR("-2"), &n) && n == 0);
    TEST_EXPECT(!homie_integer_parse(&f, STR("103"), &n));
    TEST_EXPECT(!homie_integer_parse(&f, STR("-3"), &n));
    TEST_EXPECT(!homie_integer_parse(&f, STR("7.5"), &n));

    TEST_EXPECT(homie_format_parse(HOMIE_DATATYPE_INTEGER, STR("0:10:2"), &f));
    TEST_EXPECT(homie_integer_parse(&f, STR("5"), &n) && n == 6);
    TEST_EXPECT(homie_format_parse(HOMIE_DATATYPE_INTEGER, STR(":10:2"), &f));
    TEST_EXPECT(homie_integer_parse(&f, STR("5"), &n) && n == 6);

    TEST_EXPECT(homie_format_parse(HOMIE_DATATYPE_INTEGER, STR("::5"), &f));
    TEST_EXPECT(homie_integer_parse(&f, STR("7"), &n) && n == 7);

    TEST_EXPECT(homie_format_parse(HOMIE_DATATYPE_INTEGER, STR("-9223372036854775808::10"), &f));
    TEST_EXPECT(homie_integer_parse(&f, STR("9223372036854775801"), &n) && n == 9223372036854775802);
    TEST_EXPECT(!homie_integer_parse(&f, STR("9223372036854775807"), &n));
}

void homie_test_format_float(void)
{
    HomieFormat f = {0};
    f64 n = 0;
    TEST_EXPECT(homie_format_parse(HOMIE_DATATYPE_FLOAT, STR("0:1:0.5"), &f));
    TEST_EXPECT(homie_float_parse(&f, STR("0.26"), &n) && n == 0.5);
    TEST_EXPECT(homie_float_parse(&f, STR("0.24"), &n) && n == 0);
    TEST_EXPECT(homie_float_parse(&f, STR("1.2"), &n) && n == 1);
    TEST_EXPECT(!homie_float_parse(&f, STR("1.3"), &n));
    TEST_EXPECT(!homie_float_parse(&f, STR("-0.3"), &n));

    TEST_EXPECT(homie_format_parse(HOMIE_DATATYPE_FLOAT, STR("0:0.7:0.1"), &f));
    TEST_EXPECT(homie_float_parse(&f, STR("0.7"), &n) && n > 0.69 && n < 0.71);

    TEST_EXPECT(homie_format_parse(HOMIE_DATATYPE_FLOAT, STR_EMPTY, &f));
    TEST_EXPECT(homie_float_parse(&f, STR("-1.5e3"), &n) && n == -1500);
    TEST_EXPECT(!homie_float_parse(&f, STR("1e999"), &n));
    TEST_EXPECT(!homie_float_parse(&f, STR("-1e999"), &n));
    TEST_EXPECT(!homie_float_parse(&f, STR("NaN"), &n));
}

void homie_test_format_enum(void)
{
    HomieFormat f = {0};
    TEST_EXPECT(homie_format_parse(HOMIE_DATATYPE_ENUM, STR("eco,comfort"), &f));
    TEST_EXPECT(homie_format_parse(HOMIE_DATATYPE_ENUM, STR("on"), &f));
    TEST_EXPECT(homie_format_parse(HOMIE_DATATYPE_ENUM, STR(" a,a "), &f));

    const str not_enums[] = {
        STR_EMPTY,
        STR(","),
        STR("a,,b"),
        STR("a,b,"),
        STR(",a"),
        STR("a,b,a"),
    };

    for (u32 i = 0; i < ARRAY_COUNT(not_enums); i++)
    {
        TEST_EXPECT(!homie_format_parse(HOMIE_DATATYPE_ENUM, not_enums[i], &f));
    }
}

void homie_test_format_bool(void)
{
    HomieFormat f = {0};
    TEST_EXPECT(homie_format_parse(HOMIE_DATATYPE_BOOLEAN, STR_EMPTY, &f));
    TEST_EXPECT(homie_format_parse(HOMIE_DATATYPE_BOOLEAN, STR("close,open"), &f));

    const str not_bools[] = {
        STR("on"),
        STR("off,on,auto"),
        STR("on,on"),
        STR(",on"),
    };

    for (u32 i = 0; i < ARRAY_COUNT(not_bools); i++)
    {
        TEST_EXPECT(!homie_format_parse(HOMIE_DATATYPE_BOOLEAN, not_bools[i], &f));
    }
}

void homie_test_enum_find(void)
{
    HomieFormat f = {0};
    TEST_EXPECT(homie_enum_find(&f, STR("eco")) == -1);
    TEST_EXPECT(homie_format_parse(HOMIE_DATATYPE_ENUM, STR("eco,comfort,boost"), &f));
    TEST_EXPECT(homie_enum_find(&f, STR("eco")) == 0);
    TEST_EXPECT(homie_enum_find(&f, STR("boost")) == 2);

    const str not_values[] = {
        STR("Eco"),
        STR(" eco"),
        STR("ec"),
        STR("eco,comfort"),
        STR_EMPTY,
    };

    for (u32 i = 0; i < ARRAY_COUNT(not_values); i++)
    {
        TEST_EXPECT(homie_enum_find(&f, not_values[i]) == -1);
    }
}

void homie_test_payload_format(void)
{
    HomieFormat f = {0};
    TEST_EXPECT(homie_format_parse(HOMIE_DATATYPE_INTEGER, STR("0:100:5"), &f));
    TEST_EXPECT(homie_payload_valid(HOMIE_DATATYPE_INTEGER, &f, STR("7")));
    TEST_EXPECT(!homie_payload_valid(HOMIE_DATATYPE_INTEGER, &f, STR("150")));
    TEST_EXPECT(homie_format_parse(HOMIE_DATATYPE_FLOAT, STR("-1.5:1.5"), &f));
    TEST_EXPECT(homie_payload_valid(HOMIE_DATATYPE_FLOAT, &f, STR("-1.5")));
    TEST_EXPECT(!homie_payload_valid(HOMIE_DATATYPE_FLOAT, &f, STR("2")));
    TEST_EXPECT(homie_format_parse(HOMIE_DATATYPE_ENUM, STR("eco,comfort"), &f));
    TEST_EXPECT(homie_payload_valid(HOMIE_DATATYPE_ENUM, &f, STR("comfort")));
    TEST_EXPECT(!homie_payload_valid(HOMIE_DATATYPE_ENUM, &f, STR("ECO")));
    TEST_EXPECT(homie_format_parse(HOMIE_DATATYPE_BOOLEAN, STR("open,close"), &f));
    TEST_EXPECT(homie_payload_valid(HOMIE_DATATYPE_BOOLEAN, &f, STR("true")));
    TEST_EXPECT(!homie_payload_valid(HOMIE_DATATYPE_BOOLEAN, &f, STR("open")));
    TEST_EXPECT(!homie_payload_valid(HOMIE_DATATYPE_FLOAT, &homie_test_no_format, STR("1e999")));
    TEST_EXPECT(homie_format_parse(HOMIE_DATATYPE_COLOR, STR("rgb,hsv"), &f));
    TEST_EXPECT(homie_payload_valid(HOMIE_DATATYPE_COLOR, &f, STR("hsv,300,50,75")));
    TEST_EXPECT(!homie_payload_valid(HOMIE_DATATYPE_COLOR, &f, STR("rgb,256,0,0")));
    TEST_EXPECT(!homie_payload_valid(HOMIE_DATATYPE_DATETIME, &homie_test_no_format, STR("2026-02-30T00:00:00Z")));
    TEST_EXPECT(homie_payload_valid(HOMIE_DATATYPE_DURATION, &homie_test_no_format, STR("PT5M")));
    TEST_EXPECT(homie_payload_valid(HOMIE_DATATYPE_STRING, &homie_test_no_format, STR("\0")));
}

void homie_test_format_color(void)
{
    HomieFormat f = {0};
    TEST_EXPECT(homie_format_parse(HOMIE_DATATYPE_COLOR, STR("rgb"), &f));
    TEST_EXPECT(homie_format_parse(HOMIE_DATATYPE_COLOR, STR("hsv,xyz,rgb"), &f));
    TEST_EXPECT_STR(homie_format_str(&f), STR("hsv,xyz,rgb"));

    const str not_colors[] = {
        STR_EMPTY,
        STR("rgb,"),
        STR("rgb,rgb"),
        STR("rgb,cmyk"),
        STR("RGB"),
        STR("rgb, hsv"),
    };
    for (u32 i = 0; i < ARRAY_COUNT(not_colors); i++)
    {
        TEST_EXPECT(!homie_format_parse(HOMIE_DATATYPE_COLOR, not_colors[i], &f));
    }
}

void homie_test_color_parse(void)
{
    HomieFormat f = {0};
    HomieColor c = {0};
    TEST_EXPECT(homie_format_parse(HOMIE_DATATYPE_COLOR, STR("rgb,hsv"), &f));
    TEST_EXPECT(homie_color_parse(&f, STR("rgb,255,0,127.5"), &c));
    TEST_EXPECT(c.model == HOMIE_COLOR_RGB && c.values[0] == 255 && c.values[1] == 0 && c.values[2] == 127.5);
    TEST_EXPECT(homie_color_parse(&f, STR("hsv,300,50,75"), &c));
    TEST_EXPECT(c.model == HOMIE_COLOR_HSV && c.values[0] == 300 && c.values[1] == 50 && c.values[2] == 75);

    const str not_colors[] = {
        STR("rgb,256,0,0"),
        STR("rgb,-1,0,0"),
        STR("hsv,361,0,0"),
        STR("hsv,0,101,0"),
        STR("rgb,255,0"),
        STR("rgb,255,0,0,0"),
        STR("rgb,255,0,0,"),
        STR("rgb, 255,0,0"),
        STR("rgb,,0,0"),
        STR("xyz,0.25,0.34"), // This one is valid but not with the rgb or hsv format. XYZ is tested below
        STR("cmyk,256,0,0"),
        STR("rgb"),
        STR_EMPTY,
    };

    for (u32 i = 0; i < ARRAY_COUNT(not_colors); i++)
    {
        TEST_EXPECT(!homie_color_parse(&f, not_colors[i], &c));
    }

    TEST_EXPECT(homie_format_parse(HOMIE_DATATYPE_COLOR, STR("xyz"), &f));
    TEST_EXPECT(homie_color_parse(&f, STR("xyz,0.25,0.34"), &c));
    TEST_EXPECT(c.model == HOMIE_COLOR_XYZ && c.values[2] >0.409 && c.values[2] < 0.411);
    TEST_EXPECT(!homie_color_parse(&f, STR("xyz,0.7,0.4"), &c));
    TEST_EXPECT(!homie_color_parse(&f, STR("xyz,0.25,0.34,0.41"), &c));
}

void homie_test_string_parse(void)
{
    str text = STR("x");
    TEST_EXPECT(homie_string_parse(STR("hello"), &text));
    TEST_EXPECT_STR(text, STR("hello"));
    TEST_EXPECT(homie_string_parse(STR("\0"), &text));
    TEST_EXPECT_STR(text, STR_EMPTY);
    TEST_EXPECT(homie_string_parse(STR("a\0b"), &text) && text.length == 3);
    TEST_EXPECT(!homie_string_parse(STR_EMPTY, &text));
}

void homie_test_color_write(void)
{
    HomieFormat f = {0};
    TEST_EXPECT(homie_format_parse(HOMIE_DATATYPE_COLOR, STR("rgb,hsv,xyz"), &f));
    const HomieColor colors[] = {
        { HOMIE_COLOR_RGB, { 255,  128, 0    } },
        { HOMIE_COLOR_RGB, { 12.5, 0,   0.25 } },
        { HOMIE_COLOR_HSV, { 300,  50,  75   } },
        { HOMIE_COLOR_XYZ, { 0.25, 0.5, 0.25 } },
    };
    const str texts[] = {
        STR("rgb,255,128,0"),
        STR("rgb,12.5,0,0.25"),
        STR("hsv,300,50,75"),
        STR("xyz,0.25,0.5"),
    };

    for (u32 i = 0; i < ARRAY_COUNT(colors); i++)
    {
        u8 buffer[64];
        Writer w = writer_create(buffer, sizeof(buffer));
        homie_color_write(&w, &colors[i]);
        TEST_EXPECT_STR(writer_to_str(&w), texts[i]);
        HomieColor back = {0};
        TEST_EXPECT(homie_color_parse(&f, writer_to_str(&w), &back) && back.model == colors[i].model);
        TEST_EXPECT(back.values[0] == colors[i].values[0] && back.values[1] == colors[i].values[1] && back.values[2] == colors[i].values[2]);
    }

    u8 buffer[64];
    Writer w = writer_create(buffer, sizeof(buffer));
    const HomieColor third = { HOMIE_COLOR_HSV, { 1.0 / 3.0, 0, 100 } };
    homie_color_write(&w, &third);
    TEST_EXPECT_STR(writer_to_str(&w), STR("hsv,0.33333333333333,0,100"));
    w = writer_create(buffer, sizeof(buffer));
    const HomieColor none = {0};
    homie_color_write(&w, &none);
    TEST_EXPECT(w.length == 0);
}