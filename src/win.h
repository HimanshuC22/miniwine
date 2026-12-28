/* Things every part of miniwine needs: the Windows calling convention, logging
 * and a way to stop with an error. */
#ifndef MINIWINE_WIN_H
#define MINIWINE_WIN_H

#include <stdint.h>
#include <stdio.h>

/* Windows passes arguments in rcx, rdx, r8, r9. Linux uses rdi, rsi, rdx, rcx.
 * This tells GCC/Clang to use the Windows rules for a function. */
#define WINAPI __attribute__((ms_abi))

extern int trace;               /* set MINIWINE_TRACE=1 to log every call */
#define TRACE(...) do { if (trace) fprintf(stderr, "[trace] " __VA_ARGS__); } while (0)

_Noreturn void die(const char *msg);

#endif
