/* The per-thread and per-process blocks that Windows code reads directly. */
#ifndef MINIWINE_THREAD_H
#define MINIWINE_THREAD_H

#include "win.h"

/* Process block. Only the fields we fill are named. */
typedef struct {
    uint8_t  unused_00[0x10];
    void    *image_base;            /* 0x10 */
} Peb;

/* Thread block. On Windows, gs points at this for the running thread. */
typedef struct Teb Teb;
struct Teb {
    uint8_t  unused_00[0x08];
    void    *stack_base;            /* 0x08: high address, where the stack starts */
    void    *stack_limit;           /* 0x10: low address, which it grows towards */
    uint8_t  unused_18[0x18];
    Teb     *self;                  /* 0x30 */
    uint8_t  unused_38[0x08];
    uint64_t process_id;            /* 0x40 */
    uint64_t thread_id;             /* 0x48 */
    uint8_t  unused_50[0x08];
    void   **tls_array;             /* 0x58: thread-local blocks, one for each module */
    Peb     *peb;                   /* 0x60 */
    uint32_t last_error;            /* 0x68 */
};

/* Creates both blocks for this thread and points gs at the TEB. Must be called
 * before any code from the .exe runs. */
void setup_thread(void *image_base);

/* Finds the TEB the way Windows code does. gs:0x30 holds the TEB's own address,
 * because an ordinary pointer cannot be made from gs itself. */
static inline Teb *current_teb(void)
{
    Teb *teb;
    __asm__("mov %%gs:0x30, %0" : "=r"(teb));
    return teb;
}

#endif
