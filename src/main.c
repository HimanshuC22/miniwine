/* miniwine: run a tiny 64-bit Windows .exe on Linux.
 *
 * It does what the Windows loader does:
 *   1. read the file and check its headers
 *   2. map its sections into memory
 *   3. fix addresses if it could not load where it wanted (relocations)
 *   4. connect the functions it imports to our own versions
 *   5. set memory permissions and jump to the entry point
 * Just before the jump, thread.c sets up the data Windows code finds through gs.
 * Steps 1 to 5 are in pe.c. Our versions of the functions are in kernel32/.
 *
 * This is NOT a sandbox: the .exe runs with all your permissions.
 */
#include <stdlib.h>
#include <string.h>

#include "exports.h"
#include "pe.h"
#include "startup.h"
#include "thread.h"
#include "win.h"

int trace;

_Noreturn void die(const char *msg)
{
    fprintf(stderr, "miniwine: %s\n", msg);
    exit(1);
}

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "--list-exports")) {
        list_exports();
        return 0;
    }
    bool strict = argc > 1 && !strcmp(argv[1], "--strict");
    char **program = argv + (strict ? 2 : 1);       /* its name, then its arguments */
    if (!*program) die("usage: ./loader [--strict] program.exe [arguments], or ./loader --list-exports");
    trace = getenv("MINIWINE_TRACE") != NULL;

    EntryPoint entry = load_exe(*program, strict);
    setup_startup(*program, program + 1);
    setup_thread(loaded_image());
    run_tls_callbacks(PROCESS_ATTACH);
    TRACE("jumping to entry point %p\n", (void *)entry);
    entry();
    return 0;
}
