/* Copies its input to its output. The exit code says how the input ended: 10 if
 * ReadFile succeeded with nothing (a file), 11 if it reported a closed pipe. */
#include <windows.h>

void start(void)
{
    HANDLE in = GetStdHandle(STD_INPUT_HANDLE), out = GetStdHandle(STD_OUTPUT_HANDLE);
    char buf[7];                        /* small, so that it takes several reads */
    DWORD n, written;
    while (ReadFile(in, buf, sizeof buf, &n, NULL)) {
        if (!n) ExitProcess(10);
        if (!WriteFile(out, buf, n, &written, NULL) || written != n) ExitProcess(1);
    }
    ExitProcess(GetLastError() == ERROR_BROKEN_PIPE ? 11 : 2);
}
