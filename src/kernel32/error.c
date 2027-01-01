#include "kernel32/kernel32.h"

#include <errno.h>
#include <string.h>

#include "thread.h"

WINAPI uint32_t my_GetLastError(void)
{
    uint32_t error = current_teb()->last_error;
    TRACE("GetLastError() = %u\n", error);
    return error;
}

WINAPI void my_SetLastError(uint32_t error)
{
    TRACE("SetLastError(%u)\n", error);
    current_teb()->last_error = error;
}

int32_t fail(uint32_t error)
{
    current_teb()->last_error = error;
    return 0;
}

int32_t not_supported(const char *what)
{
    fprintf(stderr, "miniwine: not supported: %s\n", what);
    return fail(ERROR_NOT_SUPPORTED);
}

uint32_t windows_error(int linux_error)
{
    switch (linux_error) {
    case ESPIPE: return ERROR_INVALID_FUNCTION;     /* seeking in a pipe */
    case ENOTDIR: return ERROR_PATH_NOT_FOUND;
    case ENOENT: return ERROR_FILE_NOT_FOUND;
    case EMFILE: return ERROR_TOO_MANY_OPEN_FILES;
    case EISDIR:
    case EACCES:
    case EPERM:  return ERROR_ACCESS_DENIED;
    case EBADF:  return ERROR_INVALID_HANDLE;
    case ENOMEM: return ERROR_NOT_ENOUGH_MEMORY;
    case EEXIST: return ERROR_FILE_EXISTS;
    case ENOSPC: return ERROR_DISK_FULL;
    case ENAMETOOLONG: return ERROR_FILENAME_EXCED_RANGE;
    }
    /* Say so, because the program only sees a vague general failure. */
    fprintf(stderr, "miniwine: warning: no Windows error for Linux error %d (%s)\n",
            linux_error, strerror(linux_error));
    return ERROR_GEN_FAILURE;
}
