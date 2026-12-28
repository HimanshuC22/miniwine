#include "exports.h"

#include <string.h>
#include <strings.h>

#include "kernel32/kernel32.h"

/* Adding a Windows function ends with adding its row here. */
static const struct { const char *dll, *name; void *func; } exports[] = {
    { "kernel32.dll", "GetStdHandle", my_GetStdHandle },
    { "kernel32.dll", "WriteFile",    my_WriteFile },
    { "kernel32.dll", "ExitProcess",  my_ExitProcess },
};

void *find_export(const char *dll, const char *name)
{
    for (size_t i = 0; i < sizeof exports / sizeof *exports; i++)
        if (!strcasecmp(exports[i].dll, dll) && !strcmp(exports[i].name, name))
            return exports[i].func;
    return NULL;
}
