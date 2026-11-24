#include "base/base_types.h"

b32 float_equals(const f64 a, const f64 b)
{
    const f64 difference = a < b ? b - a : a - b;
    return difference < 0.00000000000001;
}