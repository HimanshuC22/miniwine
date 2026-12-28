#include "kernel32/kernel32.h"

#include "thread.h"

WINAPI void *my_GetStdHandle(uint32_t which)
{
    TRACE("GetStdHandle(%d)\n", (int32_t)which);
    /* Fake handles: Linux fd + 1, so that stdin (0) is not a NULL handle. */
    switch ((int32_t)which) {
    case -10: return (void *)1;     /* STD_INPUT_HANDLE  */
    case -11: return (void *)2;     /* STD_OUTPUT_HANDLE */
    case -12: return (void *)3;     /* STD_ERROR_HANDLE  */
    }
    current_teb()->last_error = ERROR_INVALID_HANDLE;
    return (void *)-1;              /* INVALID_HANDLE_VALUE */
}
