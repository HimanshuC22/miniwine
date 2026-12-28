#include "kernel32/kernel32.h"

#include <errno.h>
#include <unistd.h>

WINAPI int32_t my_WriteFile(void *handle, const void *buf, uint32_t len,
                            uint32_t *written, void *overlapped)
{
    (void)overlapped;
    TRACE("WriteFile(handle=%p, len=%u)\n", handle, len);
    ssize_t n;
    do n = write((int)(intptr_t)handle - 1, buf, len);
    while (n < 0 && errno == EINTR);
    if (written) *written = n < 0 ? 0 : (uint32_t)n;
    return n >= 0;
}
