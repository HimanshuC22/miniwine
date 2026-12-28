/* Our versions of functions from kernel32.dll. */
#ifndef MINIWINE_KERNEL32_H
#define MINIWINE_KERNEL32_H

#include "win.h"

/* console.c */
WINAPI void *my_GetStdHandle(uint32_t which);

/* error.c */
enum {
    ERROR_FILE_NOT_FOUND      = 2,
    ERROR_TOO_MANY_OPEN_FILES = 4,
    ERROR_ACCESS_DENIED       = 5,
    ERROR_INVALID_HANDLE      = 6,
    ERROR_NOT_ENOUGH_MEMORY   = 8,
    ERROR_GEN_FAILURE         = 31,
    ERROR_FILE_EXISTS         = 80,
};
WINAPI uint32_t my_GetLastError(void);
WINAPI void my_SetLastError(uint32_t error);

/* Converts an errno value to a Windows error. Some depend on the function: ENOENT
 * can also mean 3 (a parent folder is missing), and EEXIST can mean 183. A caller
 * that needs those must handle them itself. */
uint32_t windows_error(int linux_error);

/* file.c */
WINAPI int32_t my_WriteFile(void *handle, const void *buf, uint32_t len,
                            uint32_t *written, void *overlapped);

/* process.c */
WINAPI void my_ExitProcess(uint32_t code);
WINAPI uint32_t my_GetCurrentThreadId(void);

#endif
