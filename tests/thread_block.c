/* Checks the thread block (TEB) and process block (PEB). Programs find the TEB
 * through the gs register. Each check that fails gives its own exit code. */
#include <windows.h>
#include <intrin.h>

extern IMAGE_DOS_HEADER __ImageBase;    /* the linker puts this at the image start */

void start(void)
{
    char local = 0;
    ULONG_PTR here = (ULONG_PTR)&local;

    /* Offset 0x30 holds the TEB's own address, so following it must lead back. */
    ULONG_PTR teb = __readgsqword(0x30);
    if (!teb || *(ULONG_PTR *)(teb + 0x30) != teb) ExitProcess(1);

    /* This function's own variable must be inside the stack the TEB describes. */
    if (here >= __readgsqword(0x08) || here < __readgsqword(0x10)) ExitProcess(2);

    if (!__readgsqword(0x40)) ExitProcess(3);                       /* process ID */
    if (__readgsqword(0x48) != GetCurrentThreadId()) ExitProcess(4);

    ULONG_PTR peb = __readgsqword(0x60);
    if (!peb || *(ULONG_PTR *)(peb + 0x10) != (ULONG_PTR)&__ImageBase) ExitProcess(5);

    /* GetLastError and the TEB must be the same value, not two copies. */
    SetLastError(1234);
    if (__readgsdword(0x68) != 1234) ExitProcess(6);

    ExitProcess(0);
}
