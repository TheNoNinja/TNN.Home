#ifndef BASE_RANDOM_H
#define BASE_RANDOM_H

#include "base/base_types.h"

typedef struct Random Random;
struct Random
{
    u64 state;
};

Random random_create(u64 seed);
u64 random_u64(Random *r);
u64 random_below(Random *r, u64 limit);

#endif