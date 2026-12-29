#include "exports.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "kernel32/kernel32.h"

/* Adding a Windows function ends with adding its row here. */
typedef struct { const char *dll, *name; void *func; } Export;

/* DLL names are lowercase here, because --list-exports prints them as they are. */
static const Export exports[] = {
    { "kernel32.dll", "GetStdHandle", my_GetStdHandle },
    { "kernel32.dll", "WriteFile",    my_WriteFile },
    { "kernel32.dll", "CreateFileA", my_CreateFileA },
    { "kernel32.dll", "CreateFileW", my_CreateFileW },
    { "kernel32.dll", "CloseHandle", my_CloseHandle },
    { "kernel32.dll", "ReadFile", my_ReadFile },
    { "kernel32.dll", "GetFileSizeEx", my_GetFileSizeEx },
    { "kernel32.dll", "SetFilePointerEx", my_SetFilePointerEx },
    { "kernel32.dll", "GetFileType", my_GetFileType },
    { "kernel32.dll", "DeleteFileA", my_DeleteFileA },
    { "kernel32.dll", "DeleteFileW", my_DeleteFileW },
    { "kernel32.dll", "GetFileAttributesA", my_GetFileAttributesA },
    { "kernel32.dll", "GetFileAttributesW", my_GetFileAttributesW },
    { "kernel32.dll", "ExitProcess",  my_ExitProcess },
    { "kernel32.dll", "GetLastError", my_GetLastError },
    { "kernel32.dll", "SetLastError", my_SetLastError },
    { "kernel32.dll", "GetCurrentThreadId", my_GetCurrentThreadId },
};

void *find_export(const char *dll, const char *name)
{
    for (size_t i = 0; i < sizeof exports / sizeof *exports; i++)
        if (!strcasecmp(exports[i].dll, dll) && !strcmp(exports[i].name, name))
            return exports[i].func;
    return NULL;
}

static int compare_exports(const void *a, const void *b)
{
    const Export *x = a, *y = b;
    int order = strcmp(x->dll, y->dll);
    return order ? order : strcmp(x->name, y->name);
}

void list_exports(void)
{
    Export sorted[sizeof exports / sizeof *exports];
    memcpy(sorted, exports, sizeof exports);
    qsort(sorted, sizeof sorted / sizeof *sorted, sizeof *sorted, compare_exports);
    for (size_t i = 0; i < sizeof sorted / sizeof *sorted; i++)
        printf("%s!%s\n", sorted[i].dll, sorted[i].name);
}
