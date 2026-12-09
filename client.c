#include "client.h"
#include "http.h"
#include "net.h"
#include "origin.h"

#include <stdlib.h>
#include <unistd.h>

static void serve_client(int fd)
{
    http_request_t request;
    const char *error = http_read_request(fd, &request);
    if (error) {
        http_send_error(fd, error);
        return;
    }

    int origin = origin_open(request.host, request.port, request.wire);
    if (origin < 0) {
        http_send_error(fd, "502 Bad Gateway");
        return;
    }

    char buffer[8192];
    ssize_t count;
    while ((count = recv_retry(origin, buffer, sizeof(buffer))) > 0) {
        if (send_all(fd, buffer, (size_t)count) < 0)
            break;
    }
    close(origin);
}

void *handle_client(void *arg)
{
    int fd = *(int *)arg;
    free(arg);
    serve_client(fd);
    close(fd);
    return NULL;
}
