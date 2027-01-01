/* Checks VirtualAlloc and related functions against what Microsoft documents. Each
 * check that fails gives its own exit code. */
#include <windows.h>

#define CHECK(code, condition) do { if (!(condition)) ExitProcess(code); } while (0)
#define PAGE 4096

extern IMAGE_DOS_HEADER __ImageBase;    /* the linker puts this at the image start */

static BOOL is(const void *address, DWORD state, DWORD protect, SIZE_T pages)
{
    MEMORY_BASIC_INFORMATION info;
    return VirtualQuery(address, &info, sizeof info) == sizeof info && info.State == state &&
           (state != MEM_COMMIT || info.Protect == protect) && info.RegionSize == pages * PAGE;
}

void start(void)
{
    DWORD old;
    MEMORY_BASIC_INFORMATION info;
    SYSTEM_INFO system;

    GetSystemInfo(&system);
    CHECK(1, system.dwPageSize == PAGE && system.dwAllocationGranularity == 0x10000);
    CHECK(2, system.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64);
    CHECK(3, system.dwNumberOfProcessors >= 1 && (system.dwActiveProcessorMask & 1));

    /* Reserve 16 pages, then commit 3 in the middle. The odd address and size must
     * grow to cover every page they touch. */
    BYTE *p = VirtualAlloc(NULL, 15 * PAGE + 1, MEM_RESERVE, PAGE_READWRITE);
    CHECK(4, p && ((ULONG_PTR)p & 0xFFFF) == 0);
    CHECK(5, is(p, MEM_RESERVE, 0, 16));
    CHECK(6, VirtualAlloc(p + 4 * PAGE + 5, 2 * PAGE, MEM_COMMIT, PAGE_READWRITE) == p + 4 * PAGE);
    CHECK(7, is(p, MEM_RESERVE, 0, 4));
    CHECK(8, is(p + 4 * PAGE, MEM_COMMIT, PAGE_READWRITE, 3));
    CHECK(9, is(p + 5 * PAGE + 9, MEM_COMMIT, PAGE_READWRITE, 2));
    CHECK(10, is(p + 7 * PAGE, MEM_RESERVE, 0, 9));
    for (int i = 4 * PAGE; i < 7 * PAGE; i++) CHECK(11, p[i] == 0);

    /* Committing again keeps what is there. */
    p[4 * PAGE] = 77;
    CHECK(12, VirtualAlloc(p + 4 * PAGE, PAGE, MEM_COMMIT, PAGE_READWRITE) && p[4 * PAGE] == 77);

    /* VirtualProtect gives back the old protection of the first page. */
    CHECK(13, VirtualProtect(p + 5 * PAGE, 1, PAGE_READONLY, &old) && old == PAGE_READWRITE);
    CHECK(14, VirtualProtect(p + 5 * PAGE, 2 * PAGE, PAGE_READWRITE, &old) && old == PAGE_READONLY);
    /* One reserved page in the range means that nothing may change. */
    CHECK(15, !VirtualProtect(p + 6 * PAGE, 2 * PAGE, PAGE_READONLY, &old));
    CHECK(16, is(p + 4 * PAGE, MEM_COMMIT, PAGE_READWRITE, 3));

    CHECK(17, VirtualQuery(p + 6 * PAGE, &info, sizeof info) && info.BaseAddress == p + 6 * PAGE &&
              info.AllocationBase == p && info.AllocationProtect == PAGE_READWRITE &&
              info.Type == MEM_PRIVATE);

    /* Decommitted memory comes back as zeros. */
    CHECK(18, VirtualFree(p + 4 * PAGE, PAGE, MEM_DECOMMIT) && is(p, MEM_RESERVE, 0, 5));
    CHECK(19, VirtualAlloc(p + 4 * PAGE, PAGE, MEM_COMMIT, PAGE_READWRITE) && p[4 * PAGE] == 0);
    CHECK(20, VirtualFree(p, 0, MEM_DECOMMIT) && is(p, MEM_RESERVE, 0, 16));

    CHECK(21, !VirtualFree(p, PAGE, MEM_RELEASE));
    CHECK(22, !VirtualFree(p + PAGE, 0, MEM_RELEASE));
    CHECK(23, is(p, MEM_RESERVE, 0, 16));
    CHECK(24, VirtualFree(p, 0, MEM_RELEASE));
    CHECK(25, VirtualQuery(p, &info, sizeof info) && info.State == MEM_FREE);

    /* Reserving at a chosen address rounds it down to 64 KB. */
    BYTE *q = VirtualAlloc(p + PAGE, PAGE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    CHECK(26, q == p && is(q, MEM_COMMIT, PAGE_READWRITE, 2));
    q[0] = 0xB8, q[1] = 42, q[2] = q[3] = q[4] = 0, q[5] = 0xC3;    /* mov eax, 42; ret */
    CHECK(27, VirtualProtect(q, PAGE, PAGE_EXECUTE_READ, &old) && ((int (*)(void))q)() == 42);

    for (int i = 0; i < 20; i++) {
        BYTE *more = VirtualAlloc(NULL, 1, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        CHECK(28, more && ((ULONG_PTR)more & 0xFFFF) == 0);
    }

    /* The program itself, and its stack, can be asked about too. */
    CHECK(29, VirtualQuery((void *)start, &info, sizeof info) && info.Type == MEM_IMAGE &&
              info.AllocationBase == &__ImageBase && info.Protect == PAGE_EXECUTE_READ);
    CHECK(30, VirtualQuery(&__ImageBase, &info, sizeof info) && info.Protect == PAGE_READONLY);
    CHECK(31, VirtualQuery(&info, &info, sizeof info) && info.State == MEM_COMMIT &&
              info.Protect == PAGE_READWRITE && info.Type == MEM_PRIVATE);

    ExitProcess(0);
}
