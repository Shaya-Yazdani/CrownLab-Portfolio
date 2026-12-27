#ifndef PATH_IO_H
#define PATH_IO_H

#include <stdbool.h>
#include <stdio.h>

/* Windows receives UTF-8 paths internally. POSIX keeps native argv bytes. */
typedef enum { PATH_READ, PATH_WRITE, PATH_CREATE_EXCLUSIVE } PathMode;
FILE *path_open(const char *path, PathMode mode);
bool path_conflicts(const char *existing, const char *output);
bool path_replace(const char *temporary, const char *output);
int path_remove(const char *path);
void path_print(FILE *stream, const char *path);
void path_error(const char *path);

#endif
