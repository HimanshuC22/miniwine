/* Starting and ending an ordinary C program. */
#define _GNU_SOURCE
#include "msvcrt/msvcrt.h"

#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "kernel32/kernel32.h"
#include "startup.h"
#include "text.h"

int32_t my__fmode, my__commode;
char **my___initenv;

WINAPI int32_t my___getmainargs(int32_t *argc, char ***argv, char ***env, int32_t wildcards, void *info)
{
    (void)info;
    TRACE("__getmainargs()\n");
    char *line = ascii_copy(command_line());
    int count;
    char **args = split_command_line(line, &count);
    free(line);
    if (wildcards)
        for (int i = 1; i < count; i++)
            if (strpbrk(args[i], "*?"))
                fprintf(stderr, "miniwine: warning: wildcards are not expanded: %s\n", args[i]);

    /* A copy, because the program may change its own list. */
    size_t n = 0;
    while (environ[n]) n++;
    char **copy = malloc((n + 1) * sizeof *copy);
    if (!copy) die("out of memory");
    memcpy(copy, environ, (n + 1) * sizeof *copy);

    *argc = count;
    *argv = args;
    *env = my___initenv = copy;
    return 0;
}

/* Says whether this is a console or a window program. We only run the first. */
WINAPI void my___set_app_type(int32_t type) { TRACE("__set_app_type(%d)\n", type); }

/* The handler is for errors in functions such as sqrt, which we do not have yet. */
WINAPI void my___setusermatherr(void *handler) { TRACE("__setusermatherr(%p)\n", handler); }

/* Runs a table of functions. Entries may be NULL. */
WINAPI void my__initterm(Callback *start, Callback *end)
{
    TRACE("_initterm(%p, %p)\n", (void *)start, (void *)end);
    for (; start < end; start++)
        if (*start) (*start)();
}

WINAPI void my__amsg_exit(int32_t number)
{
    fprintf(stderr, "miniwine: the C runtime could not start the program: error %d\n", number);
    my_ExitProcess(255);
}

/* ---------- Ending ---------- */

static Callback *at_exit;
static size_t at_exit_count;

WINAPI int32_t my_atexit(Callback function)
{
    TRACE("atexit(%p)\n", (void *)function);
    Callback *bigger = realloc(at_exit, (at_exit_count + 1) * sizeof *bigger);
    if (!bigger) return 1;
    at_exit = bigger;
    at_exit[at_exit_count++] = function;
    return 0;
}

WINAPI void my__cexit(void)
{
    TRACE("_cexit()\n");
    /* Last one first. Each is removed before it runs, in case it calls exit. */
    while (at_exit_count) at_exit[--at_exit_count]();
    fflush(NULL);
}

WINAPI void my_exit(int32_t code)
{
    TRACE("exit(%d)\n", code);
    my__cexit();
    my_ExitProcess((uint32_t)code);
}

/* ---------- Signals ---------- */

enum { WIN_SIGABRT = 22 };
typedef void (WINAPI *SignalHandler)(int32_t number);
static void *handlers[23];              /* NULL is SIG_DFL, and 1 is SIG_IGN */

/* We never raise a signal, except for SIGABRT in abort. */
WINAPI void *my_signal(int32_t number, void *handler)
{
    TRACE("signal(%d, %p)\n", number, handler);
    static const int known[] = { 2, 4, 8, 11, 15, 21, WIN_SIGABRT };
    for (size_t i = 0; i < sizeof known / sizeof *known; i++) {
        if (known[i] != number) continue;
        if ((uint64_t)handler > 1 && number != WIN_SIGABRT)
            fprintf(stderr, "miniwine: warning: the handler for signal %d will never be called\n", number);
        void *old = handlers[number];
        handlers[number] = handler;
        return old;
    }
    set_errno(CRT_EINVAL);
    return (void *)-1;                  /* SIG_ERR */
}

WINAPI void my_abort(void)
{
    TRACE("abort()\n");
    void *handler = handlers[WIN_SIGABRT];
    handlers[WIN_SIGABRT] = NULL;
    if ((uint64_t)handler > 1) ((SignalHandler)handler)(WIN_SIGABRT);
    fprintf(stderr, "miniwine: the program called abort\n");
    _exit(3);                           /* as documented, buffered output is lost */
}

/* ---------- Locks ---------- */

/* These keep threads apart inside the runtime. With one thread there is nobody to keep
 * out, so this only checks that the calls match. */
static int locks[64];

WINAPI void my__lock(int32_t number)
{
    if (number < 0 || number >= 64) die("_lock: no such lock");
    locks[number]++;
}

WINAPI void my__unlock(int32_t number)
{
    if (number < 0 || number >= 64 || !locks[number]) die("_unlock: that lock is not held");
    locks[number]--;
}
