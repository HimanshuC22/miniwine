/* Things miniwine refuses or changes on purpose, so real Windows gives different
 * results. Each check that fails gives its own exit code. */
#include <windows.h>

#define CHECK(code, condition) do { if (!(condition)) ExitProcess(code); } while (0)

static BOOL refused(const char *name, DWORD flags, DWORD error)
{
    HANDLE f = CreateFileA(name, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, flags, NULL);
    return f == INVALID_HANDLE_VALUE && GetLastError() == error;
}

void start(void)
{
    DWORD n;
    OVERLAPPED overlapped;
    overlapped.Offset = 0;

    CHECK(1, refused("D:\\a.txt", 0, ERROR_PATH_NOT_FOUND));
    CHECK(2, refused("\\\\server\\share\\a.txt", 0, ERROR_NOT_SUPPORTED));
    CHECK(3, refused("\\\\.\\C:", 0, ERROR_NOT_SUPPORTED));
    CHECK(4, refused("nul.txt", 0, ERROR_NOT_SUPPORTED));
    CHECK(5, refused("a.txt", FILE_FLAG_OVERLAPPED, ERROR_NOT_SUPPORTED));
    CHECK(6, refused("a.txt", FILE_ATTRIBUTE_HIDDEN, ERROR_NOT_SUPPORTED));

    /* Going up from C:\ stays at C:\, so this file must land inside drive_c.
     * run.sh checks where it really went. */
    HANDLE f = CreateFileA("C:\\..\\..\\x\\..\\../escape.txt", GENERIC_WRITE, 0, NULL,
                           CREATE_NEW, 0, NULL);
    CHECK(7, f != INVALID_HANDLE_VALUE);
    CHECK(8, !WriteFile(f, "x", 1, &n, &overlapped) && GetLastError() == ERROR_NOT_SUPPORTED);
    CHECK(9, CloseHandle(f));

    /* run.sh also checks this name: an accented letter and a surrogate pair. */
    f = CreateFileW(L"caf\u00e9 \U0001F600.txt", GENERIC_WRITE, 0, NULL, CREATE_NEW, 0, NULL);
    CHECK(10, f != INVALID_HANDLE_VALUE && CloseHandle(f));

    ExitProcess(0);
}
