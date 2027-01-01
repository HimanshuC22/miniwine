/* Checks the module functions. Each check that fails gives its own exit code. */
#include <windows.h>

#define CHECK(code, condition) do { if (!(condition)) ExitProcess(code); } while (0)

extern IMAGE_DOS_HEADER __ImageBase;    /* the linker puts this at the image start */

static BOOL ends_with(const char *text, DWORD length, const char *end)
{
    DWORD n = 0;
    while (end[n]) n++;
    if (n > length || text[length]) return FALSE;
    for (DWORD i = 0; i < n; i++)
        if ((text[length - n + i] | 32) != (end[i] | 32)) return FALSE;
    return TRUE;
}

void start(void)
{
    char path[MAX_PATH];
    WCHAR wide[MAX_PATH];

    HMODULE self = GetModuleHandleA(NULL);
    CHECK(1, self == (HMODULE)&__ImageBase && GetModuleHandleW(NULL) == self);
    CHECK(2, GetModuleHandleA("MODULES.exe") == self);

    HMODULE k = GetModuleHandleA("kernel32.dll");
    CHECK(3, k && k != self);
    CHECK(4, GetModuleHandleA("KERNEL32") == k && GetModuleHandleW(L"Kernel32.DLL") == k);

    FARPROC f = GetProcAddress(k, "GetCurrentThreadId");
    CHECK(5, f && ((DWORD (WINAPI *)(void))(void *)f)() == GetCurrentThreadId());
    CHECK(6, !GetProcAddress(k, "getcurrentthreadid"));

    CHECK(7, LoadLibraryA("kernel32") == k && FreeLibrary(k));
    CHECK(8, GetModuleHandleA("kernel32") == k);

    DWORD n = GetModuleFileNameA(NULL, path, sizeof path);
    CHECK(9, ends_with(path, n, "\\modules.exe") && path[1] == ':' && path[2] == '\\');
    CHECK(10, GetModuleFileNameW(NULL, wide, MAX_PATH) == n && wide[n] == 0 && wide[n - 1] == 'e');
    CHECK(11, GetModuleHandleA(path) == self);

    /* Too small a buffer gives as much as fits. */
    path[4] = 'x';
    SetLastError(0);
    CHECK(12, GetModuleFileNameA(NULL, path, 5) == 5 && path[4] == 0 && path[1] == ':');
    CHECK(13, GetLastError() == ERROR_INSUFFICIENT_BUFFER);

    n = GetModuleFileNameA(k, path, sizeof path);
    CHECK(14, ends_with(path, n, "\\system32\\kernel32.dll") && GetModuleHandleA(path) == k);

    STARTUPINFOW info;
    info.cb = 0;
    GetStartupInfoW(&info);
    CHECK(15, info.cb == sizeof info && !info.lpReserved && !(info.dwFlags & STARTF_USESTDHANDLES));
    STARTUPINFOA info_a;
    info_a.cb = 0;
    GetStartupInfoA(&info_a);
    CHECK(16, info_a.cb == sizeof info_a && info_a.dwFlags == info.dwFlags);

    ExitProcess(0);
}
