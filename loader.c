#include "loader.h"
#include "net.h"
#include "origin.h"

#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct {
    cache_t *cache;
    cache_entry_t *entry;
    char host[HTTP_HOST_SIZE];
    unsigned short port;
} download_t;

static bool download_response(int fd, cache_entry_t *entry)
{
    bool received = false;
    char buffer[8192];
    for (;;) {
        ssize_t count = recv_retry(fd, buffer, sizeof(buffer));
        if (count <= 0)
            return count == 0 && received;
        if (cache_append(entry, buffer, (size_t)count) < 0)
            return false;
        received = true;
    }
}

static void *load_entry(void *arg)
{
    download_t *job = arg;
    cache_t *cache = job->cache;
    cache_entry_t *entry = job->entry;
    int fd = origin_open(job->host, job->port, cache_request(entry));
    free(job);

    bool success = false;
    if (fd >= 0) {
        success = download_response(fd, entry);
        close(fd);
    }

    cache_finish(entry, success);
    cache_release(cache, entry);
    return NULL;
}

void start_download(cache_t *cache, cache_entry_t *entry, const http_request_t *request)
{
    download_t *job = malloc(sizeof(*job));
    if (job) {
        job->cache = cache;
        job->entry = entry;
        job->port = request->port;
        strcpy(job->host, request->host);
        if (start_thread(load_entry, job) == 0)
            return;
        free(job);
    }

    cache_finish(entry, false);
    cache_release(cache, entry);
}
