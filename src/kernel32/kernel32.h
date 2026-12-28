/* Our versions of functions from kernel32.dll. */
#ifndef MINIWINE_KERNEL32_H
#define MINIWINE_KERNEL32_H

#include "win.h"

/* console.c */
WINAPI void *my_GetStdHandle(uint32_t which);

/* file.c */
WINAPI int32_t my_WriteFile(void *handle, const void *buf, uint32_t len,
                            uint32_t *written, void *overlapped);

/* process.c */
WINAPI void my_ExitProcess(uint32_t code);

#endif
