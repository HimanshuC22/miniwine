#include "kernel32/kernel32.h"

#include <stdlib.h>

WINAPI void my_ExitProcess(uint32_t code)
{
    TRACE("ExitProcess(%u)\n", code);
    exit((int)code);                /* Linux keeps only the low 8 bits */
}
