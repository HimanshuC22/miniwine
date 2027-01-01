#define _GNU_SOURCE
#include "kernel32/kernel32.h"

#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include "startup.h"
#include "text.h"

/* ---------- The command line ---------- */

WINAPI const uint16_t *my_GetCommandLineW(void)
{
    TRACE("GetCommandLineW()\n");
    return command_line();
}

WINAPI const char *my_GetCommandLineA(void)
{
    /* The program may keep this pointer, so it must stay the same. */
    static char *ascii;
    TRACE("GetCommandLineA()\n");
    if (!ascii) ascii = ascii_copy(command_line());
    return ascii;
}

/* ---------- Environment variables ---------- */

/* Windows ignores case in the names. Linux does not, so an exact match comes first. */
static const char *find_variable(const char *name)
{
    const char *value = getenv(name);
    size_t length = strlen(name);
    for (char **e = environ; !value && *e; e++)
        if (!strncasecmp(*e, name, length) && (*e)[length] == '=') value = *e + length + 1;
    return value;
}

/* Returns the value as UTF-16, which the caller frees, or NULL with the last error set. */
static uint16_t *get_variable(const char *name)
{
    TRACE("GetEnvironmentVariable(%s)\n", name);
    const char *value = find_variable(name);
    if (!value) {
        fail(ERROR_ENVVAR_NOT_FOUND);
        return NULL;
    }
    uint16_t *wide = utf8_to_utf16(value);
    if (!wide) {
        fprintf(stderr, "miniwine: environment variable %s is not valid UTF-8\n", name);
        fail(ERROR_ENVVAR_NOT_FOUND);
    }
    return wide;
}

/* Both return the length if the value fits, or the size needed if it does not. */
WINAPI uint32_t my_GetEnvironmentVariableW(const uint16_t *name, uint16_t *buf, uint32_t size)
{
    char utf8[1024];
    if (!name || !utf16_to_utf8(name, utf8, sizeof utf8)) return (uint32_t)fail(ERROR_ENVVAR_NOT_FOUND);
    uint16_t *value = get_variable(utf8);
    if (!value) return 0;
    uint32_t length = (uint32_t)utf16_length(value);
    bool fits = length < size;
    if (fits) memcpy(buf, value, (length + 1) * sizeof *buf);
    free(value);
    return fits ? length : length + 1;
}

WINAPI uint32_t my_GetEnvironmentVariableA(const char *name, char *buf, uint32_t size)
{
    if (!name) return (uint32_t)fail(ERROR_ENVVAR_NOT_FOUND);
    uint16_t *value = get_variable(name);
    if (!value) return 0;
    char *ascii = ascii_copy(value);
    uint32_t length = (uint32_t)strlen(ascii);
    bool fits = length < size;
    if (fits) memcpy(buf, ascii, length + 1);
    free(ascii);
    free(value);
    return fits ? length : length + 1;
}

/* ---------- Start-up information ---------- */

typedef struct {
    uint32_t    size;
    const void *reserved, *desktop, *title;
    uint32_t    position_and_size[7];
    uint32_t    flags;                  /* says which of the other fields are in use */
    uint16_t    show_window, reserved2_size;
    const void *reserved2, *handles[3];
} StartupInfo;
_Static_assert(sizeof(StartupInfo) == 104, "STARTUPINFO");

/* No flags: nothing was asked for, and the standard handles come from GetStdHandle.
 * Microsoft's page says that reserved is NULL, but real Windows has an empty string. */
WINAPI void my_GetStartupInfoW(void *out)
{
    TRACE("GetStartupInfoW()\n");
    *(StartupInfo *)out = (StartupInfo){
        .size = sizeof(StartupInfo), .reserved = u"", .desktop = u"WinSta0\\Default",
        .title = program_path(),
    };
}

WINAPI void my_GetStartupInfoA(void *out)
{
    static char *title;
    TRACE("GetStartupInfoA()\n");
    if (!title) title = ascii_copy(program_path());
    *(StartupInfo *)out = (StartupInfo){
        .size = sizeof(StartupInfo), .reserved = "", .desktop = "WinSta0\\Default", .title = title,
    };
}
