#include "command_executor.h"
#include "database.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* ──────────────────────────────────────────────────────────
 *  SET key value [EX seconds]
 * ────────────────────────────────────────────────────────── */
static void handle_set(Database *db, const ParsedCommand *cmd,
                       char *resp, size_t resp_size) {
    if (cmd->arg_count < 2) {
        snprintf(resp, resp_size,
                 "ERROR: Invalid arguments – usage: SET key value [EX seconds]");
        return;
    }

    const char *key   = cmd->args[0];
    const char *value = cmd->args[1];

    /* Check for optional EX flag */
    if (cmd->arg_count >= 4) {
        char flag[MAX_TOKEN_LEN];
        strncpy(flag, cmd->args[2], MAX_TOKEN_LEN - 1);
        flag[MAX_TOKEN_LEN - 1] = '\0';
        for (int i = 0; flag[i]; i++)
            flag[i] = (char)toupper((unsigned char)flag[i]);

        if (strcmp(flag, "EX") == 0) {
            char *endptr;
            long seconds = strtol(cmd->args[3], &endptr, 10);
            if (*endptr != '\0' || seconds <= 0) {
                snprintf(resp, resp_size,
                         "ERROR: EX value must be a positive integer");
                return;
            }
            db_set_with_ttl(db, key, value, (int)seconds);
            snprintf(resp, resp_size, "OK");
            return;
        }
    }

    db_set(db, key, value);
    snprintf(resp, resp_size, "OK");
}

/* ──────────────────────────────────────────────────────────
 *  GET key
 * ────────────────────────────────────────────────────────── */
static void handle_get(Database *db, const ParsedCommand *cmd,
                       char *resp, size_t resp_size) {
    if (cmd->arg_count != 1) {
        snprintf(resp, resp_size,
                 "ERROR: Invalid arguments – usage: GET key");
        return;
    }

    char value_buf[MAX_RESPONSE_LEN];
    if (db_get(db, cmd->args[0], value_buf, sizeof(value_buf))) {
        snprintf(resp, resp_size, "%s", value_buf);
    } else {
        snprintf(resp, resp_size, "NULL");
    }
}

/* ──────────────────────────────────────────────────────────
 *  DEL key
 * ────────────────────────────────────────────────────────── */
static void handle_del(Database *db, const ParsedCommand *cmd,
                       char *resp, size_t resp_size) {
    if (cmd->arg_count != 1) {
        snprintf(resp, resp_size,
                 "ERROR: Invalid arguments – usage: DEL key");
        return;
    }
    snprintf(resp, resp_size, "%s", db_del(db, cmd->args[0]) ? "1" : "0");
}

/* ──────────────────────────────────────────────────────────
 *  EXISTS key
 * ────────────────────────────────────────────────────────── */
static void handle_exists(Database *db, const ParsedCommand *cmd,
                          char *resp, size_t resp_size) {
    if (cmd->arg_count != 1) {
        snprintf(resp, resp_size,
                 "ERROR: Invalid arguments – usage: EXISTS key");
        return;
    }
    snprintf(resp, resp_size, "%s", db_exists(db, cmd->args[0]) ? "1" : "0");
}

/* ──────────────────────────────────────────────────────────
 *  KEYS
 * ────────────────────────────────────────────────────────── */
static void handle_keys(Database *db, const ParsedCommand *cmd,
                        char *resp, size_t resp_size) {
    (void)cmd;
    char *key_list[10000];
    int count = db_keys(db, key_list, 10000);

    if (count == 0) {
        snprintf(resp, resp_size, "(empty)");
        return;
    }

    resp[0] = '\0';
    size_t offset = 0;
    for (int i = 0; i < count; i++) {
        if (i > 0 && offset < resp_size - 1) {
            resp[offset++] = ' ';
            resp[offset] = '\0';
        }
        size_t klen = strlen(key_list[i]);
        if (offset + klen < resp_size - 1) {
            memcpy(resp + offset, key_list[i], klen);
            offset += klen;
            resp[offset] = '\0';
        }
        free(key_list[i]);
    }
}

/* ──────────────────────────────────────────────────────────
 *  SAVE
 * ────────────────────────────────────────────────────────── */
static void handle_save(Database *db, const ParsedCommand *cmd,
                        char *resp, size_t resp_size) {
    (void)cmd;
    if (db_save(db, "dump.rdb")) {
        snprintf(resp, resp_size, "OK");
    } else {
        snprintf(resp, resp_size, "ERROR: Could not save to disk");
    }
}

/* ──────────────────────────────────────────────────────────
 *  Dispatch
 * ────────────────────────────────────────────────────────── */
void execute_command(Database *db, const ParsedCommand *cmd,
                     char *response, size_t response_size) {
    response[0] = '\0';
    if (cmd->command[0] == '\0') return;

    if (strcmp(cmd->command, "SET") == 0)    { handle_set(db, cmd, response, response_size);    return; }
    if (strcmp(cmd->command, "GET") == 0)    { handle_get(db, cmd, response, response_size);    return; }
    if (strcmp(cmd->command, "DEL") == 0)    { handle_del(db, cmd, response, response_size);    return; }
    if (strcmp(cmd->command, "EXISTS") == 0) { handle_exists(db, cmd, response, response_size); return; }
    if (strcmp(cmd->command, "KEYS") == 0)   { handle_keys(db, cmd, response, response_size);   return; }
    if (strcmp(cmd->command, "SAVE") == 0)   { handle_save(db, cmd, response, response_size);   return; }

    snprintf(response, response_size, "ERROR: Unknown command '%s'", cmd->command);
}
