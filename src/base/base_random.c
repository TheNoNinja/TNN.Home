#include "base/base_random.h"
#include "base/base_assert.h"

Random random_create(const u64 seed)
{
    const Random r = { seed != 0 ? seed : 0x9E3779B97F4A7C15ull };
    return r;
}

u64 random_u64(Random *r)
{
    // xorshift*
    // https://en.wikipedia.org/wiki/Xorshift
    u64 x = r->state;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    r->state = x;
    return x * 0x2545F4914F6CDD1Dull;
}

u64 random_below(Random *r, const u64 limit)
{
    ASSERT(limit != 0);
    return random_u64(r) % limit;
}