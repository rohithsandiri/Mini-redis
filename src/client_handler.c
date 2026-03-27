#include "client_handler.h"
#include "command_parser.h"
#include "command_executor.h"
#include "database.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>

static void send_response(int fd, const char *response) {
    size_t len = strlen(response);
    char buf[MAX_RESPONSE_LEN + 2];
    if (len > MAX_RESPONSE_LEN) len = MAX_RESPONSE_LEN;
    memcpy(buf, response, len);
    buf[len] = '\n';
    send(fd, buf, len + 1, 0);
}

void handle_client(int client_fd, Database *db) {
    char buffer[MAX_CMD_SIZE];
    char leftover[MAX_CMD_SIZE * 2];
    size_t leftover_len = 0;
    leftover[0] = '\0';

    while (1) {
        ssize_t bytes = recv(client_fd, buffer, sizeof(buffer) - 1, 0);
        if (bytes <= 0) break;   /* client disconnected or error */

        buffer[bytes] = '\0';

        /* Append to leftover */
        size_t blen = (size_t)bytes;
        if (leftover_len + blen >= sizeof(leftover) - 1) {
            /* Overflow protection — drop data */
            leftover_len = 0;
        }
        memcpy(leftover + leftover_len, buffer, blen);
        leftover_len += blen;
        leftover[leftover_len] = '\0';

        /* Process each complete line (delimited by \n) */
        char *line_start = leftover;
        char *newline;
        while ((newline = strchr(line_start, '\n')) != NULL) {
            *newline = '\0';

            /* Strip trailing \r if present (telnet sends \r\n) */
            size_t line_len = (size_t)(newline - line_start);
            if (line_len > 0 && line_start[line_len - 1] == '\r') {
                line_start[line_len - 1] = '\0';
                line_len--;
            }

            if (line_len == 0) {
                line_start = newline + 1;
                continue;
            }

            /* Enforce command size limit */
            if (line_len > MAX_CMD_SIZE) {
                send_response(client_fd, "ERROR: Command too long");
                line_start = newline + 1;
                continue;
            }

            ParsedCommand cmd;
            parse_command(line_start, &cmd);

            char response[MAX_RESPONSE_LEN];
            execute_command(db, &cmd, response, sizeof(response));

            if (response[0] != '\0') {
                send_response(client_fd, response);
            }

            line_start = newline + 1;
        }

        /* Move remaining partial data to the front of leftover */
        size_t remaining = leftover_len - (size_t)(line_start - leftover);
        if (remaining > 0) {
            memmove(leftover, line_start, remaining);
        }
        leftover_len = remaining;
        leftover[leftover_len] = '\0';
    }

    close(client_fd);
    printf("[INFO] Client disconnected (fd %d)\n", client_fd);
}
