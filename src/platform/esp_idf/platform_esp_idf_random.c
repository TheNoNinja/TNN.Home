#include "platform/platform_random.h"
#include "platform/platform_time.h"
#include "platform/esp_idf/platform_esp_idf.h"

#include <unistd.h>

u64 platform_random_seed(void)
{
    u64 seed = 0;
    if (getentropy(&seed, sizeof(seed)) != 0)
    {
        platform_esp_idf_failed();
        LOG_WARN("getentopy returned %s", platform_error());
        seed = platform_time_raw_ns();
    }
    return seed;
}
