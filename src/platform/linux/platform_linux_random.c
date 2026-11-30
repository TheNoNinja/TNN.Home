#define _POSIX_C_SOURCE 200809L
#include "platform/platform_random.h"
#include "platform/platform_time.h"
#include "platform/linux/platform_linux.h"

#include <sys/random.h>

u64 platform_random_seed(void)
{
    u64 seed = 0;
    if (getentropy(&seed, sizeof(seed)) != 0)
    {
        platform_linux_failed();
        LOG_WARN("getentropy: %s; the seed comes from the clock", platform_error());
        seed = platform_time_raw_ns();
    }
    return seed;
}