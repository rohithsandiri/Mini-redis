#include "server.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void print_usage(const char *prog) {
    fprintf(stderr, "Usage: %s [--port <port>]\n", prog);
    fprintf(stderr, "  --port <port>   Port to listen on (default: 6379)\n");
}

int main(int argc, char *argv[]) {
    int port = 6379;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--port") == 0 && i + 1 < argc) {
            char *endptr;
            long p = strtol(argv[++i], &endptr, 10);
            if (*endptr != '\0' || p <= 0 || p > 65535) {
                print_usage(argv[0]);
                return 1;
            }
            port = (int)p;
        } else if (strcmp(argv[i], "--help") == 0 ||
                   strcmp(argv[i], "-h") == 0) {
            print_usage(argv[0]);
            return 0;
        } else {
            print_usage(argv[0]);
            return 1;
        }
    }

    Server server;
    server_init(&server, port);
    server_start(&server);
    server_destroy(&server);

    return 0;
}
