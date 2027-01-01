#include "kernel32/kernel32.h"

#include <stdlib.h>

#include "pe.h"
#include "thread.h"

WINAPI void my_ExitProcess(uint32_t code)
{
    TRACE("ExitProcess(%u)\n", code);
    static bool ending;             /* in case one of these functions calls us again */
    if (!ending) {
        ending = true;
        run_tls_callbacks(PROCESS_DETACH);
    }
    exit((int)code);                /* Linux keeps only the low 8 bits */
}

WINAPI uint32_t my_GetCurrentThreadId(void)
{
    TRACE("GetCurrentThreadId()\n");
    return (uint32_t)current_teb()->thread_id;
}

/* Exceptions are not supported: a crash ends the loader like any Linux program. The
 * filter is only remembered, because programs ask for the previous one. */
WINAPI void *my_SetUnhandledExceptionFilter(void *filter)
{
    static void *current;
    TRACE("SetUnhandledExceptionFilter(%p)\n", filter);
    void *old = current;
    current = filter;
    return old;
}

/* Windows calls this during an exception. Programs import it but never call it, so if it
 * runs, something is wrong. */
WINAPI int32_t my___C_specific_handler(void *record, void *frame, void *context, void *dispatcher)
{
    (void)record, (void)frame, (void)context, (void)dispatcher;
    die("__C_specific_handler was called, and exceptions are not supported");
}
