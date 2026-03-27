#ifndef SERVER_H
#define SERVER_H

#include "database.h"
#include <signal.h>

typedef struct {
    int              port;
    int              server_fd;
    volatile sig_atomic_t running;
    Database         db;
} Server;

void server_init(Server *srv, int port);
void server_start(Server *srv);     /* blocking accept loop */
void server_stop(Server *srv);      /* signal-safe shutdown */
void server_destroy(Server *srv);

#endif /* SERVER_H */
