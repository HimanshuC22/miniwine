/* The Windows functions miniwine implements. */
#ifndef MINIWINE_EXPORTS_H
#define MINIWINE_EXPORTS_H

/* Returns our version of a function, or NULL if there is none.
 * DLL names ignore case; function names do not. */
void *find_export(const char *dll, const char *name);

/* Prints every function as dll!name, sorted. */
void list_exports(void);

#endif
