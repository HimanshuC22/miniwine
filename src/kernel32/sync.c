/* Critical sections and waiting. We have only one thread, so nobody ever waits. */
#define _GNU_SOURCE
#include "kernel32/kernel32.h"

#include <errno.h>
#include <time.h>
#include <unistd.h>

#include "thread.h"

typedef struct {
    void    *debug;
    int32_t  lock_count;                    /* -1 when free */
    int32_t  recursion;                     /* how many times the owner has entered */
    uint64_t owner;                         /* a thread ID, or 0 */
    void    *semaphore;
    uint64_t spin_count;
} CriticalSection;
_Static_assert(sizeof(CriticalSection) == 40, "CRITICAL_SECTION");

WINAPI void my_InitializeCriticalSection(void *section)
{
    TRACE("InitializeCriticalSection(%p)\n", section);
    *(CriticalSection *)section = (CriticalSection){ .lock_count = -1 };
}

WINAPI void my_DeleteCriticalSection(void *section)
{
    TRACE("DeleteCriticalSection(%p)\n", section);
    *(CriticalSection *)section = (CriticalSection){ 0 };
}

WINAPI void my_EnterCriticalSection(void *section)
{
    CriticalSection *s = section;
    uint64_t me = current_teb()->thread_id;
    if (s->owner && s->owner != me) die("EnterCriticalSection: another thread has it, and threads are not supported");
    s->owner = me;
    s->recursion++;
    s->lock_count++;
}

WINAPI void my_LeaveCriticalSection(void *section)
{
    CriticalSection *s = section;
    if (s->owner != current_teb()->thread_id || s->recursion < 1) die("LeaveCriticalSection: this thread does not have it");
    s->lock_count--;
    if (!--s->recursion) s->owner = 0;
}

WINAPI void my_Sleep(uint32_t milliseconds)
{
    TRACE("Sleep(%u)\n", milliseconds);
    while (milliseconds == 0xFFFFFFFF) pause();     /* INFINITE */
    struct timespec left = { milliseconds / 1000, milliseconds % 1000 * 1000000 };
    while (nanosleep(&left, &left) && errno == EINTR) { }
}

/* Nothing can store a value yet, so every slot still holds 0. As documented, success
 * clears the last error. */
WINAPI void *my_TlsGetValue(uint32_t index)
{
    TRACE("TlsGetValue(%u)\n", index);
    fail(index < 64 + 1024 ? 0 : ERROR_INVALID_PARAMETER);
    return NULL;
}
