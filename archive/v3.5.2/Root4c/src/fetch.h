#ifndef FETCH_H
#define FETCH_H

#include <stdbool.h>
#include <stddef.h>

/* HTTP GET over WinHTTP (Windows) or libcurl (everywhere else). */

/* Body of a 200 response as a malloc'd string, or NULL. Caller frees.
 * Network errors and 5xx responses are tried `attempts` times in total. */
char *fetch_text(const char *url, int timeout_sec, int attempts);

/* Stream a URL to a file, printing progress. Nothing is left behind on failure. */
bool download_file(const char *url, const char *dest_path);

#endif
