/* Converting text with UTF-8, where Windows gives the same answer on every PC.
 * codepage_errors.c covers unusual flags. */
#include <windows.h>

#define CHECK(code, condition) do { if (!(condition)) ExitProcess(code); } while (0)

static BOOL decodes(const char *in, int length, const WCHAR *want, int want_length)
{
    WCHAR out[20];
    if (MultiByteToWideChar(CP_UTF8, 0, in, length, NULL, 0) != want_length) return FALSE;
    if (MultiByteToWideChar(CP_UTF8, 0, in, length, out, 20) != want_length) return FALSE;
    for (int i = 0; i < want_length; i++) if (out[i] != want[i]) return FALSE;
    return TRUE;
}

static BOOL encodes(const WCHAR *in, int length, const char *want, int want_length)
{
    char out[20];
    if (WideCharToMultiByte(CP_UTF8, 0, in, length, NULL, 0, NULL, NULL) != want_length) return FALSE;
    if (WideCharToMultiByte(CP_UTF8, 0, in, length, out, 20, NULL, NULL) != want_length) return FALSE;
    for (int i = 0; i < want_length; i++) if (out[i] != want[i]) return FALSE;
    return TRUE;
}

void start(void)
{
    WCHAR w[20];
    char a[20];
    BOOL used;
    CPINFO info;

    CHECK(1, decodes("abc", -1, L"abc", 4) && decodes("abc", 2, L"ab", 2));
    CHECK(2, decodes("\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80", -1, L"\x00E9\x20AC\xD83D\xDE00", 5));
    CHECK(3, encodes(L"abc", -1, "abc", 4) && encodes(L"abc", 2, "ab", 2));
    CHECK(4, encodes(L"\x00E9\x20AC\xD83D\xDE00", -1, "\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80", 10));

    /* Text that is not valid becomes U+FFFD, unless the program asks for an error. */
    CHECK(5, decodes("a\xFF" "b", -1, L"a\xFFFD" L"b", 4));
    CHECK(6, decodes("\xE2\x82" "b", -1, L"\xFFFD" L"b", 3));
    CHECK(7, decodes("\xC0\x80", -1, L"\xFFFD\xFFFD", 3));
    CHECK(8, encodes(L"\xD83D" L"b", -1, "\xEF\xBF\xBD" "b", 5));
    CHECK(9, !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, "\xFF", -1, w, 20));
    CHECK(10, GetLastError() == ERROR_NO_UNICODE_TRANSLATION);
    CHECK(11, !WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, L"\xD83D", -1, a, 20, NULL, NULL));
    CHECK(12, GetLastError() == ERROR_NO_UNICODE_TRANSLATION);

    CHECK(13, !MultiByteToWideChar(CP_UTF8, 0, "abc", -1, w, 3) && GetLastError() == ERROR_INSUFFICIENT_BUFFER);
    CHECK(14, !WideCharToMultiByte(CP_UTF8, 0, L"abc", -1, a, 3, NULL, NULL) && GetLastError() == ERROR_INSUFFICIENT_BUFFER);
    CHECK(15, !MultiByteToWideChar(CP_UTF8, 0, "abc", 0, w, 20) && GetLastError() == ERROR_INVALID_PARAMETER);
    /* Microsoft's page says UTF-8 does not allow the last argument, but Windows does. */
    used = TRUE;
    CHECK(16, WideCharToMultiByte(CP_UTF8, 0, L"abc", -1, a, 20, NULL, &used) == 4);
    CHECK(17, !used);

    /* ASCII is the same in the PC's own code page, whichever that is. */
    CHECK(18, MultiByteToWideChar(CP_ACP, 0, "abc", -1, w, 20) == 4);
    CHECK(19, w[0] == 'a');
    CHECK(20, w[3] == 0);
    used = TRUE;
    CHECK(21, WideCharToMultiByte(CP_ACP, 0, L"abc", -1, a, 20, NULL, &used) == 4);
    CHECK(22, a[2] == 'c');
    CHECK(23, !used);

    CHECK(24, GetCPInfo(CP_UTF8, &info));
    CHECK(25, info.MaxCharSize == 4);
    CHECK(26, !info.LeadByte[0]);
    CHECK(27, info.DefaultChar[0] == '?');
    CHECK(28, !GetCPInfo(12345, &info));
    CHECK(29, GetLastError() == ERROR_INVALID_PARAMETER);
    ExitProcess(0);
}
