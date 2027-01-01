/* Checks an environment variable that exists but is empty. Needs MINIWINE_EMPTY set to
 * nothing. Microsoft does not document this: the values come from running
 * tests/windows/startup.c on real Windows. */
#include <windows.h>

#define CHECK(code, condition) do { if (!(condition)) ExitProcess(code); } while (0)

void start(void)
{
    char buf[10];
    buf[0] = 'x';
    SetLastError(1234);
    CHECK(1, GetEnvironmentVariableA("MINIWINE_EMPTY", buf, sizeof buf) == 0);
    CHECK(2, GetLastError() == 1234);
    CHECK(3, buf[0] == 0);
    CHECK(4, GetEnvironmentVariableA("MINIWINE_EMPTY", NULL, 0) == 1);
    CHECK(5, GetLastError() == 1234);
    ExitProcess(0);
}
