/* A tiny Windows program. No C runtime: it only needs three kernel32 functions. */
#include <windows.h>

void start(void)
{
    static const char msg[] = "Hello from a Windows .exe!\r\n";
    DWORD written = 0;
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    BOOL ok = WriteFile(out, msg, sizeof(msg) - 1, &written, NULL);
    ExitProcess(ok && written == sizeof(msg) - 1 ? 42 : 1);
}
