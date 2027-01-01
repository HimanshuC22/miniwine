/* Checks the heap functions. Each check that fails gives its own exit code. */
#include <windows.h>

#define CHECK(code, condition) do { if (!(condition)) ExitProcess(code); } while (0)

void start(void)
{
    HANDLE heap = GetProcessHeap();
    CHECK(1, heap && heap == GetProcessHeap());

    for (SIZE_T size = 0; size < 100; size++) {
        void *p = HeapAlloc(heap, 0, size);
        CHECK(2, p && ((ULONG_PTR)p & 15) == 0);
        CHECK(3, HeapSize(heap, 0, p) == size);
        CHECK(4, HeapFree(heap, 0, p));
    }

    /* Dirty some memory first, so that zeros below are not just luck. */
    BYTE *dirty = HeapAlloc(heap, 0, 5000);
    CHECK(5, dirty);
    for (int i = 0; i < 5000; i++) dirty[i] = 0xAA;
    CHECK(6, HeapFree(heap, 0, dirty));
    BYTE *p = HeapAlloc(heap, HEAP_ZERO_MEMORY, 5000);
    CHECK(7, p);
    for (int i = 0; i < 5000; i++) CHECK(8, p[i] == 0);

    /* Growing keeps the contents and, if asked, clears only what was added. */
    for (int i = 0; i < 5000; i++) p[i] = (BYTE)i;
    p = HeapReAlloc(heap, HEAP_ZERO_MEMORY, p, 200000);
    CHECK(9, p && HeapSize(heap, 0, p) == 200000 && ((ULONG_PTR)p & 15) == 0);
    for (int i = 0; i < 200000; i++) CHECK(10, p[i] == (i < 5000 ? (BYTE)i : 0));
    BYTE *same = HeapReAlloc(heap, HEAP_REALLOC_IN_PLACE_ONLY, p, 100);
    CHECK(11, same == p && HeapSize(heap, 0, p) == 100 && p[99] == 99);

    /* Failures leave the old block alone, and do not set the last error. */
    SetLastError(1234);
    CHECK(12, !HeapAlloc(heap, 0, (SIZE_T)1 << 60));
    CHECK(13, !HeapReAlloc(heap, 0, p, (SIZE_T)1 << 60));
    CHECK(14, GetLastError() == 1234 && HeapSize(heap, 0, p) == 100 && p[99] == 99);
    CHECK(15, HeapFree(heap, 0, p));
    CHECK(16, HeapFree(heap, 0, NULL));

    /* A heap with a maximum size runs out, and can be used again after freeing. */
    HANDLE small = HeapCreate(0, 0, 0x10000);
    CHECK(17, small && small != heap);
    void *a = HeapAlloc(small, 0, 40000);
    CHECK(18, a && !HeapAlloc(small, 0, 40000));
    CHECK(19, HeapFree(small, 0, a) && HeapAlloc(small, 0, 40000));

    ExitProcess(0);
}
