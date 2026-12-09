#include "http.h"
#include "net.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

void http_send_error(int fd, const char *status)
{
    char response[128];
    int size = snprintf(response, sizeof(response),
                        "HTTP/1.0 %s\r\nContent-Length: 0\r\nConnection: close\r\n\r\n", status);
    if (size > 0 && (size_t)size < sizeof(response))
        send_all(fd, response, (size_t)size);
}

static int read_headers(int fd, char *buffer, size_t capacity)
{
    size_t used = 0;
    while (used < capacity - 1) {
        ssize_t count = recv_retry(fd, buffer + used, capacity - 1 - used);
        if (count <= 0)
            return -1;

        used += (size_t)count;
        buffer[used] = '\0';
        if (strstr(buffer, "\r\n\r\n"))
            return 0;
    }
    return -1;
}

static int parse_authority(const char *authority, http_request_t *target_request)
{
    if (strpbrk(authority, " \t\r\n/@?#"))
        return -1;

    const char *host = authority;
    const char *end;
    const char *port;
    if (*host == '[') {
        end = strchr(++host, ']');
        if (!end)
            return -1;

        port = end + 1;
    } else {
        end = host + strcspn(host, ":");
        port = end;
    }

    size_t size = (size_t)(end - host);
    if (size == 0 || size >= sizeof(target_request->host))
        return -1;
    memcpy(target_request->host, host, size);
    target_request->host[size] = '\0';

    target_request->port = 80;
    if (*port != '\0' && (*port != ':' || parse_port(port + 1, &target_request->port) < 0))
        return -1;

    return 0;
}

static char *find_host(char *line)
{
    while (strncmp(line, "\r\n", 2) != 0) {
        char *end = strstr(line, "\r\n");
        if (!end)
            break;

        if (end - line >= 5 && strncasecmp(line, "Host:", 5) == 0) {
            char *host = line + 5;
            host += strspn(host, " \t");
            while (end > host && (end[-1] == ' ' || end[-1] == '\t'))
                --end;

            *end = '\0';
            return host;
        }
        line = end + 2;
    }
    return NULL;
}

static const char *parse_request(char *headers, char *request, size_t capacity, http_request_t *target_request)
{
    const char *bad_request = "400 Bad Request";
    char *line_end = strstr(headers, "\r\n");
    *line_end = '\0';

    char *target = strchr(headers, ' ');
    if (!target)
        return bad_request;

    *target++ = '\0';
    char *version = strchr(target, ' ');
    if (!version)
        return bad_request;

    *version++ = '\0';

    const char *method = headers;
    if (strcmp(method, "GET") != 0 && strcmp(method, "HEAD") != 0)
        return "501 Not Implemented";

    if (strcmp(version, "HTTP/1.0") != 0 && strcmp(version, "HTTP/1.1") != 0)
        return bad_request;

    if (strpbrk(target, "\r\n\t#"))
        return bad_request;

    char absolute_host[HTTP_AUTHORITY_SIZE];
    const char *authority;
    const char *path = target;
    if (strncasecmp(target, "http://", 7) == 0) {
        const char *start = target + 7;
        size_t size = strcspn(start, "/?");
        if (size == 0 || size >= sizeof(absolute_host))
            return bad_request;

        memcpy(absolute_host, start, size);
        absolute_host[size] = '\0';
        authority = absolute_host;
        path = start + size;
    } else if (*target == '/') {
        authority = find_host(line_end + 2);
    } else {
        return bad_request;
    }

    if (!authority || parse_authority(authority, target_request) < 0)
        return bad_request;

    int size = snprintf(request, capacity,
                        "%s %s%s HTTP/1.0\r\nHost: %s\r\nConnection: close\r\n\r\n",
                        method, *path == '/' ? "" : "/", path, authority);
    return size > 0 && (size_t)size < capacity ? NULL : bad_request;
}

const char *http_read_request(int fd, http_request_t *request)
{
    char headers[HTTP_HEADER_SIZE];
    if (read_headers(fd, headers, sizeof(headers)) < 0)
        return "400 Bad Request";
        
    return parse_request(headers, request->wire, sizeof(request->wire), request);
}
