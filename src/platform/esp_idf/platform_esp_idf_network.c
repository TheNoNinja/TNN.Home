#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "platform/platform_network.h"
#include "platform/platform_wait.h"
#include "platform/esp_idf/platform_esp_idf.h"

#define PLATFORM_LISTEN_BACKLOG 16
#define PLATFORM_SOCKET_PAIR_PORT 18870

int platform_esp_idf_fd(const PlatformHandle h)
{
    return (int)h.value - 1;
}

PlatformHandle platform_esp_idf_handle(const int fd)
{
    return (PlatformHandle) { (u64)fd + 1 };
}

internal int platform_last_error;

b32 platform_esp_idf_failed(void)
{
    platform_last_error = errno;
    return 0;
}

const char *platform_error(void)
{
    return platform_last_error != 0 ? strerror(platform_last_error) : 0;
}

internal void platform_unblock(const int fd)
{
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK);
}

internal void platform_no_delay(const int fd)
{
    const int one = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
}

internal b32 platform_address(const char *ip, const u16 port, struct sockaddr_in *address)
{
    memset(address, 0, sizeof(*address));
    address->sin_family = AF_INET;
    address->sin_port = htons(port);
    if (inet_pton(AF_INET, ip, &address->sin_addr) != 1)
    {
        errno = EINVAL;
        return 0;
    }
    return 1;
}

b32 platform_tcp_connect(const char *ip, const u16 port, PlatformHandle *h)
{
    *h = (PlatformHandle){0};
    struct sockaddr_in broker;
    if (!platform_address(ip, port, &broker))
    {
        return platform_esp_idf_failed();
    }
    const int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0)
    {
        return platform_esp_idf_failed();
    }
    platform_no_delay(fd);
    platform_unblock(fd);
    if (connect(fd, (struct sockaddr *)&broker, sizeof(broker)) < 0 && errno != EINPROGRESS)
    {
        platform_esp_idf_failed();
        close(fd);
        return 0;
    }
    *h = platform_esp_idf_handle(fd);
    return 1;
}

b32 platform_tcp_connected(const PlatformHandle h)
{
    int error = 0;
    socklen_t length = sizeof(error);
    if (getsockopt(platform_esp_idf_fd(h), SOL_SOCKET, SO_ERROR, &error, &length) < 0)
    {
        return platform_esp_idf_failed();
    }
    if (error != 0)
    {
        errno = error;
        return platform_esp_idf_failed();
    }
    return 1;
}

b32 platform_tcp_listen(const char *ip, const u16 port, PlatformHandle *h)
{
    *h = (PlatformHandle){0};
    struct sockaddr_in address;
    if (!platform_address(ip, port, &address))
    {
        return platform_esp_idf_failed();
    }
    const int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0)
    {
        return platform_esp_idf_failed();
    }

    const int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    if (bind(fd, (struct sockaddr *)&address, sizeof(address)) < 0 || listen(fd, PLATFORM_LISTEN_BACKLOG) < 0)
    {
        platform_esp_idf_failed();
        close(fd);
        return 0;
    }
    platform_unblock(fd);
    *h = platform_esp_idf_handle(fd);
    return 1;
}

b32 platform_tcp_accept(const PlatformHandle listener, PlatformHandle *h)
{
    *h = (PlatformHandle){0};
    const int fd = accept(platform_esp_idf_fd(listener), 0, 0);
    if (fd < 0)
    {
        if (errno == EAGAIN || errno == EINTR)
        {
            platform_last_error = 0;
            return 0;
        }
        return platform_esp_idf_failed();
    }
    platform_unblock(fd);
    platform_no_delay(fd);
    *h = platform_esp_idf_handle(fd);
    return 1;
}

i64 platform_send(const PlatformHandle h, const str bytes)
{
    const ssize_t sent= send(platform_esp_idf_fd(h), bytes.data, bytes.length, MSG_NOSIGNAL);
    if (sent >= 0)
    {
        return (i64)sent;
    }
    if (errno == EAGAIN || errno == EINTR)
    {
        return 0;
    }
    platform_esp_idf_failed();
    return PLATFORM_FAILED;
}

i64 platform_receive(const PlatformHandle h, const str space)
{
    const ssize_t received = read(platform_esp_idf_fd(h), space.data, space.length);
    if (received >= 0)
    {
        return (i64)received;
    }
    if (errno == EAGAIN || errno == EINTR)
    {
        return PLATFORM_NOTHING;
    }
    platform_esp_idf_failed();
    return PLATFORM_FAILED;
}

void platform_close(PlatformHandle *h)
{
    if (h->value != 0)
    {
        close(platform_esp_idf_fd(*h));
    }
    *h = (PlatformHandle){0};
}

b32 platform_socket_pair(PlatformHandle pair[2])
{
    pair[0] = (PlatformHandle){0};
    pair[1] = (PlatformHandle){0};
    PlatformHandle listener = {0};
    b32 ok = platform_tcp_listen("127.0.0.1", PLATFORM_SOCKET_PAIR_PORT, &listener) && platform_tcp_connect("127.0.0.1", PLATFORM_SOCKET_PAIR_PORT, &pair[0]);
    PlatformWatch watch = { .handle = listener };
    ok = ok && platform_wait(&watch, 1, 1000) && platform_tcp_accept(listener, &pair[1]);
    watch = (PlatformWatch){ .handle = pair[0], .should_write = 1 };
    ok = ok && platform_wait(&watch, 1, 1000) && platform_tcp_connected(pair[0]);
    platform_close(&listener);
    if (!ok)
    {
        platform_close(&pair[0]);
        platform_close(&pair[1]);
    }
    return ok;
}