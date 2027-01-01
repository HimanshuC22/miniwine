/* Prints the error each wrong use of the memory functions gives. Microsoft's pages
 * mostly do not say, so this is meant to be compared with real Windows. */
#include "print.h"

#define PAGE 4096

static void show(const char *label, BOOL worked)
{
    DWORD error = GetLastError();
    print(label);
    print(worked ? ": worked" : ": failed, error ");
    if (!worked) print_number(error);
    print("\r\n");
    SetLastError(0);
}

void start(void)
{
    DWORD old;
    MEMORY_BASIC_INFORMATION info;
    const DWORD both = MEM_RESERVE | MEM_COMMIT;
    SetLastError(0);

    show("alloc size 0", VirtualAlloc(NULL, 0, both, PAGE_READWRITE) != NULL);
    show("alloc no type", VirtualAlloc(NULL, PAGE, 0, PAGE_READWRITE) != NULL);
    show("alloc protection 0", VirtualAlloc(NULL, PAGE, both, 0) != NULL);
    show("alloc two protections", VirtualAlloc(NULL, PAGE, both, PAGE_READONLY | PAGE_READWRITE) != NULL);
    show("alloc write-copy", VirtualAlloc(NULL, PAGE, both, PAGE_WRITECOPY) != NULL);
    show("alloc far too much", VirtualAlloc(NULL, (SIZE_T)1 << 62, MEM_RESERVE, PAGE_READWRITE) != NULL);
    show("alloc below 64 KB", VirtualAlloc((void *)PAGE, PAGE, both, PAGE_READWRITE) != NULL);
    show("commit without reserve, no address", VirtualAlloc(NULL, PAGE, MEM_COMMIT, PAGE_READWRITE) != NULL);

    BYTE *p = VirtualAlloc(NULL, 4 * PAGE, MEM_RESERVE, PAGE_READWRITE);
    show("reserve", p != NULL);
    show("reserve again", VirtualAlloc(p, PAGE, MEM_RESERVE, PAGE_READWRITE) != NULL);
    show("commit past the end", VirtualAlloc(p, 5 * PAGE, MEM_COMMIT, PAGE_READWRITE) != NULL);

    show("protect a reserved page", VirtualProtect(p, PAGE, PAGE_READONLY, &old));
    VirtualAlloc(p, PAGE, MEM_COMMIT, PAGE_READWRITE);
    show("protect with 0", VirtualProtect(p, PAGE, 0, &old));
    show("protect size 0", VirtualProtect(p, 0, PAGE_READONLY, &old));
    show("protect without old", VirtualProtect(p, PAGE, PAGE_READONLY, NULL));

    show("free no type", VirtualFree(p, 0, 0));
    show("free both types", VirtualFree(p, 0, MEM_DECOMMIT | MEM_RELEASE));
    show("release with a size", VirtualFree(p, PAGE, MEM_RELEASE));
    show("release from the middle", VirtualFree(p + PAGE, 0, MEM_RELEASE));
    show("decommit size 0 from the middle", VirtualFree(p + PAGE, 0, MEM_DECOMMIT));
    show("decommit past the end", VirtualFree(p, 5 * PAGE, MEM_DECOMMIT));
    show("decommit twice", VirtualFree(p, PAGE, MEM_DECOMMIT) && VirtualFree(p, PAGE, MEM_DECOMMIT));
    show("release", VirtualFree(p, 0, MEM_RELEASE));
    show("release twice", VirtualFree(p, 0, MEM_RELEASE));
    show("commit without reserve", VirtualAlloc(p, PAGE, MEM_COMMIT, PAGE_READWRITE) != NULL);

    show("query with a short buffer", VirtualQuery(&info, &info, 8) != 0);
    show("query a kernel address", VirtualQuery((void *)0xFFFF800000000000, &info, sizeof info) != 0);
    ExitProcess(0);
}
