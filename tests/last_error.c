/* Checks that failures set the last error. Each check that fails gives its own
 * exit code. */
#include <windows.h>

void start(void)
{
    /* All 32 bits must survive: many Windows error values use the top ones. */
    SetLastError(0xC0000005);
    if (GetLastError() != 0xC0000005) ExitProcess(1);

    HANDLE bad[] = { NULL, INVALID_HANDLE_VALUE };
    for (int i = 0; i < 2; i++) {
        DWORD written = 99;
        SetLastError(0);
        if (WriteFile(bad[i], "x", 1, &written, NULL)) ExitProcess(2);
        if (GetLastError() != ERROR_INVALID_HANDLE) ExitProcess(3);
        if (written != 0) ExitProcess(4);
    }

    SetLastError(0);
    if (GetStdHandle(12345) != INVALID_HANDLE_VALUE) ExitProcess(5);
    if (GetLastError() != ERROR_INVALID_HANDLE) ExitProcess(6);

    ExitProcess(0);
}
