/* Loading a PE file (.exe) into memory. */
#ifndef MINIWINE_PE_H
#define MINIWINE_PE_H

#include "win.h"

typedef void (WINAPI *EntryPoint)(void);

/* Makes the .exe ready to run and returns its entry point.
 * Prints an error and exits if the file cannot be loaded. */
EntryPoint load_exe(const char *path);

#endif
