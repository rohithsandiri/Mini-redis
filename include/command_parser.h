#ifndef COMMAND_PARSER_H
#define COMMAND_PARSER_H

#define MAX_ARGS 16
#define MAX_TOKEN_LEN 512

typedef struct {
    char command[MAX_TOKEN_LEN];      /* uppercased command name */
    char args[MAX_ARGS][MAX_TOKEN_LEN]; /* remaining tokens      */
    int  arg_count;
} ParsedCommand;

/* Parses a raw input line into a ParsedCommand. */
void parse_command(const char *raw_input, ParsedCommand *cmd);

/* Frees nothing (stack-allocated), but resets fields. */
void parsed_command_init(ParsedCommand *cmd);

#endif /* COMMAND_PARSER_H */
