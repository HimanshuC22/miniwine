/* Prints what unusual flags and arguments do when converting text. An earlier
 * codepages.exe, which expected UTF-8 with MB_PRECOMPOSED to fail as Microsoft's page
 * says, gave something else on real Windows. */
#include "print.h"

static void show(const char *label, int result)
{
    DWORD error = GetLastError();
    print(label);
    print(": returned ");
    print_number((DWORD)result);
    print(", last error ");
    print_number(error);
    print("\r\n");
    SetLastError(1234);
}

void start(void)
{
    WCHAR w[20];
    char a[20];
    BOOL used;
    CPINFO info;
    SetLastError(1234);

    show("decode UTF-8, no flags", MultiByteToWideChar(CP_UTF8, 0, "abc", -1, w, 20));
    show("decode UTF-8, precomposed", MultiByteToWideChar(CP_UTF8, MB_PRECOMPOSED, "abc", -1, w, 20));
    show("decode UTF-8, composite", MultiByteToWideChar(CP_UTF8, MB_COMPOSITE, "abc", -1, w, 20));
    show("decode UTF-8, glyphs", MultiByteToWideChar(CP_UTF8, MB_USEGLYPHCHARS, "abc", -1, w, 20));
    show("decode UTF-8, unknown flag", MultiByteToWideChar(CP_UTF8, 0x1000, "abc", -1, w, 20));
    show("decode own code page, unknown flag", MultiByteToWideChar(CP_ACP, 0x1000, "abc", -1, w, 20));
    show("encode UTF-8, no best fit", WideCharToMultiByte(CP_UTF8, WC_NO_BEST_FIT_CHARS, L"abc", -1, a, 20, NULL, NULL));
    show("encode UTF-8, unknown flag", WideCharToMultiByte(CP_UTF8, 0x1000, L"abc", -1, a, 20, NULL, NULL));
    show("encode own code page, unknown flag", WideCharToMultiByte(CP_ACP, 0x1000, L"abc", -1, a, 20, NULL, NULL));
    show("encode own code page, invalid check", WideCharToMultiByte(CP_ACP, WC_ERR_INVALID_CHARS, L"abc", -1, a, 20, NULL, NULL));
    show("encode UTF-8, replacement", WideCharToMultiByte(CP_UTF8, 0, L"abc", -1, a, 20, "?", NULL));
    show("encode UTF-8, replaced", WideCharToMultiByte(CP_UTF8, 0, L"abc", -1, a, 20, NULL, &used));
    show("decode unknown code page", MultiByteToWideChar(12345, 0, "abc", -1, w, 20));
    show("information on unknown code page", GetCPInfo(12345, &info));
    ExitProcess(0);
}
