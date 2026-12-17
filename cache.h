#ifndef PROXY_CACHE_H
#define PROXY_CACHE_H

#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <sys/types.h>

#define CACHE_BUCKETS 256

typedef struct cache_entry cache_entry_t;

typedef struct {
    pthread_mutex_t lock;
    cache_entry_t *buckets[CACHE_BUCKETS];
} cache_t;

cache_entry_t *cache_acquire(cache_t *cache, const char *request, bool *created);
void cache_release(cache_t *cache, cache_entry_t *entry);

const char *cache_request(const cache_entry_t *entry);
int cache_append(cache_entry_t *entry, const void *data, size_t size);
void cache_finish(cache_entry_t *entry, bool success);
ssize_t cache_read(cache_entry_t *entry, size_t offset, void *data, size_t size);

#endif
