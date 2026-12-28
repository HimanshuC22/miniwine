#include "kernel32/kernel32.h"

#include <errno.h>
#include <unistd.h>

#include "thread.h"

WINAPI int32_t my_WriteFile(void *handle, const void *buf, uint32_t len,
                            uint32_t *written, void *overlapped)
{
    (void)overlapped;
    TRACE("WriteFile(handle=%p, len=%u)\n", handle, len);
    ssize_t n;
    do n = write((int)(intptr_t)handle - 1, buf, len);
    while (n < 0 && errno == EINTR);
    if (n < 0) {
        current_teb()->last_error = windows_error(errno);
        if (written) *written = 0;
        return 0;
    }
    if (written) *written = (uint32_t)n;
    return 1;
}
