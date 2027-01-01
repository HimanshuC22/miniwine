#define _GNU_SOURCE
#include "startup.h"

#include <stdlib.h>
#include <string.h>

#include "path.h"
#include "text.h"
#include "win.h"

static uint16_t *line, *path;
static bool invented;

/* ---------- Joining arguments ---------- */

static char *add(char *out, char c, size_t count)
{
    memset(out, c, count);
    return out + count;
}

/* Backslashes are ordinary characters, unless a quote follows them. Then each pair
 * means one backslash, and one left over makes the quote an ordinary character. */
static char *add_argument(char *out, const char *arg)
{
    if (*arg && !strpbrk(arg, " \t\"")) return stpcpy(out, arg);
    *out++ = '"';
    for (;;) {
        size_t backslashes = strspn(arg, "\\");
        arg += backslashes;
        if (!*arg) {
            out = add(out, '\\', 2 * backslashes);      /* our closing quote follows */
            break;
        }
        if (*arg == '"') out = add(out, '\\', 2 * backslashes + 1);
        else out = add(out, '\\', backslashes);
        *out++ = *arg++;
    }
    *out++ = '"';
    return out;
}

char *join_arguments(const char *program, const char *const *args)
{
    /* At worst every character doubles, with two quotes and a space around them. */
    size_t size = strlen(program) + 3;
    for (size_t i = 0; args[i]; i++) size += 2 * strlen(args[i]) + 3;
    char *joined = malloc(size);
    if (!joined) die("out of memory");

    /* The program name follows simpler rules: a quote ends it, whatever is before. */
    bool quote = strpbrk(program, " \t") != NULL;
    char *out = joined;
    if (quote) *out++ = '"';
    out = stpcpy(out, program);
    if (quote) *out++ = '"';
    for (size_t i = 0; args[i]; i++) {
        *out++ = ' ';
        out = add_argument(out, args[i]);
    }
    *out = 0;
    return joined;
}

/* ---------- The program's own path ---------- */

static char *windows_path(const char *exe)
{
    char full[PATH_MAX], drive[PATH_MAX], real_drive[PATH_MAX];
    if (!realpath(exe, full)) die("cannot find the full path of the .exe");

    const char *inside = strrchr(full, '/');        /* just the name, if outside C: */
    invented = true;
    if (drive_c_path(drive) && realpath(drive, real_drive)) {
        size_t n = strlen(real_drive);
        if (!strncmp(full, real_drive, n) && full[n] == '/') {
            inside = full + n;
            invented = false;
        }
    }

    char *result;
    if (asprintf(&result, "C:%s", inside) < 0) die("out of memory");
    for (char *p = result + 2; *p; p++) {
        if (*p == '/') *p = '\\';
        else if ((unsigned char)*p < 32 || strchr("<>:\"|?*\\", *p))
            die("the .exe's path has a character that Windows does not allow");
    }
    return result;
}

void setup_startup(const char *exe, char **args)
{
    char *program = windows_path(exe);
    char *joined = join_arguments(program, (const char *const *)args);
    path = utf8_to_utf16(program);
    line = utf8_to_utf16(joined);
    if (!path || !line) die("the .exe's path or an argument is not valid UTF-8");
    TRACE("command line: %s\n", joined);
    free(program);
    free(joined);
}

const uint16_t *command_line(void) { return line; }
const uint16_t *program_path(void) { return path; }
bool program_path_is_invented(void) { return invented; }
