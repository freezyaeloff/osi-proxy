#ifndef PROXY_NET_H
#define PROXY_NET_H

#include <stddef.h>
#include <sys/types.h>

int parse_port(const char *text, unsigned short *port);
int open_listener(unsigned short port);
int start_thread(void *(*routine)(void *), void *arg);
int send_all(int fd, const char *data, size_t size);
ssize_t recv_retry(int fd, void *data, size_t size);

#endif
