#include "kernel32/kernel32.h"

#include "handles.h"
#include "thread.h"

WINAPI void *my_GetStdHandle(uint32_t which)
{
    TRACE("GetStdHandle(%d)\n", (int32_t)which);
    switch ((int32_t)which) {
    case -10: return standard_handle(0);    /* STD_INPUT_HANDLE  */
    case -11: return standard_handle(1);    /* STD_OUTPUT_HANDLE */
    case -12: return standard_handle(2);    /* STD_ERROR_HANDLE  */
    }
    current_teb()->last_error = ERROR_INVALID_HANDLE;
    return INVALID_HANDLE;
}
