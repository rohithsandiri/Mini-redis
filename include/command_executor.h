#ifndef COMMAND_EXECUTOR_H
#define COMMAND_EXECUTOR_H

#include <stddef.h>
#include "command_parser.h"
#include "database.h"

#define MAX_RESPONSE_LEN 8192

/*
 * Executes a parsed command against the database.
 * Writes the response string into `response` (up to MAX_RESPONSE_LEN).
 */
void execute_command(Database *db, const ParsedCommand *cmd,
                     char *response, size_t response_size);

#endif /* COMMAND_EXECUTOR_H */
