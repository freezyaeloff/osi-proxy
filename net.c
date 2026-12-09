#include "net.h"

#include <errno.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

int parse_port(const char *text, unsigned short *port)
{
    if (*text == '\0' || text[strspn(text, "0123456789")] != '\0')
        return -1;

    unsigned long number = strtoul(text, NULL, 10);
    if (number == 0 || number > 65535)
        return -1;

    *port = (unsigned short)number;
    return 0;
}

int open_listener(unsigned short port)
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0)
        return -1;

    int reuse = 1;
    struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_addr.s_addr = htonl(INADDR_ANY),
        .sin_port = htons(port),
    };

    if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0 ||
        bind(fd, (struct sockaddr *)&address, sizeof(address)) < 0 ||
        listen(fd, 64) < 0) {
        int error = errno;
        close(fd);
        errno = error;
        return -1;
    }

    return fd;
}

int start_thread(void *(*routine)(void *), void *arg)
{
    pthread_t thread;
    int error = pthread_create(&thread, NULL, routine, arg);
    if (error == 0)
        pthread_detach(thread);

    return error;
}

int send_all(int fd, const char *data, size_t size)
{
    while (size > 0) {
        ssize_t sent = send(fd, data, size, 0);
        if (sent < 0 && errno == EINTR)
            continue;

        if (sent <= 0)
            return -1;

        data += sent;
        size -= (size_t)sent;
    }
    return 0;
}

ssize_t recv_retry(int fd, void *data, size_t size)
{
    while (1) {
        ssize_t count = recv(fd, data, size, 0);
        if (count < 0 && errno == EINTR)
            continue;
        return count;
    }
}
