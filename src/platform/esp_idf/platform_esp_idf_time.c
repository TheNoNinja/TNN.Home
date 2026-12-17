#include "platform/platform_time.h"
#include "base/base_datetime.h"

#include <time.h>

u64 platform_time_mono_ns(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (u64)now.tv_sec * TIME_NS_PER_S + (u64)now.tv_nsec;
}

u64 platform_time_raw_ns(void)
{
    return platform_time_mono_ns();
}

