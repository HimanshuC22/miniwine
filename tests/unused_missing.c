/* Imports a function miniwine does not have, but never calls it. */
#include <windows.h>

/* volatile stops the compiler from working out that the call never happens and
 * removing it, which would remove the import too. */
static volatile BOOL call_it = FALSE;

void start(void)
{
    if (call_it) Beep(440, 100);
    ExitProcess(5);
}
