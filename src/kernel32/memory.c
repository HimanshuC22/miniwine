#define _GNU_SOURCE
#include "memory.h"

#include <cpuid.h>
#include <errno.h>
#include <sched.h>
#include <stdbool.h>
#include <stdlib.h>
#include <sys/mman.h>

#include "kernel32/kernel32.h"

#define PAGE         4096u
#define GRANULARITY  0x10000u               /* regions start on multiples of this */
#define LOWEST       0x10000u               /* the range Windows gives programs */
#define HIGHEST      0x7FFFFFFEFFFFu

enum {
    MEM_COMMIT = 0x1000, MEM_RESERVE = 0x2000, MEM_DECOMMIT = 0x4000, MEM_RELEASE = 0x8000,
    MEM_FREE = 0x10000, MEM_PRIVATE = 0x20000, MEM_IMAGE = 0x1000000,
};

/* One reservation. Linux has no idea of reserved and committed pages, so this table
 * is the only record of which is which. */
typedef struct Region Region;
struct Region {
    Region   *next;
    uint64_t  base, pages;
    uint32_t  type;                         /* MEM_PRIVATE or MEM_IMAGE */
    uint32_t  first_protection;             /* as given when it was reserved */
    uint32_t *protection;                   /* one per page; 0 means not committed */
};
static Region *regions;

static uint64_t round_down(uint64_t n, uint64_t unit) { return n - n % unit; }
static uint64_t round_up(uint64_t n, uint64_t unit) { return round_down(n + unit - 1, unit); }

static Region *find_region(uint64_t address)
{
    for (Region *r = regions; r; r = r->next)
        if (address >= r->base && address - r->base < r->pages * PAGE) return r;
    return NULL;
}

static Region *add_region(uint64_t base, uint64_t size, uint32_t type, uint32_t protection)
{
    Region *r = malloc(sizeof *r);
    uint32_t *pages = calloc(size / PAGE, sizeof *pages);
    if (!r || !pages) {
        free(r);
        free(pages);
        return NULL;
    }
    *r = (Region){ regions, base, size / PAGE, type, protection, pages };
    regions = r;
    return r;
}

/* Finds the pages touched by size bytes at address. They must all be in one region. */
static Region *find_pages(uint64_t address, uint64_t size, uint64_t *first, uint64_t *count)
{
    Region *r = find_region(address);
    if (!r || size > r->base + r->pages * PAGE - address) return NULL;
    *first = (address - r->base) / PAGE;
    *count = (round_up(address + size, PAGE) - round_down(address, PAGE)) / PAGE;
    return r;
}

/* Returns the Linux form of a protection, or -1 if Windows would not accept it. */
static int linux_protection(uint32_t protection)
{
    switch (protection) {
    case PAGE_NOACCESS:          return PROT_NONE;
    case PAGE_READONLY:          return PROT_READ;
    case PAGE_READWRITE:         return PROT_READ | PROT_WRITE;
    case PAGE_EXECUTE:           return PROT_EXEC;
    case PAGE_EXECUTE_READ:      return PROT_READ | PROT_EXEC;
    case PAGE_EXECUTE_READWRITE: return PROT_READ | PROT_WRITE | PROT_EXEC;
    }
    return -1;
}

/* Returns false, with the last error set, if the protection cannot be used. */
static bool check_protection(uint32_t protection)
{
    if (protection & 0x700) return not_supported("PAGE_GUARD, PAGE_NOCACHE and PAGE_WRITECOMBINE");
    return linux_protection(protection) >= 0 || fail(ERROR_INVALID_PARAMETER);
}

/* Changes pages that exist, and records it. */
static bool set_protection(Region *r, uint64_t first, uint64_t count, uint32_t protection)
{
    if (mprotect((void *)(r->base + first * PAGE), count * PAGE, linux_protection(protection)))
        return fail(windows_error(errno));
    for (uint64_t i = first; i < first + count; i++) r->protection[i] = protection;
    return true;
}

/* ---------- The loaded .exe ---------- */

void track_image(void *base, size_t size)
{
    /* Windows maps an image so that pages are copied when first written. */
    Region *r = add_region((uint64_t)base, size, MEM_IMAGE, PAGE_EXECUTE_WRITECOPY);
    if (!r) die("out of memory");
    if (!set_protection(r, 0, r->pages, PAGE_READONLY)) die("cannot set memory permissions");
}

void protect_image(void *address, size_t size, uint32_t protection)
{
    uint64_t first, count;
    if (!size) return;
    Region *r = find_pages((uint64_t)address, size, &first, &count);
    if (!r || (uint64_t)address % PAGE || !set_protection(r, first, count, protection))
        die("cannot set memory permissions");
}

/* ---------- Allocating and freeing ---------- */

/* Takes address space with nothing usable in it. Returns 0 with errno set. */
static uint64_t reserve(uint64_t base, uint64_t size)
{
    const int flags = MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE;
    if (base) {
        void *p = mmap((void *)base, size, PROT_NONE, flags | MAP_FIXED_NOREPLACE, -1, 0);
        return p == MAP_FAILED ? 0 : (uint64_t)p;
    }
    /* Linux only promises a multiple of 4 KB. Ask for 64 KB extra, so that there must
     * be a multiple of 64 KB inside, then give back what is left at both ends. */
    void *p = mmap(NULL, size + GRANULARITY, PROT_NONE, flags, -1, 0);
    if (p == MAP_FAILED) return 0;
    uint64_t start = (uint64_t)p, end = start + size + GRANULARITY;
    base = round_up(start, GRANULARITY);
    if (base > start) munmap(p, base - start);
    if (end > base + size) munmap((void *)(base + size), end - base - size);
    return base;
}

WINAPI void *my_VirtualAlloc(void *wanted, uint64_t size, uint32_t type, uint32_t protection)
{
    TRACE("VirtualAlloc(%p, 0x%llx, type=0x%x, protection=0x%x)\n",
          wanted, (unsigned long long)size, type, protection);
    uint64_t address = (uint64_t)wanted, first, count;

    if (type & ~(uint32_t)(MEM_COMMIT | MEM_RESERVE)) {
        not_supported("VirtualAlloc types other than MEM_COMMIT and MEM_RESERVE");
        return NULL;
    }
    if (!check_protection(protection)) return NULL;
    if (!type || !size || size > HIGHEST || (address && address < LOWEST) || address > HIGHEST - size) {
        fail(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    Region *r;
    if (type & MEM_RESERVE || !address) {
        uint64_t base = round_down(address, GRANULARITY);
        size = round_up(address + size, PAGE) - base;
        base = reserve(base, size);
        if (!base) {
            /* EEXIST means that something is already at the chosen address. */
            fail(errno == EEXIST ? ERROR_INVALID_ADDRESS : windows_error(errno));
            return NULL;
        }
        r = add_region(base, size, MEM_PRIVATE, protection);
        if (!r) {
            munmap((void *)base, size);
            fail(ERROR_NOT_ENOUGH_MEMORY);
            return NULL;
        }
        first = 0;
        count = r->pages;
    } else {
        r = find_pages(address, size, &first, &count);
        if (!r || r->type != MEM_PRIVATE) {
            fail(ERROR_INVALID_ADDRESS);
            return NULL;
        }
    }

    if (type & MEM_COMMIT && !set_protection(r, first, count, protection)) return NULL;
    return (void *)(r->base + first * PAGE);
}

static int32_t decommit(Region *r, uint64_t first, uint64_t count)
{
    /* A new mapping over the old one throws the contents away, so that the pages are
     * zero if they are committed again. */
    void *p = (void *)(r->base + first * PAGE);
    if (mmap(p, count * PAGE, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_FIXED,
             -1, 0) == MAP_FAILED) return fail(windows_error(errno));
    for (uint64_t i = first; i < first + count; i++) r->protection[i] = 0;
    return 1;
}

static int32_t release(Region *r)
{
    if (munmap((void *)r->base, r->pages * PAGE)) return fail(windows_error(errno));
    Region **link = &regions;
    while (*link != r) link = &(*link)->next;
    *link = r->next;
    free(r->protection);
    free(r);
    return 1;
}

WINAPI int32_t my_VirtualFree(void *wanted, uint64_t size, uint32_t type)
{
    TRACE("VirtualFree(%p, 0x%llx, type=0x%x)\n", wanted, (unsigned long long)size, type);
    uint64_t address = (uint64_t)wanted, first, count;
    if (type != MEM_DECOMMIT && type != MEM_RELEASE) return fail(ERROR_INVALID_PARAMETER);
    if (type == MEM_RELEASE && size) return fail(ERROR_INVALID_PARAMETER);

    Region *r = find_region(address);
    if (!r) return fail(ERROR_INVALID_ADDRESS);
    if (r->type != MEM_PRIVATE) return fail(ERROR_INVALID_PARAMETER);
    if (!size) {                            /* means all of it, named by its base */
        if (address != r->base) return fail(ERROR_INVALID_ADDRESS);
        return type == MEM_RELEASE ? release(r) : decommit(r, 0, r->pages);
    }
    if (!find_pages(address, size, &first, &count)) return fail(ERROR_INVALID_PARAMETER);
    return decommit(r, first, count);
}

WINAPI int32_t my_VirtualProtect(void *address, uint64_t size, uint32_t protection, uint32_t *old)
{
    TRACE("VirtualProtect(%p, 0x%llx, protection=0x%x)\n",
          address, (unsigned long long)size, protection);
    uint64_t first, count;
    if (!old) return fail(ERROR_NOACCESS);
    if (!check_protection(protection)) return 0;
    if (!size) return fail(ERROR_INVALID_PARAMETER);
    Region *r = find_pages((uint64_t)address, size, &first, &count);
    if (!r) return fail(ERROR_INVALID_ADDRESS);
    for (uint64_t i = first; i < first + count; i++)
        if (!r->protection[i]) return fail(ERROR_INVALID_ADDRESS);

    uint32_t previous = r->protection[first];
    if (!set_protection(r, first, count, protection)) return 0;
    *old = previous;
    return 1;
}

/* ---------- Asking about memory ---------- */

typedef struct {
    uint64_t base, allocation_base;
    uint32_t allocation_protection;
    uint16_t partition;
    uint64_t size;
    uint32_t state, protection, type;
} MemoryInfo;
_Static_assert(sizeof(MemoryInfo) == 48, "MEMORY_BASIC_INFORMATION");

/* Describes memory that is not in our table: free space, or something Linux mapped,
 * such as the stack. Linux lists all its mappings, in order, in /proc/self/maps. */
static bool query_linux(uint64_t address, MemoryInfo *info)
{
    FILE *maps = fopen("/proc/self/maps", "r");
    if (!maps) return fail(windows_error(errno));
    *info = (MemoryInfo){ .base = address, .state = MEM_FREE, .protection = PAGE_NOACCESS,
                          .size = HIGHEST + 1 - address };

    char line[512], r, w, x;
    unsigned long long start, end;
    while (fgets(line, sizeof line, maps)) {
        if (sscanf(line, "%llx-%llx %c%c%c", &start, &end, &r, &w, &x) != 5 || end <= address) continue;
        if (start > address) {              /* free up to here */
            if (start <= HIGHEST) info->size = start - address;
            break;
        }
        bool execute = x == 'x';
        uint32_t protection = w == 'w' ? (execute ? PAGE_EXECUTE_READWRITE : PAGE_READWRITE) :
                              r == 'r' ? (execute ? PAGE_EXECUTE_READ : PAGE_READONLY) :
                              execute ? PAGE_EXECUTE : PAGE_NOACCESS;
        *info = (MemoryInfo){ .base = address, .allocation_base = start, .size = end - address,
                              .allocation_protection = protection, .protection = protection,
                              .state = MEM_COMMIT, .type = MEM_PRIVATE };
        break;
    }
    fclose(maps);
    return true;
}

WINAPI uint64_t my_VirtualQuery(const void *wanted, void *out, uint64_t length)
{
    TRACE("VirtualQuery(%p)\n", wanted);
    uint64_t address = round_down((uint64_t)wanted, PAGE);
    MemoryInfo info;
    if (address > HIGHEST) return (uint64_t)fail(ERROR_INVALID_PARAMETER);
    if (length < sizeof info) return (uint64_t)fail(ERROR_BAD_LENGTH);

    Region *r = find_region(address);
    if (r) {
        uint64_t first = (address - r->base) / PAGE, end = first + 1;
        uint32_t protection = r->protection[first];
        while (end < r->pages && r->protection[end] == protection) end++;
        info = (MemoryInfo){ .base = address, .allocation_base = r->base,
                             .allocation_protection = r->first_protection,
                             .size = (end - first) * PAGE, .protection = protection,
                             .state = protection ? MEM_COMMIT : MEM_RESERVE, .type = r->type };
    } else if (!query_linux(address, &info)) {
        return 0;
    }
    *(MemoryInfo *)out = info;
    return sizeof info;
}

typedef struct {
    uint16_t architecture, reserved;
    uint32_t page_size;
    uint64_t lowest, highest, processor_mask;
    uint32_t processors, processor_type, granularity;
    uint16_t level, revision;
} SystemInfo;
_Static_assert(sizeof(SystemInfo) == 48, "SYSTEM_INFO");

WINAPI void my_GetSystemInfo(void *out)
{
    TRACE("GetSystemInfo()\n");
    cpu_set_t set;
    unsigned processors = 1, a = 0, b, c, d;
    if (!sched_getaffinity(0, sizeof set, &set)) processors = (unsigned)CPU_COUNT(&set);
    if (processors > 64) processors = 64;   /* the mask has one bit for each */

    /* The family, model and stepping numbers, each split across two fields. */
    __get_cpuid(1, &a, &b, &c, &d);
    unsigned family = (a >> 8 & 15) + (a >> 20 & 255), model = (a >> 4 & 15) | (a >> 12 & 0xF0);
    *(SystemInfo *)out = (SystemInfo){
        .architecture = 9, .page_size = PAGE, .lowest = LOWEST, .highest = HIGHEST,
        .processor_mask = processors == 64 ? ~0ull : (1ull << processors) - 1,
        .processors = processors, .processor_type = 8664, .granularity = GRANULARITY,
        .level = (uint16_t)family, .revision = (uint16_t)(model << 8 | (a & 15)),
    };
}
