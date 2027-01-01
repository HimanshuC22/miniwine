/* Turning Windows paths into Linux ones. */
#ifndef MINIWINE_PATH_H
#define MINIWINE_PATH_H

#include <limits.h>
#include <stdbool.h>
#include <stdint.h>

/* Converts a path such as C:\dir\a.txt to <prefix>/drive_c/dir/a.txt. The prefix is
 * $MINIWINE_PREFIX, or ~/.miniwine, and is created if needed. Relative paths start
 * at C:\, because there is no current directory yet.
 *
 * Returns 0, or a Windows error. The last part of the path need not exist. Only if
 * folder_ok is set may it end in a slash, which is then kept.
 *
 * This prevents accidents. It is not security: see the README. */
uint32_t linux_path(const char *windows_path, bool folder_ok, char out[PATH_MAX]);

/* Writes where drive C is to out, without creating it. Returns false if neither
 * MINIWINE_PREFIX nor HOME is set, or the path is too long. */
bool drive_c_path(char out[PATH_MAX]);

#endif
