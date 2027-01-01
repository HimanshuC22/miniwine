/* Linux-side tests for text and path conversion, the heap and joining arguments. These take untrusted input, so
 * `make asan` runs them too. */
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "kernel32/kernel32.h"
#include "../quoting_cases.h"
#include "msvcrt/msvcrt.h"
#include "path.h"
#include "startup.h"
#include "text.h"

int trace;
_Noreturn void die(const char *msg) { fprintf(stderr, "miniwine: %s\n", msg); exit(1); }

static int failed;
static void report(int ok, const char *what);

typedef struct { char text[400]; size_t used; } Buffer;
static void add_char(void *to, char c)
{
    Buffer *b = to;
    if (b->used < sizeof b->text - 1) b->text[b->used++] = c;
}

/* WINAPI, so that the arguments arrive as they would from a .exe. */
static WINAPI void formats(const char *want, const char *text, ...)
{
    Buffer b = { "", 0 };
    __builtin_ms_va_list args;
    __builtin_ms_va_start(args, text);
    int n = format(add_char, &b, text, args);
    __builtin_ms_va_end(args);
    report(!strcmp(b.text, want) && n == (int)strlen(want), text);
    if (strcmp(b.text, want)) printf("      got '%s', expected '%s'\n", b.text, want);
}
static void report(int ok, const char *what)
{
    printf("%s  %s\n", ok ? "PASS" : "FAIL", what);
    failed += !ok;
}

static void text(const char *what, const uint16_t *in, size_t size, const char *want)
{
    char *out = malloc(size);           /* exact size, so asan sees any overrun */
    bool ok = utf16_to_utf8(in, out, size);
    report(want ? ok && !strcmp(out, want) : !ok, what);
    free(out);
}

/* Paths are given as they follow drive_c. An error is expected if want is NULL. */
static void path(const char *in, const char *want, uint32_t error)
{
    char out[PATH_MAX], full[PATH_MAX], what[400];
    snprintf(what, sizeof what, "path '%.60s'", in);
    uint32_t got = linux_path(in, true, out);
    snprintf(full, sizeof full, "%s/drive_c%s", getenv("MINIWINE_PREFIX"), want ? want : "");
    bool ok = want ? !got && !strcmp(out, full) : got == error;
    report(ok, what);
    if (!ok) printf("      got error %u, path %s\n", got, got ? "-" : out);
}

int main(void)
{
    text("plain text", u"abc", 4, "abc");
    text("empty text", u"", 1, "");
    text("two and three bytes", u"\u00e9\u20ac", 6, "\u00e9\u20ac");
    text("surrogate pair", u"\U0001F600", 5, "\U0001F600");
    text("output one byte too small", u"abc", 3, NULL);
    text("surrogate pair does not fit", u"\U0001F600", 4, NULL);
    text("high surrogate at the end", (uint16_t[]){ 0xD83D, 0 }, 16, NULL);
    text("high surrogate then a letter", (uint16_t[]){ 0xD83D, 'a', 0 }, 16, NULL);
    text("low surrogate alone", (uint16_t[]){ 0xDE00, 'a', 0 }, 16, NULL);

    path("C:\\", "/", 0);
    char *root = getenv("MINIWINE_PREFIX"), name[PATH_MAX];
    const char *folders[] = { "Dir", "Dir/Sub", "same", "SAME" };
    for (int i = 0; i < 4; i++) {
        snprintf(name, sizeof name, "%s/drive_c/%s", root, folders[i]);
        if (mkdir(name, 0777)) { perror(name); return 1; }
    }

    path("C:\\Dir\\a.txt", "/Dir/a.txt", 0);
    path("c:/Dir/a.txt", "/Dir/a.txt", 0);
    path("dir\\SUB\\New.txt", "/Dir/Sub/New.txt", 0);
    path("\\Dir", "/Dir", 0);
    path("C:Dir", "/Dir", 0);
    path("C:\\\\Dir\\.\\\\Sub\\", "/Dir/Sub/", 0);
    path("same\\x", "/same/x", 0);              /* an exact match wins */
    path("SAME\\x", "/SAME/x", 0);
    path("Same\\x", "/SAME/x", 0);              /* otherwise the first in order */
    path("Dir\\..\\..\\..\\x", "/x", 0);
    path("nothing\\..\\x", "/x", 0);            /* .. is resolved by text alone */
    path("x. . ", "/x", 0);
    path("Dir.\\x", "/Dir/x", 0);
    path("conx", "/conx", 0);
    path("com0", "/com0", 0);

    path("", NULL, ERROR_PATH_NOT_FOUND);
    path("nothing\\x", NULL, ERROR_PATH_NOT_FOUND);
    path("D:\\x", NULL, ERROR_PATH_NOT_FOUND);
    path("\\\\server\\share", NULL, ERROR_NOT_SUPPORTED);
    path("//server/share", NULL, ERROR_NOT_SUPPORTED);
    path("\\\\?\\C:\\x", NULL, ERROR_NOT_SUPPORTED);
    path("CON", NULL, ERROR_NOT_SUPPORTED);
    path("Dir\\Lpt9.tar.gz", NULL, ERROR_NOT_SUPPORTED);
    path("nul .txt", NULL, ERROR_NOT_SUPPORTED);
    path("a.txt:stream", NULL, ERROR_INVALID_NAME);
    path("a?b", NULL, ERROR_INVALID_NAME);
    path("a\nb", NULL, ERROR_INVALID_NAME);

    char out[PATH_MAX];
    report(linux_path("Dir\\", false, out) == ERROR_PATH_NOT_FOUND, "a file name cannot end in a slash");

    static char big[3 * PATH_MAX];
    memset(big, 'a', sizeof big - 1);
    report(linux_path(big, true, out) == ERROR_FILENAME_EXCED_RANGE, "one very long name");
    for (size_t i = 0; i < sizeof big - 1; i += 2) big[i] = '\\';
    big[0] = 'a';
    report(linux_path(big, true, out) == ERROR_FILENAME_EXCED_RANGE, "very many folders");

    /* Under asan, this finds any write outside the blocks we hand out. */
    void *heap = my_GetProcessHeap();
    char *p = my_HeapAlloc(heap, 0, 10);
    memset(p, 'x', 10);
    p = my_HeapReAlloc(heap, 8, p, 100);
    report(p && p[9] == 'x' && !p[10] && !p[99], "heap block grows and is zeroed");
    p = my_HeapReAlloc(heap, 0, p, 3);
    report(my_HeapSize(heap, 0, p) == 3 && my_HeapFree(heap, 0, p), "heap block shrinks");

    static const char *good[] = { "", "abc", "\u00e9\u20ac", "\U0001F600x", "\U0010FFFF" };
    for (int i = 0; i < 5; i++) {
        uint16_t *wide = utf8_to_utf16(good[i]);
        report(wide && utf16_to_utf8(wide, out, sizeof out) && !strcmp(out, good[i]), "text there and back");
        free(wide);
    }
    static const char *bad[] = { "\x80", "\xC3", "\xE2\x82", "a\xC0\x80", "\xED\xA0\x80",
                                 "\xF4\x90\x80\x80", "\xFF", "\xC3(" };
    for (int i = 0; i < 8; i++) report(!utf8_to_utf16(bad[i]), "invalid UTF-8 is refused");

    for (size_t i = 0; i < QUOTING_CASES; i++) {
        char *joined = join_arguments("C:\\my app.exe", quoting_cases[i].args);
        report(!strncmp(joined, "\"C:\\my app.exe\" ", 16) &&
               !strcmp(joined + 16, quoting_cases[i].joined), quoting_cases[i].joined);
        free(joined);
    }

    for (size_t i = 0; i < QUOTING_CASES; i++) {
        char *joined = join_arguments("C:\\my app.exe", quoting_cases[i].args);
        int count, same = 1;
        char **split = split_command_line(joined, &count);
        same = !strcmp(split[0], "C:\\my app.exe") && !split[count];
        for (int k = 1; same && k < count; k++)
            same = quoting_cases[i].args[k - 1] && !strcmp(split[k], quoting_cases[i].args[k - 1]);
        report(same && !quoting_cases[i].args[count - 1], "arguments split back the same");
        free(joined);
        free(split[0]);
        free(split);
    }

    formats("-42|00042|  007|ff", "%d|%05d|%5.3d|%x", -42, 42, 7, 255);
    formats("-1 9000000000", "%ld %lld", 0x1FFFFFFFFll, 9000000000ll);
    formats("1.500 a (null)", "%.3f %c %s", 1.5, 'a', NULL);
    formats("0.1|10.0|0|1|0.000", "%.1f|%.1f|%.0f|%.0f|%.3f", 0.06, 9.96, 0.4, 0.5, 0.0004);
    formats("   ab|ab   ", "%*s|%-*s", 5, "ab", 5, "ab");
    /* The sixth and later arguments come from the stack. */
    formats("1 2 3.0 4 5.0 6 7", "%d %d %.1f %d %.1f %d %d", 1, 2, 3.0, 4, 5.0, 6, 7);

    return failed != 0;
}
