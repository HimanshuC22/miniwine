/* Checks the fields of GetStartupInfo that were the same however the program was
 * started. The values come from running tests/windows/show_startup_info.c on real Windows,
 * from both PowerShell and cmd. */
#include <windows.h>

#define CHECK(code, condition) do { if (!(condition)) ExitProcess(code); } while (0)

static const char desktop[] = "WinSta0\\Default";

void start(void)
{
    STARTUPINFOW w;
    STARTUPINFOA a;
    GetStartupInfoW(&w);
    GetStartupInfoA(&a);

    CHECK(1, w.cb == 104 && a.cb == 104);
    CHECK(2, w.dwFlags == 0 && a.dwFlags == 0);
    /* Microsoft's page says this must be NULL, but it is an empty string. */
    CHECK(3, w.lpReserved && !w.lpReserved[0]);
    CHECK(4, a.lpReserved && !a.lpReserved[0]);
    CHECK(5, !w.lpReserved2 && !w.cbReserved2 && !a.lpReserved2 && !a.cbReserved2);
    CHECK(6, w.lpDesktop && a.lpDesktop && w.lpTitle && a.lpTitle);
    for (int i = 0; i < (int)sizeof desktop; i++)
        CHECK(7, w.lpDesktop[i] == desktop[i] && a.lpDesktop[i] == desktop[i]);
    ExitProcess(0);
}
