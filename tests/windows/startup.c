/* For real Windows only, built by `make windows`. An ordinary C program, so that
 * Microsoft's own C runtime splits the command line into argv. It starts itself once
 * for each case in quoting_cases.h, and that copy checks what it received. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "../quoting_cases.h"

static int check(int argc, char **argv, int which)
{
    /* argv is: program, "--case", number, then the arguments being tested. */
    int count = 0;
    while (count < 5 && quoting_cases[which].args[count]) count++;
    if (argc - 3 != count) return 1;
    for (int i = 0; i < count; i++)
        if (strcmp(argv[i + 3], quoting_cases[which].args[i])) return 2;
    return 0;
}

int main(int argc, char **argv)
{
    if (argc >= 3 && !strcmp(argv[1], "--case")) return check(argc, argv, atoi(argv[2]));

    char self[MAX_PATH], line[2 * MAX_PATH];
    GetModuleFileNameA(NULL, self, sizeof self);
    for (int i = 0; i < (int)QUOTING_CASES; i++) {
        STARTUPINFOA startup = { .cb = sizeof startup };
        PROCESS_INFORMATION process;
        DWORD code = 99;
        snprintf(line, sizeof line, "\"%s\" --case %d %s", self, i, quoting_cases[i].joined);
        if (CreateProcessA(self, line, NULL, NULL, FALSE, 0, NULL, NULL, &startup, &process)) {
            WaitForSingleObject(process.hProcess, INFINITE);
            GetExitCodeProcess(process.hProcess, &code);
        }
        printf("case %d: %s  %s\n", i, code ? "DIFFERENT" : "ok", quoting_cases[i].joined);
    }

    /* Microsoft does not say what an empty variable gives. */
    char buf[10];
    SetEnvironmentVariableA("MINIWINE_EMPTY", "");
    SetLastError(1234);
    DWORD n = GetEnvironmentVariableA("MINIWINE_EMPTY", buf, sizeof buf);
    printf("empty variable: returned %lu, last error %lu\n", n, GetLastError());
    SetLastError(1234);
    n = GetEnvironmentVariableA("MINIWINE_EMPTY", NULL, 0);
    printf("empty variable, no buffer: returned %lu, last error %lu\n", n, GetLastError());
    return 0;
}
