#ifndef COMMANDS_H
#define COMMANDS_H

#include <stdbool.h>

/* Run one command line, such as "/get qrkraft". The leading slash is optional. */
void command_run(const char *line);

/* The n-th command name starting with `prefix`, or NULL. For tab completion. */
const char *command_match(const char *prefix, int n);

/* ASCII banner with the version underneath. */
void print_banner(void);

/* While chat mode is on, lines without a leading slash go to the model. */
bool larpino_chat_active(void);
void larpino_send(const char *prompt);

#endif
