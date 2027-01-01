/* Loading a PE file (.exe) into memory. */
#ifndef MINIWINE_PE_H
#define MINIWINE_PE_H

#include <stdbool.h>

#include "win.h"

typedef void (WINAPI *EntryPoint)(void);

/* Makes the .exe ready to run and returns its entry point.
 * Prints an error and exits if the file cannot be loaded.
 *
 * Functions we do not have are only a warning: the program stops if it calls one.
 * With strict set, they stop it from loading at all. */
EntryPoint load_exe(const char *path, bool strict);

/* Calls the functions the .exe lists to run before it starts and when it ends. */
enum { PROCESS_DETACH = 0, PROCESS_ATTACH = 1 };
void run_tls_callbacks(uint32_t reason);

/* This thread's array of thread-local blocks, or NULL if the .exe has none. */
void **tls_blocks(void);

/* Where load_exe put the .exe in memory. */
void *loaded_image(void);

#endif
