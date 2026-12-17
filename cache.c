#include "cache.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum cache_state { LOADING, READY, FAILED };

struct cache_entry {
    char *request;
    char *data;
    size_t size;
    size_t capacity;
    enum cache_state state;
    pthread_mutex_t lock;
    pthread_cond_t changed;

    size_t users;
    cache_entry_t *next;
};

static size_t bucket_for(const char *request)
{
    unsigned long hash = 5381;
    for (const unsigned char *p = (const unsigned char *)request; *p; ++p)
        hash = hash * 33 + *p;
    return hash % CACHE_BUCKETS;
}

static cache_entry_t *entry_create(const char *request)
{
    cache_entry_t *entry = calloc(1, sizeof(*entry));
    if (!entry)
        return NULL;

    entry->request = strdup(request);
    if (!entry->request)
        goto free_entry;
    if (pthread_mutex_init(&entry->lock, NULL) != 0)
        goto free_request;
    if (pthread_cond_init(&entry->changed, NULL) != 0)
        goto destroy_mutex;

    entry->users = 2;
    return entry;

destroy_mutex:
    pthread_mutex_destroy(&entry->lock);
free_request:
    free(entry->request);
free_entry:
    free(entry);
    return NULL;
}

cache_entry_t *cache_acquire(cache_t *cache, const char *request, bool *created)
{
    size_t bucket = bucket_for(request);
    pthread_mutex_lock(&cache->lock);

    for (cache_entry_t *entry = cache->buckets[bucket]; entry; entry = entry->next) {
        if (strcmp(entry->request, request) != 0)
            continue;

        pthread_mutex_lock(&entry->lock);
        bool usable = entry->state != FAILED;
        pthread_mutex_unlock(&entry->lock);
        if (usable) {
            ++entry->users;
            *created = false;
            pthread_mutex_unlock(&cache->lock);
            return entry;
        }
    }

    cache_entry_t *entry = entry_create(request);
    if (entry) {
        entry->next = cache->buckets[bucket];
        cache->buckets[bucket] = entry;
        *created = true;
    }
    pthread_mutex_unlock(&cache->lock);
    return entry;
}

void cache_release(cache_t *cache, cache_entry_t *entry)
{
    pthread_mutex_lock(&cache->lock);
    if (--entry->users != 0 || entry->state == READY) {
        pthread_mutex_unlock(&cache->lock);
        return;
    }

    cache_entry_t **link = &cache->buckets[bucket_for(entry->request)];
    while (*link != entry)
        link = &(*link)->next;
    *link = entry->next;
    pthread_mutex_unlock(&cache->lock);

    pthread_cond_destroy(&entry->changed);
    pthread_mutex_destroy(&entry->lock);
    free(entry->request);
    free(entry->data);
    free(entry);
}

const char *cache_request(const cache_entry_t *entry)
{
    return entry->request;
}

int cache_append(cache_entry_t *entry, const void *data, size_t size)
{
    pthread_mutex_lock(&entry->lock);
    if (size > SIZE_MAX - entry->size) {
        pthread_mutex_unlock(&entry->lock);
        return -1;
    }

    size_t needed = entry->size + size;
    if (needed > entry->capacity) {
        size_t capacity = entry->capacity > SIZE_MAX / 2
            ? needed : entry->capacity * 2;
        if (capacity < needed)
            capacity = needed;
        char *buffer = realloc(entry->data, capacity);
        if (!buffer) {
            pthread_mutex_unlock(&entry->lock);
            return -1;
        }
        entry->data = buffer;
        entry->capacity = capacity;
    }

    memcpy(entry->data + entry->size, data, size);
    entry->size = needed;
    pthread_cond_broadcast(&entry->changed);
    pthread_mutex_unlock(&entry->lock);
    return 0;
}

void cache_finish(cache_entry_t *entry, bool success)
{
    pthread_mutex_lock(&entry->lock);
    entry->state = success ? READY : FAILED;
    pthread_cond_broadcast(&entry->changed);
    pthread_mutex_unlock(&entry->lock);
}

ssize_t cache_read(cache_entry_t *entry, size_t offset, void *data, size_t size)
{
    pthread_mutex_lock(&entry->lock);
    while (entry->state == LOADING)
    {
        if (offset < entry->size)
            break;
        pthread_cond_wait(&entry->changed, &entry->lock);
    }

    if (entry->state == FAILED || offset == entry->size) {
        ssize_t result = entry->state == READY ? 0 : -1;
        pthread_mutex_unlock(&entry->lock);
        return result;
    }

    size_t available = entry->size - offset;
    if (size > available)
        size = available;
    memcpy(data, entry->data + offset, size);
    pthread_mutex_unlock(&entry->lock);
    return (ssize_t)size;
}
