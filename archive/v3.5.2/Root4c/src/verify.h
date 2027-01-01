#ifndef VERIFY_H
#define VERIFY_H

#include <stdbool.h>
#include "cJSON.h"

/* Record the size and SHA-256 of a project's tracked files after installing it. */
void verify_write_manifest(const char *project, const cJSON *meta);

/* The manifest written at install time, or NULL. Free with cJSON_Delete. */
cJSON *verify_load_manifest(const char *project);

/* Compare the files on disk with the manifest. `quick` checks sizes only
 * and prints nothing unless something is wrong. */
void verify_project(const char *project, bool quick);

#endif
