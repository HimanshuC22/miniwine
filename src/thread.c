#define _GNU_SOURCE
#include "thread.h"

#include <asm/prctl.h>
#include <pthread.h>
#include <stddef.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>

#include "pe.h"

/* Compiled programs contain these offsets as plain numbers, so a mistake here
 * would silently hand them the wrong field. */
_Static_assert(offsetof(Peb, image_base) == 0x10, "PEB image base");
_Static_assert(offsetof(Teb, stack_base) == 0x08, "TEB stack base");
_Static_assert(offsetof(Teb, stack_limit) == 0x10, "TEB stack limit");
_Static_assert(offsetof(Teb, self) == 0x30, "TEB self");
_Static_assert(offsetof(Teb, process_id) == 0x40, "TEB process ID");
_Static_assert(offsetof(Teb, thread_id) == 0x48, "TEB thread ID");
_Static_assert(offsetof(Teb, tls_array) == 0x58, "TEB TLS array");
_Static_assert(offsetof(Teb, peb) == 0x60, "TEB PEB pointer");
_Static_assert(offsetof(Teb, last_error) == 0x68, "TEB last error");

/* The real blocks are larger than our structures. Whole zeroed pages mean that
 * reading a field we do not fill gives zero instead of unrelated memory. */
#define TEB_SIZE 0x2000
#define PEB_SIZE 0x1000

static void *zeroed_pages(size_t size)
{
    void *p = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) die("cannot reserve memory");
    return p;
}

void setup_thread(void *image_base)
{
    Peb *peb = zeroed_pages(PEB_SIZE);
    peb->image_base = image_base;

    pthread_attr_t attr;
    void *stack_low;
    size_t stack_size;
    if (pthread_getattr_np(pthread_self(), &attr) ||
        pthread_attr_getstack(&attr, &stack_low, &stack_size))
        die("cannot find the stack");
    pthread_attr_destroy(&attr);

    Teb *teb = zeroed_pages(TEB_SIZE);
    teb->stack_base = (uint8_t *)stack_low + stack_size;
    teb->stack_limit = stack_low;
    teb->self = teb;
    teb->process_id = (uint64_t)getpid();
    teb->thread_id = (uint64_t)gettid();
    teb->tls_array = tls_blocks();
    teb->peb = peb;

    /* glibc keeps its own thread data behind fs, so gs is free for us. */
    if (syscall(SYS_arch_prctl, ARCH_SET_GS, teb)) die("cannot set the gs register");
    TRACE("thread block at %p, stack %p to %p\n", (void *)teb, teb->stack_limit, teb->stack_base);
}
