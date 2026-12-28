#include "kernel32/kernel32.h"

#include <stdlib.h>

#include "thread.h"

WINAPI void my_ExitProcess(uint32_t code)
{
    TRACE("ExitProcess(%u)\n", code);
    exit((int)code);                /* Linux keeps only the low 8 bits */
}

WINAPI uint32_t my_GetCurrentThreadId(void)
{
    TRACE("GetCurrentThreadId()\n");
    return (uint32_t)current_teb()->thread_id;
}
