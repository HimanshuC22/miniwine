/* Our versions of functions from kernel32.dll. */
#ifndef MINIWINE_KERNEL32_H
#define MINIWINE_KERNEL32_H

#include <limits.h>
#include <stdbool.h>

#include "win.h"

/* console.c */
WINAPI void *my_GetStdHandle(uint32_t which);

/* codepage.c */
WINAPI int32_t my_MultiByteToWideChar(uint32_t page, uint32_t flags, const char *in, int32_t length,
                                      uint16_t *out, int32_t size);
WINAPI int32_t my_WideCharToMultiByte(uint32_t page, uint32_t flags, const uint16_t *in, int32_t length,
                                      char *out, int32_t size, const char *replacement, int32_t *replaced);
WINAPI int32_t my_GetCPInfo(uint32_t page, void *info);

/* environment.c */
WINAPI const char *my_GetCommandLineA(void);
WINAPI const uint16_t *my_GetCommandLineW(void);
WINAPI uint32_t my_GetEnvironmentVariableA(const char *name, char *buf, uint32_t size);
WINAPI uint32_t my_GetEnvironmentVariableW(const uint16_t *name, uint16_t *buf, uint32_t size);
WINAPI void my_GetStartupInfoA(void *out);
WINAPI void my_GetStartupInfoW(void *out);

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
    ERROR_BAD_LENGTH          = 24,
    ERROR_NOT_SUPPORTED       = 50,
    ERROR_FILE_EXISTS         = 80,
    ERROR_INVALID_PARAMETER   = 87,
    ERROR_BROKEN_PIPE         = 109,
    ERROR_DISK_FULL           = 112,
    ERROR_INVALID_NAME        = 123,
    ERROR_INSUFFICIENT_BUFFER = 122,
    ERROR_MOD_NOT_FOUND       = 126,
    ERROR_PROC_NOT_FOUND      = 127,
    ERROR_NEGATIVE_SEEK       = 131,
    ERROR_INVALID_ORDINAL     = 182,
    ERROR_ALREADY_EXISTS      = 183,
    ERROR_ENVVAR_NOT_FOUND    = 203,
    ERROR_FILENAME_EXCED_RANGE = 206,
    ERROR_INVALID_ADDRESS     = 487,
    ERROR_NOACCESS            = 998,
    ERROR_INVALID_FLAGS       = 1004,
    ERROR_NO_UNICODE_TRANSLATION = 1113,
};
WINAPI uint32_t my_GetLastError(void);
WINAPI void my_SetLastError(uint32_t error);

/* Converts an errno value to a Windows error. Some depend on the function: ENOENT
 * can also mean 3 (a parent folder is missing), and EEXIST can mean 183. A caller
 * that needs those must handle them itself. */
uint32_t windows_error(int linux_error);

/* Sets the last error and returns 0, so that a function returning BOOL can end with
 * `return fail(...)`. not_supported also prints what was asked for. */
int32_t fail(uint32_t error);
int32_t not_supported(const char *what);

/* file.c */

/* Converts a Windows path given to an A function, as linux_path does. Returns false,
 * with the last error set, if it cannot. */
bool path_from_a(const char *name, bool folder_ok, char out[PATH_MAX]);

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

/* heap.c */
WINAPI void *my_GetProcessHeap(void);
WINAPI void *my_HeapCreate(uint32_t flags, uint64_t initial, uint64_t maximum);
WINAPI void *my_HeapAlloc(void *handle, uint32_t flags, uint64_t size);
WINAPI void *my_HeapReAlloc(void *handle, uint32_t flags, void *block, uint64_t size);
WINAPI int32_t my_HeapFree(void *handle, uint32_t flags, void *block);
WINAPI uint64_t my_HeapSize(void *handle, uint32_t flags, const void *block);

/* memory.c */
WINAPI void *my_VirtualAlloc(void *wanted, uint64_t size, uint32_t type, uint32_t protection);
WINAPI int32_t my_VirtualFree(void *wanted, uint64_t size, uint32_t type);
WINAPI int32_t my_VirtualProtect(void *address, uint64_t size, uint32_t protection, uint32_t *old);
WINAPI uint64_t my_VirtualQuery(const void *wanted, void *out, uint64_t length);
WINAPI void my_GetSystemInfo(void *out);

/* module.c */
WINAPI void *my_GetModuleHandleA(const char *name);
WINAPI void *my_GetModuleHandleW(const uint16_t *name);
WINAPI uint32_t my_GetModuleFileNameA(void *handle, char *buf, uint32_t size);
WINAPI uint32_t my_GetModuleFileNameW(void *handle, uint16_t *buf, uint32_t size);
WINAPI void *my_GetProcAddress(void *handle, const char *name);
WINAPI void *my_LoadLibraryA(const char *name);
WINAPI int32_t my_FreeLibrary(void *handle);

/* process.c */
WINAPI void my_ExitProcess(uint32_t code);
WINAPI uint32_t my_GetCurrentThreadId(void);
WINAPI void *my_SetUnhandledExceptionFilter(void *filter);
WINAPI int32_t my___C_specific_handler(void *record, void *frame, void *context, void *dispatcher);

/* sync.c */
WINAPI void my_InitializeCriticalSection(void *section);
WINAPI void my_DeleteCriticalSection(void *section);
WINAPI void my_EnterCriticalSection(void *section);
WINAPI void my_LeaveCriticalSection(void *section);
WINAPI void my_Sleep(uint32_t milliseconds);
WINAPI void *my_TlsGetValue(uint32_t index);

#endif
