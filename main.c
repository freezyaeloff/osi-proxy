#include "client.h"
#include "net.h"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    unsigned short port = 80;
    if (argc > 2 || (argc == 2 && parse_port(argv[1], &port) < 0)) {
        fprintf(stderr, "Usage: %s [port]\n", argv[0]);
        return EXIT_FAILURE;
    }

    signal(SIGPIPE, SIG_IGN);
    int listener = open_listener(port);
    if (listener < 0) {
        perror("listen socket");
        return EXIT_FAILURE;
    }

    fprintf(stderr, "Listening on port %u\n", (unsigned int)port);

    for (;;) {
        int client = accept(listener, NULL, NULL);
        if (client < 0 && errno == EINTR)
            continue;

        if (client < 0) {
            perror("accept");
            break;
        }

        int *arg = malloc(sizeof(*arg));
        if (arg) {
            *arg = client;
            if (start_thread(handle_client, arg) == 0)
                continue;
        }
        
        free(arg);
        close(client);
    }
    close(listener);
    return EXIT_FAILURE;
}
