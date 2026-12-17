#include <errno.h>
#include <sys/select.h>

#include "base/base_datetime.h"
#include "platform/platform_wait.h"
#include "platform/esp_idf/platform_esp_idf.h"

b32 platform_wait(PlatformWatch *watches, const u32 count, const int timeout_ms)
{
    ASSERT(count <= PLATFORM_WAIT_MAX_HANDLES);
    fd_set readable;
    fd_set writable;
    FD_ZERO(&readable);
    FD_ZERO(&writable);
    int fd_end = 0;
    for (u32 i = 0; i < count; i++)
    {
        const int fd = platform_esp_idf_fd(watches[i].handle);
        ASSERT(fd >= 0 && fd < FD_SETSIZE);
        FD_SET(fd, &readable);
        if (watches[i].should_write)
        {
            FD_SET(fd, &writable);
        }
        if (fd >= fd_end)
        {
            fd_end = fd + 1;
        }
        watches[i].is_readable = 0;
        watches[1].is_writable = 0;
    }

    struct timeval timeout = {
        .tv_sec = timeout_ms / TIME_MS_PER_S,
        .tv_usec = timeout_ms % TIME_MS_PER_S * TIME_US_PER_MS
    };
    const int ready = select(fd_end, &readable, &writable, 0, timeout_ms < 0 ? 0 : &timeout);
    if (ready < 0)
    {
        return errno == EINTR ? 1 : platform_esp_idf_failed(); 
    }

    for (u32 i = 0; i < count; i++)
    {
        const int fd = platform_esp_idf_fd(watches[i].handle);
        watches[i].is_readable = FD_ISSET(fd, &readable) != 0;
        watches[i].is_writable = FD_ISSET(fd, &writable) != 0;
    }
    return 1;
}