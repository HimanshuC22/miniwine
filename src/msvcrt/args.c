#include "msvcrt/msvcrt.h"

#include <stdlib.h>
#include <string.h>

/* The reverse of join_arguments in startup.c. */
char **split_command_line(const char *line, int *count)
{
    /* Arguments are never longer than the line, and need at least a character each. */
    size_t length = strlen(line);
    char **args = malloc((length + 2) * sizeof *args), *out = malloc(2 * length + 2);
    if (!args || !out) die("out of memory");
    int n = 0;

    /* The program name: a quote only switches whether a space ends it. */
    bool quoted = false;
    args[n++] = out;
    for (; *line && (quoted || (*line != ' ' && *line != '\t')); line++) {
        if (*line == '"') quoted = !quoted;
        else *out++ = *line;
    }
    *out++ = 0;

    for (;;) {
        line += strspn(line, " \t");
        if (!*line) break;
        args[n++] = out;
        quoted = false;
        while (*line && (quoted || (*line != ' ' && *line != '\t'))) {
            size_t backslashes = strspn(line, "\\");
            line += backslashes;
            if (*line == '"') {
                memset(out, '\\', backslashes / 2);
                out += backslashes / 2;
                if (backslashes % 2) {
                    *out++ = *line++;
                } else if (quoted && line[1] == '"') {
                    *out++ = '"';           /* two quotes inside quotes mean one */
                    line += 2;
                } else {
                    quoted = !quoted;
                    line++;
                }
            } else if (backslashes) {
                memset(out, '\\', backslashes);
                out += backslashes;
            } else {
                *out++ = *line++;
            }
        }
        *out++ = 0;
    }
    args[n] = NULL;
    *count = n;
    return args;
}
