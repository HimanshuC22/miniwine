/* For real Windows only, built by `make windows`. Prints what GetStartupInfo gives.
 * This depends on what started the program, so there is no expected result. */
#include <stdio.h>
#include <windows.h>

int main(void)
{
    STARTUPINFOW info;
    GetStartupInfoW(&info);
    printf("size %lu, flags 0x%lx, show %u\n", info.cb, info.dwFlags, info.wShowWindow);
    printf("reserved: %s, length %d\n", info.lpReserved ? "not NULL" : "NULL",
           info.lpReserved ? lstrlenW(info.lpReserved) : 0);
    printf("reserved2: %s, size %u\n", info.lpReserved2 ? "not NULL" : "NULL", info.cbReserved2);
    printf("desktop: %ls\n", info.lpDesktop ? info.lpDesktop : L"NULL");
    printf("title: %ls\n", info.lpTitle ? info.lpTitle : L"NULL");
    printf("handles: %p %p %p\n", info.hStdInput, info.hStdOutput, info.hStdError);
    return 0;
}
