/* Prints what Windows does with the UTF-8 flags and arguments that it accepts although
 * Microsoft's page says it does not. */
#include "print.h"

static void decode(const char *label, DWORD flags, const char *in)
{
    WCHAR out[20];
    int n = MultiByteToWideChar(CP_UTF8, flags, in, -1, out, 20);
    print(label);
    print(":");
    for (int i = 0; i < n; i++) {
        print(" ");
        print_number(out[i]);
    }
    print("\r\n");
}

static void encode(const char *label, const WCHAR *in, const char *replacement)
{
    char out[20];
    BOOL replaced = 1234;
    int n = WideCharToMultiByte(CP_UTF8, 0, in, -1, out, 20, replacement, &replaced);
    print(label);
    print(":");
    for (int i = 0; i < n; i++) {
        print(" ");
        print_number((BYTE)out[i]);
    }
    print(", replaced ");
    print_number((DWORD)replaced);
    print("\r\n");
}

void start(void)
{
    decode("accent, precomposed", MB_PRECOMPOSED, "\xC3\xA9");
    decode("accent, composite", MB_COMPOSITE, "\xC3\xA9");
    decode("letter and accent, precomposed", MB_PRECOMPOSED, "e\xCC\x81");
    decode("control character, glyphs", MB_USEGLYPHCHARS, "\x01");
    decode("invalid byte, precomposed", MB_PRECOMPOSED, "\xFF");
    encode("valid text", L"abc", "#");
    encode("half a pair, no replacement", L"\xD83D", NULL);
    encode("half a pair, replacement", L"\xD83D", "#");
    ExitProcess(0);
}
