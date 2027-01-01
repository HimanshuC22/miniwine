/* Printing for test programs, which have no C runtime and so no printf. */
#include <windows.h>

static void print(const char *text)
{
    DWORD length = 0, written;
    while (text[length]) length++;
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text, length, &written, NULL);
}

__attribute__((unused)) static void print_number(DWORD n)
{
    char digits[11];
    int i = 10;
    digits[i] = 0;
    do digits[--i] = (char)('0' + n % 10); while (n /= 10);
    print(digits + i);
}
