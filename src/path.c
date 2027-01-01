#define _GNU_SOURCE
#include "path.h"

#include <dirent.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "kernel32/kernel32.h"

#define MAX_PARTS 256

typedef struct { const char *text; size_t length; } Part;

static bool is_slash(char c) { return c == '\\' || c == '/'; }

static uint32_t refuse(const char *path, const char *why, uint32_t error)
{
    fprintf(stderr, "miniwine: refused path '%s': %s\n", path, why);
    return error;
}

/* Windows treats these names as devices in every folder, whatever extension
 * follows: NUL.txt is NUL. */
static bool is_device(Part part)
{
    size_t n = 0;
    while (n < part.length && part.text[n] != '.') n++;
    while (n > 0 && part.text[n - 1] == ' ') n--;
    if (n == 3)
        return !strncasecmp(part.text, "CON", 3) || !strncasecmp(part.text, "PRN", 3) ||
               !strncasecmp(part.text, "AUX", 3) || !strncasecmp(part.text, "NUL", 3);
    return n == 4 && part.text[3] >= '1' && part.text[3] <= '9' &&
           (!strncasecmp(part.text, "COM", 3) || !strncasecmp(part.text, "LPT", 3));
}

/* Splits a path into names, resolving . and .. on the way. Windows does this on the
 * text alone, before looking at the disk. Going up from the root stays there, which
 * is what keeps every path inside drive_c. */
static uint32_t split(const char *path, Part *parts, size_t *count)
{
    const char *p = path;
    *count = 0;
    while (*p) {
        if (is_slash(*p)) { p++; continue; }
        Part part = { p, 0 };
        while (*p && !is_slash(*p)) p++;
        part.length = (size_t)(p - part.text);

        if (part.length == 1 && part.text[0] == '.') continue;
        if (part.length == 2 && part.text[0] == '.' && part.text[1] == '.') {
            if (*count) (*count)--;
            continue;
        }

        /* Windows ignores dots and spaces at the end of a path, and a single dot at
         * the end of a folder name. */
        if (!*p) {
            while (part.length && strchr(". ", part.text[part.length - 1])) part.length--;
            if (!part.length) continue;
        } else if (part.text[part.length - 1] == '.' && part.text[part.length - 2] != '.') {
            part.length--;
        }

        for (size_t i = 0; i < part.length; i++)
            if ((unsigned char)part.text[i] < 32 || strchr("<>:\"|?*", part.text[i]))
                return ERROR_INVALID_NAME;
        if (is_device(part)) return refuse(path, "devices are not supported", ERROR_NOT_SUPPORTED);
        if (*count == MAX_PARTS) return ERROR_FILENAME_EXCED_RANGE;
        parts[(*count)++] = part;
    }
    return 0;
}

/* Writes the prefix, the folder that holds drive_c, to out. */
static bool prefix_path(char out[PATH_MAX])
{
    const char *prefix = getenv("MINIWINE_PREFIX"), *home = getenv("HOME");
    int n;
    if (prefix && *prefix) n = snprintf(out, PATH_MAX, "%s", prefix);
    else if (home && *home) n = snprintf(out, PATH_MAX, "%s/.miniwine", home);
    else return false;
    return n > 0 && (size_t)n + sizeof "/drive_c" <= PATH_MAX;
}

bool drive_c_path(char out[PATH_MAX])
{
    if (!prefix_path(out)) return false;
    strcat(out, "/drive_c");
    return true;
}

/* Writes <prefix>/drive_c to out, creating it if needed. */
static void find_drive_c(char out[PATH_MAX])
{
    if (!prefix_path(out)) die("cannot tell where drive C is: set MINIWINE_PREFIX or HOME to a usable path");
    bool ok = !mkdir(out, 0777) || errno == EEXIST;
    strcat(out, "/drive_c");
    ok = ok && (!mkdir(out, 0777) || errno == EEXIST);
    if (!ok) {
        fprintf(stderr, "miniwine: cannot create %s: %s\n", out, strerror(errno));
        exit(1);
    }
}

/* Windows ignores case in file names and Linux does not. If the last name in path
 * does not exist as written, this changes it to one that differs only in case. If
 * several do, it takes the first in byte order, so that the choice never varies.
 * Only ASCII letters are matched this way. */
static void match_case(char *path)
{
    struct stat st;
    if (!lstat(path, &st)) return;

    char *slash = strrchr(path, '/'), *name = slash + 1;
    *slash = 0;
    DIR *dir = opendir(path);
    *slash = '/';
    if (!dir) return;

    char best[NAME_MAX + 1] = "";
    struct dirent *entry;
    while ((entry = readdir(dir)))
        if (!strcasecmp(entry->d_name, name) && (!*best || strcmp(entry->d_name, best) < 0))
            strcpy(best, entry->d_name);
    closedir(dir);
    if (*best) strcpy(name, best);      /* the same length, so it fits */
}

uint32_t linux_path(const char *windows_path, bool folder_ok, char out[PATH_MAX])
{
    const char *p = windows_path;
    if (!*p) return ERROR_PATH_NOT_FOUND;
    if (is_slash(p[0]) && is_slash(p[1]))
        return refuse(p, "network and device paths are not supported", ERROR_NOT_SUPPORTED);
    if (((p[0] | 32) >= 'a' && (p[0] | 32) <= 'z') && p[1] == ':') {
        if ((p[0] | 32) != 'c') return refuse(p, "only drive C exists", ERROR_PATH_NOT_FOUND);
        p += 2;
    }

    bool ends_in_slash = *p && is_slash(p[strlen(p) - 1]);
    if (ends_in_slash && !folder_ok) return ERROR_PATH_NOT_FOUND;

    Part parts[MAX_PARTS];
    size_t count;
    uint32_t error = split(p, parts, &count);
    if (error) return error;

    find_drive_c(out);
    size_t used = strlen(out);
    for (size_t i = 0; i < count; i++) {
        struct stat st;
        if (parts[i].length > NAME_MAX || used + parts[i].length + 3 > PATH_MAX)
            return ERROR_FILENAME_EXCED_RANGE;      /* 3: two slashes and the zero */
        out[used++] = '/';
        memcpy(out + used, parts[i].text, parts[i].length);
        used += parts[i].length;
        out[used] = 0;
        match_case(out);
        if (i + 1 < count && (stat(out, &st) || !S_ISDIR(st.st_mode))) return ERROR_PATH_NOT_FOUND;
    }
    if (ends_in_slash) strcpy(out + used, "/");
    return 0;
}
