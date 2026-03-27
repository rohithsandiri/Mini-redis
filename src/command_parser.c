#include "command_parser.h"

#include <string.h>
#include <ctype.h>

#define MAX_INPUT_LEN 4096

void parsed_command_init(ParsedCommand *cmd) {
    cmd->command[0] = '\0';
    cmd->arg_count  = 0;
}

void parse_command(const char *raw_input, ParsedCommand *cmd) {
    parsed_command_init(cmd);

    /* Work on a mutable copy */
    char buf[MAX_INPUT_LEN];
    strncpy(buf, raw_input, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    char *saveptr = NULL;
    char *token = strtok_r(buf, " \t", &saveptr);

    /* First token → command (uppercased) */
    if (!token) return;
    size_t len = strlen(token);
    if (len >= MAX_TOKEN_LEN) len = MAX_TOKEN_LEN - 1;
    for (size_t i = 0; i < len; i++) {
        cmd->command[i] = (char)toupper((unsigned char)token[i]);
    }
    cmd->command[len] = '\0';

    /* Remaining tokens → args */
    while ((token = strtok_r(NULL, " \t", &saveptr)) != NULL) {
        if (cmd->arg_count >= MAX_ARGS) break;
        strncpy(cmd->args[cmd->arg_count], token, MAX_TOKEN_LEN - 1);
        cmd->args[cmd->arg_count][MAX_TOKEN_LEN - 1] = '\0';
        cmd->arg_count++;
    }
}
