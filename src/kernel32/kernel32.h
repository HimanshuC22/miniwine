/* Our versions of functions from kernel32.dll. */
#ifndef MINIWINE_KERNEL32_H
#define MINIWINE_KERNEL32_H

#include "win.h"

/* console.c */
WINAPI void *my_GetStdHandle(uint32_t which);

/* error.c */
enum {
    ERROR_INVALID_FUNCTION    = 1,
    ERROR_FILE_NOT_FOUND      = 2,
    ERROR_PATH_NOT_FOUND      = 3,
    ERROR_TOO_MANY_OPEN_FILES = 4,
    ERROR_ACCESS_DENIED       = 5,
    ERROR_INVALID_HANDLE      = 6,
    ERROR_NOT_ENOUGH_MEMORY   = 8,
    ERROR_GEN_FAILURE         = 31,
    ERROR_NOT_SUPPORTED       = 50,
    ERROR_FILE_EXISTS         = 80,
    ERROR_INVALID_PARAMETER   = 87,
    ERROR_BROKEN_PIPE         = 109,
    ERROR_DISK_FULL           = 112,
    ERROR_INVALID_NAME        = 123,
    ERROR_NEGATIVE_SEEK       = 131,
    ERROR_ALREADY_EXISTS      = 183,
    ERROR_FILENAME_EXCED_RANGE = 206,
};
WINAPI uint32_t my_GetLastError(void);
WINAPI void my_SetLastError(uint32_t error);

/* Converts an errno value to a Windows error. Some depend on the function: ENOENT
 * can also mean 3 (a parent folder is missing), and EEXIST can mean 183. A caller
 * that needs those must handle them itself. */
uint32_t windows_error(int linux_error);

/* file.c */
WINAPI void *my_CreateFileA(const char *name, uint32_t access, uint32_t share, void *security,
                            uint32_t mode, uint32_t flags, void *template);
WINAPI void *my_CreateFileW(const uint16_t *name, uint32_t access, uint32_t share, void *security,
                            uint32_t mode, uint32_t flags, void *template);
WINAPI int32_t my_CloseHandle(void *handle);
WINAPI int32_t my_ReadFile(void *handle, void *buf, uint32_t len, uint32_t *read_count,
                           void *overlapped);
WINAPI int32_t my_WriteFile(void *handle, const void *buf, uint32_t len,
                            uint32_t *written, void *overlapped);
WINAPI int32_t my_GetFileSizeEx(void *handle, int64_t *size);
WINAPI int32_t my_SetFilePointerEx(void *handle, int64_t distance, int64_t *new_position,
                                   uint32_t method);
WINAPI uint32_t my_GetFileType(void *handle);
WINAPI int32_t my_DeleteFileA(const char *name);
WINAPI int32_t my_DeleteFileW(const uint16_t *name);
WINAPI uint32_t my_GetFileAttributesA(const char *name);
WINAPI uint32_t my_GetFileAttributesW(const uint16_t *name);

/* process.c */
WINAPI void my_ExitProcess(uint32_t code);
WINAPI uint32_t my_GetCurrentThreadId(void);

#endif
