/* Writes to memory that is reserved but not committed, which must crash. */
#include <windows.h>

void start(void)
{
    volatile char *p = VirtualAlloc(NULL, 4096, MEM_RESERVE, PAGE_READWRITE);
    if (!p) ExitProcess(1);
    *p = 1;
    ExitProcess(0);
}
