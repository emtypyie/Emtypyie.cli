#ifndef UTIL_H
#define UTIL_H

/* Cross-platform file system, process and environment helpers. */

#include <stdbool.h>
#include <stddef.h>

#ifdef _WIN32
#define PATH_SEP '\\'
#define PATH_SEP_STR "\\"
#else
#define PATH_SEP '/'
#define PATH_SEP_STR "/"
#endif

bool file_exists(const char *path);
bool dir_exists(const char *path);

/* Create a directory and any missing parents. */
bool dir_create(const char *path);

/* Delete a directory and everything in it. */
bool dir_remove_recursive(const char *path);

/* Whole file as a malloc'd string, or NULL. Caller frees. */
char *read_file(const char *path);
bool  write_file(const char *path, const char *content);

/* These return static buffers. Only get_dev_dir() leaves the directory uncreated. */
const char *get_emty_dir(void);               /* ~/.emtypyie */
const char *get_runtimes_dir(void);           /* ~/.emtypyie/runtimes */
const char *get_dev_dir(const char *name);    /* ~/.emtypyie/dev/<name> */
const char *get_temp_dir(void);

/* Project and template names end up in paths, URLs and shell commands:
 * allow letters, digits, '-', '_' and inner dots only. */
bool is_safe_name(const char *name);

/* Run a command and capture the start of its stdout+stderr. Returns the exit code. */
int  exec_cmd(const char *cmd, char *out, size_t out_size);
bool exec_cmd_silent(const char *cmd);

/* Put a directory first on PATH, for this process and its children. */
void prepend_path(const char *dir);

/* Put a directory first on the user's permanent PATH (Windows only). */
void add_to_user_path(const char *dir);

/* Unpack a zip archive into dest_dir. */
bool extract_zip(const char *zip_path, const char *dest_dir);

/* Open a URL in the default browser. */
void open_url(const char *url);

/* Start a program in its own console without waiting for it. */
bool spawn_detached(const char *path);

void sleep_ms(int ms);

#endif
