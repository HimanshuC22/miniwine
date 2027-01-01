/* Prints the last error after each heap failure. Microsoft's pages say HeapAlloc,
 * HeapReAlloc and HeapSize never set it, but check 14 of an earlier heap.exe, which
 * included this, failed on real Windows. 1234 means that it was left alone. */
#include "print.h"

static void show(const char *label, BOOL worked)
{
    DWORD error = GetLastError();
    print(label);
    print(worked ? ": worked, last error " : ": failed, last error ");
    print_number(error);
    print("\r\n");
    SetLastError(1234);
}

void start(void)
{
    const SIZE_T huge = (SIZE_T)1 << 60;
    HANDLE heap = GetProcessHeap(), small = HeapCreate(0, 0, 0x10000);
    void *p = HeapAlloc(heap, 0, 100);
    SetLastError(1234);

    show("alloc", HeapAlloc(heap, 0, 100) != NULL);
    show("alloc far too much", HeapAlloc(heap, 0, huge) != NULL);
    show("realloc far too much", HeapReAlloc(heap, 0, p, huge) != NULL);
    show("realloc nothing", HeapReAlloc(heap, 0, NULL, 100) != NULL);
    show("alloc from a full heap", HeapAlloc(small, 0, 100000) != NULL);
    show("free nothing", HeapFree(heap, 0, NULL));
    ExitProcess(0);
}
