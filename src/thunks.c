/* The program calls an imported function through a bare address, with nothing to
 * say which function it wanted. So each missing function gets its own few
 * instructions, which record the name and then jump to one shared handler. */
#define _GNU_SOURCE
#include "thunks.h"

#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

#include "win.h"

#define PAGE_SIZE  4096
#define THUNK_SIZE 32

static uint8_t *page;           /* the page being filled, or NULL */
static size_t used;             /* bytes of it already used */

/* The thunk jumps here rather than calling, so this looks to the CPU as if the
 * .exe had called it directly, with the name as its first argument. */
static WINAPI _Noreturn void missing_function_called(const char *full_name)
{
    fprintf(stderr, "miniwine: the program called %s, which is not implemented\n", full_name);
    exit(1);
}

void seal_thunks(void)
{
    if (page && mprotect(page, PAGE_SIZE, PROT_READ | PROT_EXEC))
        die("cannot set memory permissions");
    page = NULL;
}

void *make_missing_thunk(const char *dll, const char *name)
{
    /* Our own copy, because the program could overwrite the one in its image. */
    char *full_name;
    if (asprintf(&full_name, "%s!%s", dll, name) < 0) die("out of memory");

    if (page && used + THUNK_SIZE > PAGE_SIZE) seal_thunks();
    if (!page) {
        page = mmap(NULL, PAGE_SIZE, PROT_READ | PROT_WRITE,
                    MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (page == MAP_FAILED) die("cannot reserve memory");
        used = 0;
    }

    uint8_t *thunk = page + used;
    used += THUNK_SIZE;

    uint64_t name_address = (uint64_t)full_name;
    uint64_t handler_address = (uint64_t)missing_function_called;
    memcpy(thunk, "\x48\xb9", 2);               /* mov rcx, name (first argument) */
    memcpy(thunk + 2, &name_address, 8);
    memcpy(thunk + 10, "\x48\xb8", 2);          /* mov rax, handler */
    memcpy(thunk + 12, &handler_address, 8);
    memcpy(thunk + 20, "\xff\xe0", 2);          /* jmp rax */
    return thunk;
}
