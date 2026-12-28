/* Calls a function miniwine does not have. It must get as far as the first
 * message, then stop inside Beep and never reach ExitProcess. */
#include <windows.h>

void start(void)
{
    static const char msg[] = "about to call Beep\r\n";
    DWORD written;
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), msg, sizeof(msg) - 1, &written, NULL);
    Beep(440, 100);
    ExitProcess(0);
}
