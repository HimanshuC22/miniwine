/* Critical sections, Sleep, TlsGetValue and SetUnhandledExceptionFilter, as far as one
 * thread can test them. */
#include <windows.h>

#define CHECK(code, condition) do { if (!(condition)) ExitProcess(code); } while (0)

static LONG WINAPI filter(EXCEPTION_POINTERS *p) { (void)p; return 0; }

void start(void)
{
    CRITICAL_SECTION section;
    InitializeCriticalSection(&section);
    CHECK(1, section.RecursionCount == 0 && !section.OwningThread);
    EnterCriticalSection(&section);
    EnterCriticalSection(&section);     /* the owner may enter again */
    CHECK(2, section.RecursionCount == 2);
    CHECK(3, (ULONG_PTR)section.OwningThread == GetCurrentThreadId());
    LeaveCriticalSection(&section);
    CHECK(4, section.RecursionCount == 1);
    LeaveCriticalSection(&section);
    CHECK(5, section.RecursionCount == 0 && !section.OwningThread);
    DeleteCriticalSection(&section);

    Sleep(0);
    Sleep(5);

    SetLastError(1234);
    CHECK(6, !TlsGetValue(0) && GetLastError() == 0);
    CHECK(7, !TlsGetValue(5000) && GetLastError() == ERROR_INVALID_PARAMETER);

    SetUnhandledExceptionFilter(filter);
    CHECK(8, SetUnhandledExceptionFilter(NULL) == filter);
    CHECK(9, !SetUnhandledExceptionFilter(NULL));
    ExitProcess(0);
}
