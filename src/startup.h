/* What the program is told about how it was started. */
#ifndef MINIWINE_STARTUP_H
#define MINIWINE_STARTUP_H

#include <stdbool.h>
#include <stdint.h>

/* Records the .exe's Linux path and the arguments after it, which end with NULL. Must
 * be called before the program starts. */
void setup_startup(const char *exe, char **args);

/* The whole command line, and the .exe's Windows path. */
const uint16_t *command_line(void);
const uint16_t *program_path(void);

/* True if the .exe is outside drive C. It then has no real Windows path, and
 * program_path is only its name placed in C:\. */
bool program_path_is_invented(void);

/* Joins a program name and arguments into one command line, which the caller frees.
 * Windows programs split it again by Microsoft's rules. */
char *join_arguments(const char *program, const char *const *args);

#endif
