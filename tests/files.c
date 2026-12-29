/* One file from creation to deletion. Each check that fails gives its own exit
 * code. File names are relative so that this can also run on real Windows. */
#include <windows.h>

#define CHECK(code, condition) do { if (!(condition)) ExitProcess(code); } while (0)

static const WCHAR name[] = L"miniwine_test.txt";

void start(void)
{
    DWORD n;
    LARGE_INTEGER to, at, size;
    char buf[16];

    DeleteFileW(name);      /* in case an earlier run stopped half way */

    HANDLE f = CreateFileW(name, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_NEW,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK(1, f != INVALID_HANDLE_VALUE && f != NULL);
    CHECK(2, ((ULONG_PTR)f & 3) == 0);
    CHECK(3, WriteFile(f, "hello world", 11, &n, NULL) && n == 11);
    CHECK(4, GetFileSizeEx(f, &size) && size.QuadPart == 11);
    CHECK(5, GetFileType(f) == FILE_TYPE_DISK);

    /* Reading at the end is not an error: it succeeds with nothing read. */
    n = 99;
    CHECK(6, ReadFile(f, buf, sizeof buf, &n, NULL) && n == 0);

    to.QuadPart = 6;
    CHECK(7, SetFilePointerEx(f, to, &at, FILE_BEGIN) && at.QuadPart == 6);
    CHECK(8, ReadFile(f, buf, sizeof buf, &n, NULL) && n == 5 && buf[0] == 'w' && buf[4] == 'd');
    to.QuadPart = -11;
    CHECK(9, SetFilePointerEx(f, to, NULL, FILE_END));
    to.QuadPart = 2;
    CHECK(10, SetFilePointerEx(f, to, &at, FILE_CURRENT) && at.QuadPart == 2);

    /* A failed move must leave the position alone. */
    to.QuadPart = -3;
    CHECK(11, !SetFilePointerEx(f, to, NULL, FILE_CURRENT) && GetLastError() == ERROR_NEGATIVE_SEEK);
    to.QuadPart = 0;
    CHECK(12, SetFilePointerEx(f, to, &at, FILE_CURRENT) && at.QuadPart == 2);
    CHECK(13, !SetFilePointerEx(f, to, NULL, 3) && GetLastError() == ERROR_INVALID_PARAMETER);

    /* Moving past the end is allowed, and only writing there grows the file. */
    to.QuadPart = 20;
    CHECK(14, SetFilePointerEx(f, to, NULL, FILE_BEGIN));
    CHECK(15, GetFileSizeEx(f, &size) && size.QuadPart == 11);
    CHECK(16, WriteFile(f, "!", 1, &n, NULL) && GetFileSizeEx(f, &size) && size.QuadPart == 21);

    CHECK(17, CloseHandle(f));
    CHECK(18, !CloseHandle(f) && GetLastError() == ERROR_INVALID_HANDLE);
    CHECK(19, !ReadFile(f, buf, 1, &n, NULL) && GetLastError() == ERROR_INVALID_HANDLE);
    CHECK(20, !GetFileSizeEx(f, &size) && GetLastError() == ERROR_INVALID_HANDLE);
    CHECK(21, GetFileType(f) == FILE_TYPE_UNKNOWN && GetLastError() == ERROR_INVALID_HANDLE);

    /* A handle can only be used the way it was opened. Names ignore case. */
    f = CreateFileA("MiniWine_TEST.txt", GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
    CHECK(22, f != INVALID_HANDLE_VALUE);
    CHECK(23, !WriteFile(f, "x", 1, &n, NULL) && GetLastError() == ERROR_ACCESS_DENIED && n == 0);
    CHECK(24, CloseHandle(f));
    f = CreateFileA("miniwine_test.txt", GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    CHECK(25, f != INVALID_HANDLE_VALUE);
    CHECK(26, !ReadFile(f, buf, 1, &n, NULL) && GetLastError() == ERROR_ACCESS_DENIED && n == 0);
    CHECK(27, CloseHandle(f));

    CHECK(28, GetFileAttributesW(name) == FILE_ATTRIBUTE_ARCHIVE);
    CHECK(29, GetFileAttributesA(".") & FILE_ATTRIBUTE_DIRECTORY);
    CHECK(30, DeleteFileA("miniwine_test.txt"));
    CHECK(31, !DeleteFileW(name) && GetLastError() == ERROR_FILE_NOT_FOUND);
    CHECK(32, GetFileAttributesW(name) == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_FILE_NOT_FOUND);
    CHECK(33, !DeleteFileA("no_such_folder\\a.txt") && GetLastError() == ERROR_PATH_NOT_FOUND);

    ExitProcess(0);
}
