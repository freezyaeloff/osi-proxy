#ifndef PROXY_HTTP_H
#define PROXY_HTTP_H

enum {
    HTTP_HEADER_SIZE = 8192,
    HTTP_HOST_SIZE = 256,
    HTTP_AUTHORITY_SIZE = HTTP_HOST_SIZE + 8
};

typedef struct {
    char host[HTTP_HOST_SIZE];
    unsigned short port;
    char wire[HTTP_HEADER_SIZE + HTTP_AUTHORITY_SIZE + 64];
} http_request_t;

const char *http_read_request(int fd, http_request_t *request);
void http_send_error(int fd, const char *status);

#endif
