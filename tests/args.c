/* Prints its command line exactly as received, without the program name. */
#include "print.h"

void start(void)
{
    const char *p = GetCommandLineA();
    const WCHAR *w = GetCommandLineW();
    for (int i = 0; p[i] || w[i]; i++)
        if ((unsigned char)p[i] != w[i]) ExitProcess(1);

    /* A program name in quotes ends at the next quote; otherwise at a space. */
    if (*p == '"') {
        for (p++; *p && *p != '"'; p++) { }
        if (*p) p++;
    } else {
        while (*p && *p != ' ') p++;
    }
    while (*p == ' ') p++;
    print("[");
    print(p);
    print("]\r\n");
    ExitProcess(0);
}
