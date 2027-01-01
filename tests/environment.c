/* Checks GetEnvironmentVariable. Needs MINIWINE_TEST set to "some value". */
#include <windows.h>

#define CHECK(code, condition) do { if (!(condition)) ExitProcess(code); } while (0)

void start(void)
{
    char buf[20];
    WCHAR wide[20];
    CHECK(1, GetEnvironmentVariableA("MINIWINE_TEST", buf, sizeof buf) == 10);
    CHECK(2, buf[0] == 's' && buf[9] == 'e' && buf[10] == 0);
    CHECK(3, GetEnvironmentVariableA("miniwine_Test", buf, 11) == 10);
    CHECK(4, GetEnvironmentVariableA("MINIWINE_TEST", buf, 10) == 11);
    CHECK(5, GetEnvironmentVariableA("MINIWINE_TEST", NULL, 0) == 11);
    CHECK(6, GetEnvironmentVariableW(L"MINIWINE_TEST", wide, 20) == 10 && wide[5] == 'v' && !wide[10]);
    CHECK(7, GetEnvironmentVariableW(L"MINIWINE_TEST", wide, 3) == 11);
    SetLastError(0);
    CHECK(8, !GetEnvironmentVariableA("MINIWINE_NO_SUCH", buf, sizeof buf));
    CHECK(9, GetLastError() == ERROR_ENVVAR_NOT_FOUND);
    ExitProcess(0);
}
