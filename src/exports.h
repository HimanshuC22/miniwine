/* The Windows functions miniwine implements. */
#ifndef MINIWINE_EXPORTS_H
#define MINIWINE_EXPORTS_H

#include <stdbool.h>

/* Returns our version of a function, or NULL if there is none.
 * DLL names ignore case; function names do not. */
void *find_export(const char *dll, const char *name);

/* Says whether we have any function from this DLL, ignoring case. */
bool have_dll(const char *dll);

/* Prints every function as dll!name, sorted. */
void list_exports(void);

#endif
