#include "server.h"
#include "client_handler.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

/* ──────────────────────────────────────────────────────────
 *  Global pointer for signal handler
 * ────────────────────────────────────────────────────────── */
static Server *g_server = NULL;

static void signal_handler(int sig) {
    (void)sig;
    if (g_server) server_stop(g_server);
}

/* ──────────────────────────────────────────────────────────
 *  Thread argument passed to each client thread
 * ────────────────────────────────────────────────────────── */
typedef struct {
    int       client_fd;
    Database *db;
} ClientArg;

static void *client_thread_func(void *arg) {
    ClientArg *ca = (ClientArg *)arg;
    handle_client(ca->client_fd, ca->db);
    free(ca);
    return NULL;
}

/* ──────────────────────────────────────────────────────────
 *  Socket setup
 * ────────────────────────────────────────────────────────── */
static void setup_socket(Server *srv) {
    srv->server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (srv->server_fd < 0) {
        perror("socket");
        exit(EXIT_FAILURE);
    }

    /* Allow address reuse (fast restart) */
    int opt = 1;
    setsockopt(srv->server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port        = htons(srv->port);

    if (bind(srv->server_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind");
        close(srv->server_fd);
        exit(EXIT_FAILURE);
    }

    if (listen(srv->server_fd, SOMAXCONN) < 0) {
        perror("listen");
        close(srv->server_fd);
        exit(EXIT_FAILURE);
    }
}

/* ──────────────────────────────────────────────────────────
 *  Public API
 * ────────────────────────────────────────────────────────── */
void server_init(Server *srv, int port) {
    srv->port      = port;
    srv->server_fd = -1;
    srv->running   = 0;
    db_init(&srv->db, 10000);
}

void server_start(Server *srv) {
    setup_socket(srv);
    srv->running = 1;

    /* Register signal handlers for graceful shutdown */
    g_server = srv;
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    /* Try to load persisted data */
    if (db_load(&srv->db, "dump.rdb")) {
        printf("[INFO] Loaded data from dump.rdb\n");
    }

    printf("╔══════════════════════════════════════════╗\n");
    printf("║        Mini Redis Server v1.0            ║\n");
    printf("║  Listening on port %-5d               ║\n", srv->port);
    printf("║  Press Ctrl+C to stop                    ║\n");
    printf("╚══════════════════════════════════════════╝\n");

    while (srv->running) {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);

        int client_fd = accept(srv->server_fd,
                                (struct sockaddr *)&client_addr,
                                &client_len);

        if (client_fd < 0) {
            if (!srv->running) break;   /* shutdown requested */
            perror("accept");
            continue;
        }

        char ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &client_addr.sin_addr, ip, sizeof(ip));
        printf("[INFO] New client connected: %s:%d (fd %d)\n",
               ip, ntohs(client_addr.sin_port), client_fd);

        /* Spawn a detached thread per client */
        ClientArg *ca = malloc(sizeof(ClientArg));
        ca->client_fd = client_fd;
        ca->db        = &srv->db;

        pthread_t tid;
        pthread_attr_t attr;
        pthread_attr_init(&attr);
        pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
        if (pthread_create(&tid, &attr, client_thread_func, ca) != 0) {
            perror("pthread_create");
            close(client_fd);
            free(ca);
        }
        pthread_attr_destroy(&attr);
    }

    printf("\n[INFO] Server shutting down...\n");
}

void server_stop(Server *srv) {
    srv->running = 0;
    if (srv->server_fd >= 0) {
        close(srv->server_fd);
        srv->server_fd = -1;
    }
}

void server_destroy(Server *srv) {
    server_stop(srv);
    db_destroy(&srv->db);
}
