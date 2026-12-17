#ifndef PROXY_LOADER_H
#define PROXY_LOADER_H

#include "cache.h"
#include "http.h"

void start_download(cache_t *cache, cache_entry_t *entry, const http_request_t *request);

#endif
