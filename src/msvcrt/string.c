/* Errors, text, memory and the locale. */
#include "msvcrt/msvcrt.h"

#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "kernel32/kernel32.h"
#include "text.h"

/* ---------- errno ---------- */

static int32_t crt_errno;               /* the program's own, separate from ours */

WINAPI int32_t *my__errno(void) { return &crt_errno; }

void set_errno(int crt_error) { crt_errno = crt_error; }

void set_errno_from_linux(int error)
{
    switch (error) {
    case ENAMETOOLONG: set_errno(38); return;
    case ENOTEMPTY:    set_errno(41); return;
    case EILSEQ:       set_errno(42); return;
    }
    if (error >= 1 && error <= 34) {    /* these numbers are the same in both */
        set_errno(error);
        return;
    }
    fprintf(stderr, "miniwine: warning: no msvcrt error for Linux error %d (%s)\n", error, strerror(error));
    set_errno(CRT_EINVAL);
}

void set_errno_from_windows(uint32_t error)
{
    switch (error) {
    case ERROR_FILE_NOT_FOUND:
    case ERROR_PATH_NOT_FOUND:
    case ERROR_FILENAME_EXCED_RANGE: set_errno(CRT_ENOENT); return;
    case ERROR_TOO_MANY_OPEN_FILES:  set_errno(CRT_EMFILE); return;
    case ERROR_ACCESS_DENIED:        set_errno(CRT_EACCES); return;
    case ERROR_INVALID_HANDLE:       set_errno(CRT_EBADF);  return;
    case ERROR_NOT_ENOUGH_MEMORY:    set_errno(CRT_ENOMEM); return;
    case ERROR_FILE_EXISTS:
    case ERROR_ALREADY_EXISTS:       set_errno(CRT_EEXIST); return;
    case ERROR_DISK_FULL:            set_errno(CRT_ENOSPC); return;
    }
    set_errno(CRT_EINVAL);
}

WINAPI const char *my_strerror(int32_t error)
{
    static const char *const messages[] = {
        "No error", "Operation not permitted", "No such file or directory", "No such process",
        "Interrupted function call", "Input/output error", "No such device or address",
        "Arg list too long", "Exec format error", "Bad file descriptor", "No child processes",
        "Resource temporarily unavailable", "Not enough space", "Permission denied", "Bad address",
        "Unknown error", "Resource device", "File exists", "Improper link", "No such device",
        "Not a directory", "Is a directory", "Invalid argument", "Too many open files in system",
        "Too many open files", "Inappropriate I/O control operation", "Unknown error",
        "File too large", "No space left on device", "Invalid seek", "Read-only file system",
        "Too many links", "Broken pipe", "Domain error", "Result too large", "Unknown error",
        "Resource deadlock avoided", "Unknown error", "Filename too long", "No locks available",
        "Function not implemented", "Directory not empty", "Illegal byte sequence",
    };
    return error >= 0 && error < (int)(sizeof messages / sizeof *messages) ? messages[error] : "Unknown error";
}

/* ---------- Text and memory ---------- */

WINAPI uint64_t my_strlen(const char *text) { return strlen(text); }
WINAPI uint64_t my_wcslen(const uint16_t *text) { return utf16_length(text); }

WINAPI int32_t my_strncmp(const char *a, const char *b, uint64_t n)
{
    int order = strncmp(a, b, n);
    return (order > 0) - (order < 0);
}

WINAPI void *my_memcpy(void *to, const void *from, uint64_t n) { return memcpy(to, from, n); }

WINAPI void *my_malloc(uint64_t size)
{
    void *block = malloc(size);
    TRACE("malloc(%llu) = %p\n", (unsigned long long)size, block);
    if (!block) set_errno(CRT_ENOMEM);
    return block;
}

WINAPI void *my_calloc(uint64_t count, uint64_t size)
{
    void *block = calloc(count, size);
    TRACE("calloc(%llu, %llu) = %p\n", (unsigned long long)count, (unsigned long long)size, block);
    if (!block) set_errno(CRT_ENOMEM);
    return block;
}

WINAPI void my_free(void *block)
{
    TRACE("free(%p)\n", block);
    free(block);
}

/* ---------- The locale ---------- */

/* Every C program starts in the "C" locale, and we have no setlocale to change it. */
WINAPI void *my_localeconv(void)
{
    static struct {
        const char *decimal_point, *other_text[9];
        char numbers[8];
        const uint16_t *wide_decimal_point, *other_wide[7];
    } conv = {
        ".", { "", "", "", "", "", "", "", "", "" },
        { CHAR_MAX, CHAR_MAX, CHAR_MAX, CHAR_MAX, CHAR_MAX, CHAR_MAX, CHAR_MAX, CHAR_MAX },
        u".", { u"", u"", u"", u"", u"", u"", u"" },
    };
    return &conv;
}

WINAPI uint32_t my____lc_codepage_func(void) { return 0; }      /* none: plain bytes */
WINAPI int32_t my____mb_cur_max_func(void) { return 1; }        /* one byte a character */
