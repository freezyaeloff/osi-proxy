#include "origin.h"
#include "net.h"

#include <netdb.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static int connect_origin(const char *host, unsigned short port)
{
    char service[6];
    snprintf(service, sizeof(service), "%u", (unsigned int)port);
    struct addrinfo hints = { .ai_family = AF_UNSPEC, .ai_socktype = SOCK_STREAM };
    struct addrinfo *addresses;
    if (getaddrinfo(host, service, &hints, &addresses) != 0)
        return -1;

    int fd = -1;
    for (struct addrinfo *addr = addresses; addr; addr = addr->ai_next) {
        fd = socket(addr->ai_family, addr->ai_socktype, addr->ai_protocol);
        if (fd < 0)
            continue;

        if (connect(fd, addr->ai_addr, addr->ai_addrlen) == 0)
            break;

        close(fd);
        fd = -1;
    }
    freeaddrinfo(addresses);
    return fd;
}

int origin_open(const char *host, unsigned short port, const char *request)
{
    int fd = connect_origin(host, port);
    if (fd >= 0 && send_all(fd, request, strlen(request)) < 0) {
        close(fd);
        return -1;
    }
    
    return fd;
}
