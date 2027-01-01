#ifndef SHA256_H
#define SHA256_H

#include <stdbool.h>

/* SHA-256 of a file as 64 hex characters plus the terminator. */
bool sha256_file(const char *path, char hex[65]);

#endif
