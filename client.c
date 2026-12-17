#include "client.h"
#include "http.h"
#include "net.h"
#include "loader.h"

#include <stdlib.h>
#include <unistd.h>

static cache_t cache = { .lock = PTHREAD_MUTEX_INITIALIZER };

static void stream_entry(int fd, cache_entry_t *entry)
{
    char buffer[8192];
    size_t offset = 0;
    ssize_t count;
    while ((count = cache_read(entry, offset, buffer, sizeof(buffer))) > 0) {
        if (send_all(fd, buffer, (size_t)count) < 0)
            return;
        offset += (size_t)count;
    }
    if (count < 0 && offset == 0)
        http_send_error(fd, "502 Bad Gateway");
}

static void serve_client(int fd)
{
    http_request_t request;
    const char *error = http_read_request(fd, &request);
    if (error) {
        http_send_error(fd, error);
        return;
    }

    bool created;
    cache_entry_t *entry = cache_acquire(&cache, request.wire, &created);
    if (!entry) {
        http_send_error(fd, "503 Service Unavailable");
        return;
    }

    if (created)
        start_download(&cache, entry, &request);

    stream_entry(fd, entry);
    cache_release(&cache, entry);
}

void *handle_client(void *arg)
{
    int fd = *(int *)arg;
    free(arg);
    serve_client(fd);
    close(fd);
    return NULL;
}
