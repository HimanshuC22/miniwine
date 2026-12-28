/* Stand-ins for Windows functions that miniwine does not have. */
#ifndef MINIWINE_THUNKS_H
#define MINIWINE_THUNKS_H

/* Returns the address of a small piece of code that, when called, reports the
 * missing function by name and exits. Call seal_thunks() before running it. */
void *make_missing_thunk(const char *dll, const char *name);

/* Makes the thunks executable, and no longer writable. */
void seal_thunks(void);

#endif
