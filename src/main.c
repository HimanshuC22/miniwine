/* miniwine: run a tiny 64-bit Windows .exe on Linux.
 *
 * It does what the Windows loader does:
 *   1. read the file and check its headers
 *   2. map its sections into memory
 *   3. fix addresses if it could not load where it wanted (relocations)
 *   4. connect the functions it imports to our own versions
 *   5. set memory permissions and jump to the entry point
 * Steps 1 to 5 are in pe.c. Our versions of the functions are in kernel32/.
 *
 * This is NOT a sandbox: the .exe runs with all your permissions.
 */
#include <stdlib.h>

#include "pe.h"
#include "win.h"

int trace;

_Noreturn void die(const char *msg)
{
    fprintf(stderr, "miniwine: %s\n", msg);
    exit(1);
}

int main(int argc, char **argv)
{
    if (argc != 2) die("usage: ./loader program.exe");
    trace = getenv("MINIWINE_TRACE") != NULL;

    EntryPoint entry = load_exe(argv[1]);
    TRACE("jumping to entry point %p\n", (void *)entry);
    entry();
    return 0;
}
