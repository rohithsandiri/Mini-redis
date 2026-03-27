#ifndef CLIENT_HANDLER_H
#define CLIENT_HANDLER_H

#include "database.h"

#define MAX_CMD_SIZE 4096

/* Blocking function — runs in its own thread. Closes client_fd on return. */
void handle_client(int client_fd, Database *db);

#endif /* CLIENT_HANDLER_H */
