/* Files, as C programs see them. */
#define _GNU_SOURCE
#include "msvcrt/msvcrt.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "kernel32/kernel32.h"
#include "path.h"
#include "thread.h"

/* What a FILE * points to. Programs find stdout as the second item in an array of these,
 * so the size must be right. Old programs also read count, to take characters straight
 * from the buffer. It is always 0, so they have to call us. */
struct CrtFile {
    char   *next;
    int32_t count;
    char   *base;
    int32_t flag, file, character, size;
    char   *temporary_name;
};
_Static_assert(sizeof(CrtFile) == 48, "FILE");

#define MAX_FILES 512
static CrtFile files[MAX_FILES];

/* What we know about each, kept apart so that programs cannot reach it. */
typedef struct {
    FILE *linux_file;                   /* NULL if it is not open */
    bool text;                          /* turns \n into \r\n, and back */
    bool ended;                         /* Ctrl+Z was read from a text file */
} Stream;
static Stream streams[MAX_FILES];

static void open_standard_files(void)
{
    static bool done;
    if (done) return;
    done = true;
    streams[0] = (Stream){ stdin, true, false };
    streams[1] = (Stream){ stdout, true, false };
    streams[2] = (Stream){ stderr, true, false };
}

static Stream *find_stream(const CrtFile *file, const char *function)
{
    open_standard_files();
    uint64_t offset = (uint64_t)file - (uint64_t)files;
    if (offset < sizeof files && offset % sizeof *files == 0 && streams[offset / sizeof *files].linux_file)
        return &streams[offset / sizeof *files];
    fprintf(stderr, "miniwine: %s: %p is not an open file\n", function, (const void *)file);
    exit(1);
}

WINAPI CrtFile *my___iob_func(void) { return files; }

/* ---------- Opening and closing ---------- */

WINAPI CrtFile *my_fopen(const char *name, const char *mode)
{
    TRACE("fopen(%s, %s)\n", name, mode);
    open_standard_files();
    char linux_mode[8] = { mode[0] }, path[PATH_MAX];
    bool text = !(my__fmode & 0x8000);  /* _O_BINARY */
    bool ok = mode[0] && strchr("rwa", mode[0]);
    for (const char *p = mode + 1; ok && *p; p++) {
        if (*p == '+') linux_mode[1] = '+';
        else if (*p == 't') text = true;
        else if (*p == 'b') text = false;
        else ok = false;
    }
    if (!ok) {
        fprintf(stderr, "miniwine: fopen: the mode '%s' is not supported\n", mode);
        set_errno(CRT_EINVAL);
        return NULL;
    }

    if (!path_from_a(name, false, path)) {
        set_errno_from_windows(current_teb()->last_error);
        return NULL;
    }
    struct stat st;
    if (!stat(path, &st) && S_ISDIR(st.st_mode)) {  /* Linux would open it for reading */
        set_errno(CRT_EACCES);
        return NULL;
    }
    int slot = 3;
    while (slot < MAX_FILES && streams[slot].linux_file) slot++;
    if (slot == MAX_FILES) {
        set_errno(CRT_EMFILE);
        return NULL;
    }
    strcat(linux_mode, "e");            /* closed if the loader ever starts a program */
    FILE *f = fopen(path, linux_mode);
    if (!f) {
        set_errno_from_linux(errno);
        return NULL;
    }
    streams[slot] = (Stream){ f, text, false };
    return &files[slot];
}

/* Returns 0, or -1 with the program's errno set. */
static int32_t result(int linux_result)
{
    if (!linux_result) return 0;
    set_errno_from_linux(errno);
    return -1;
}

WINAPI int32_t my_fclose(CrtFile *file)
{
    TRACE("fclose(%p)\n", (void *)file);
    Stream *s = find_stream(file, "fclose");
    FILE *f = s->linux_file;
    s->linux_file = NULL;
    /* As in CloseHandle, descriptors 0 to 2 stay open. */
    return result(file < files + 3 ? fflush(f) : fclose(f));
}

WINAPI int32_t my_fflush(CrtFile *file)
{
    TRACE("fflush(%p)\n", (void *)file);
    return result(fflush(file ? find_stream(file, "fflush")->linux_file : NULL));
}

WINAPI int32_t my_setvbuf(CrtFile *file, char *buf, int32_t mode, uint64_t size)
{
    TRACE("setvbuf(%p, mode=0x%x, %llu)\n", (void *)file, mode, (unsigned long long)size);
    (void)buf;                          /* we always use a buffer of our own */
    Stream *s = find_stream(file, "setvbuf");
    bool none = mode == 4;              /* _IONBF; 0 and 0x40 both mean a full buffer */
    if ((mode && mode != 0x40 && !none) || (!none && (size < 2 || size > INT32_MAX))) {
        set_errno(CRT_EINVAL);
        return -1;
    }
    return result(setvbuf(s->linux_file, NULL, none ? _IONBF : _IOFBF, none ? 0 : size));
}

/* ---------- Writing ---------- */

static void write_char(void *to, char c)
{
    Stream *s = to;
    if (c == '\n' && s->text) putc('\r', s->linux_file);
    putc(c, s->linux_file);
}

/* After writing, returns value, or -1 if the file has had an error. */
static int32_t written(Stream *s, int32_t value)
{
    if (!ferror(s->linux_file)) return value;
    set_errno_from_linux(errno);
    return -1;
}

WINAPI int32_t my_fputc(int32_t c, CrtFile *file)
{
    Stream *s = find_stream(file, "fputc");
    write_char(s, (char)c);
    return written(s, (unsigned char)c);
}

WINAPI int32_t my_putchar(int32_t c) { return my_fputc(c, &files[1]); }

WINAPI int32_t my_fputs(const char *text, CrtFile *file)
{
    Stream *s = find_stream(file, "fputs");
    while (*text) write_char(s, *text++);
    return written(s, 0);
}

/* Returns how many whole items were written. */
WINAPI uint64_t my_fwrite(const void *from, uint64_t size, uint64_t count, CrtFile *file)
{
    TRACE("fwrite(%llu x %llu, %p)\n", (unsigned long long)size, (unsigned long long)count, (void *)file);
    Stream *s = find_stream(file, "fwrite");
    const char *p = from;
    if (!size) return 0;
    for (uint64_t i = 0; i < count; i++) {
        for (uint64_t k = 0; k < size; k++) write_char(s, *p++);
        if (written(s, 0)) return i;
    }
    return count;
}

WINAPI int32_t my_puts(const char *text)
{
    TRACE("puts(%s)\n", text);
    int32_t n = my_fputs(text, &files[1]);
    return n < 0 ? n : my_putchar('\n') < 0 ? -1 : 0;
}

WINAPI int32_t my_vfprintf(CrtFile *file, const char *text, __builtin_ms_va_list args)
{
    Stream *s = find_stream(file, "printf");
    return written(s, format(write_char, s, text, args));
}

WINAPI int32_t my_fprintf(CrtFile *file, const char *text, ...)
{
    __builtin_ms_va_list args;
    __builtin_ms_va_start(args, text);
    int32_t n = my_vfprintf(file, text, args);
    __builtin_ms_va_end(args);
    return n;
}

WINAPI int32_t my_printf(const char *text, ...)
{
    __builtin_ms_va_list args;
    __builtin_ms_va_start(args, text);
    int32_t n = my_vfprintf(&files[1], text, args);
    __builtin_ms_va_end(args);
    return n;
}

/* ---------- Reading ---------- */

static int read_char(Stream *s)
{
    if (s->ended) return EOF;
    int c = getc(s->linux_file);
    if (!s->text) return c;
    if (c == 0x1A) {                    /* Ctrl+Z, the end of a text file since DOS */
        s->ended = true;
        return EOF;
    }
    if (c == '\r') {
        int next = getc(s->linux_file);
        if (next == '\n') return next;
        if (next != EOF) ungetc(next, s->linux_file);
    }
    return c;
}

WINAPI char *my_fgets(char *buf, int32_t size, CrtFile *file)
{
    Stream *s = find_stream(file, "fgets");
    if (!buf || size <= 0) {
        set_errno(CRT_EINVAL);
        return NULL;
    }
    int32_t n = 0;
    while (n < size - 1) {
        int c = read_char(s);
        if (c == EOF) {
            if (ferror(s->linux_file)) set_errno_from_linux(errno);
            if (!n || ferror(s->linux_file)) return NULL;
            break;
        }
        buf[n++] = (char)c;
        if (c == '\n') break;
    }
    buf[n] = 0;
    return buf;
}

WINAPI int32_t my_remove(const char *name)
{
    TRACE("remove(%s)\n", name);
    if (my_DeleteFileA(name)) return 0;
    set_errno_from_windows(current_teb()->last_error);
    return -1;
}
