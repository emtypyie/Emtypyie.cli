#ifndef THEME_H
#define THEME_H

#include <stdbool.h>

/* Switch the console to UTF-8 and ANSI colors. */
void theme_enable_console(void);

/* Restore the theme picked in an earlier run. */
void theme_load(void);

/* Switch theme and remember it. False when there is no such theme. */
bool theme_save(const char *name);
const char *theme_current(void);
const char *theme_list(void);

/* Wrap text in a theme color. The result is a shared buffer: use it right away. */
const char *retro(const char *text);
const char *retro_dim(const char *text);
const char *retro_accent(const char *text);
const char *retro_warn(const char *text);
const char *retro_err(const char *text);

#endif
