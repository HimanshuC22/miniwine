/* abort ends with code 3, and does not run atexit functions. */
#include <stdio.h>
#include <stdlib.h>

static void never(void) { printf("atexit must not run\n"); fflush(stdout); }

int main(void)
{
    atexit(never);
    printf("before\n");
    fflush(stdout);
    abort();
}
