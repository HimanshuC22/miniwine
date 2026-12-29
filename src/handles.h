/* The table of open handles. A handle is what Windows code holds instead of a
 * Linux file descriptor. */
#ifndef MINIWINE_HANDLES_H
#define MINIWINE_HANDLES_H

#include <stdbool.h>

#include "win.h"

typedef enum { HANDLE_FREE, HANDLE_STANDARD, HANDLE_FILE } HandleType;

typedef struct {
    HandleType type;                /* HANDLE_FREE if the slot is not in use */
    int fd;
    bool can_read, can_write;       /* what the program asked for when opening it */
} Handle;

#define INVALID_HANDLE ((void *)-1)

/* Stores an open file and returns its handle, or NULL if the table is full. */
void *new_handle(Handle entry);

/* Returns the entry for a handle, or NULL if the handle is not valid. */
Handle *find_handle(void *handle);

/* The handle for Linux file descriptor 0, 1 or 2. */
void *standard_handle(int fd);

#endif
