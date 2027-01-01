/* The heap, built on malloc. malloc cannot say how much was asked for, which HeapSize
 * must return, so each block has a small header in front of it. */
#include "kernel32/kernel32.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

enum { NO_SERIALIZE = 1, ZERO_MEMORY = 8, IN_PLACE_ONLY = 16 };

typedef struct Heap Heap;
struct Heap {
    Heap    *next;
    uint64_t used, maximum;         /* in bytes; a maximum of 0 means no limit */
};
static Heap process_heap;

/* malloc returns multiples of 16, and so must we, which means the header has to be
 * exactly 16 bytes. */
typedef struct { uint64_t size; Heap *heap; } Header;
_Static_assert(sizeof(Header) == 16, "heap header");

static void check_flags(uint32_t flags, uint32_t known, const char *function)
{
    if (!(flags & ~known)) return;
    fprintf(stderr, "miniwine: %s: flags 0x%x are not supported\n", function, flags & ~known);
    exit(1);
}

/* A wrong handle or pointer corrupts the heap on Windows. Stopping here shows the
 * mistake where it is made. It cannot catch every one. */
static Heap *check_heap(void *handle, const char *function)
{
    for (Heap *h = &process_heap; h; h = h->next)
        if (h == handle) return h;
    fprintf(stderr, "miniwine: %s: %p is not a heap\n", function, handle);
    exit(1);
}

static Header *check_block(Heap *heap, void *block, const char *function)
{
    Header *header = (Header *)block - 1;
    if ((uint64_t)block % 16 == 0 && header->heap == heap) return header;
    fprintf(stderr, "miniwine: %s: %p is not a block from this heap, or was already freed\n",
            function, block);
    exit(1);
}

static bool has_room(const Heap *heap, uint64_t old_size, uint64_t new_size)
{
    if (new_size > INT64_MAX - sizeof(Header)) return false;
    return !heap->maximum || new_size <= heap->maximum - (heap->used - old_size);
}

/* Microsoft's pages say that HeapAlloc and HeapReAlloc never set the last error, but
 * real Windows does, so we do too. tests/heap_errors.c shows what it sets. */
static void *out_of_memory(void)
{
    fail(ERROR_NOT_ENOUGH_MEMORY);
    return NULL;
}

WINAPI void *my_GetProcessHeap(void)
{
    TRACE("GetProcessHeap()\n");
    return &process_heap;
}

WINAPI void *my_HeapCreate(uint32_t flags, uint64_t initial, uint64_t maximum)
{
    TRACE("HeapCreate(flags=0x%x, maximum=%llu)\n", flags, (unsigned long long)maximum);
    (void)initial;                  /* only says how much to prepare in advance */
    check_flags(flags, NO_SERIALIZE, "HeapCreate");
    Heap *heap = malloc(sizeof *heap);
    if (!heap) return out_of_memory();
    *heap = (Heap){ process_heap.next, 0, maximum };
    process_heap.next = heap;
    return heap;
}

WINAPI void *my_HeapAlloc(void *handle, uint32_t flags, uint64_t size)
{
    TRACE("HeapAlloc(%p, flags=0x%x, %llu)\n", handle, flags, (unsigned long long)size);
    Heap *heap = check_heap(handle, "HeapAlloc");
    check_flags(flags, NO_SERIALIZE | ZERO_MEMORY, "HeapAlloc");
    if (!has_room(heap, 0, size)) return out_of_memory();
    Header *header = flags & ZERO_MEMORY ? calloc(1, sizeof *header + size)
                                         : malloc(sizeof *header + size);
    if (!header) return out_of_memory();
    *header = (Header){ size, heap };
    heap->used += size;
    return header + 1;
}

WINAPI void *my_HeapReAlloc(void *handle, uint32_t flags, void *block, uint64_t size)
{
    TRACE("HeapReAlloc(%p, flags=0x%x, %p, %llu)\n", handle, flags, block, (unsigned long long)size);
    Heap *heap = check_heap(handle, "HeapReAlloc");
    check_flags(flags, NO_SERIALIZE | ZERO_MEMORY | IN_PLACE_ONLY, "HeapReAlloc");
    if (!block) {
        fail(0);                    /* odd, but it is what Windows does */
        return NULL;
    }
    Header *header = check_block(heap, block, "HeapReAlloc");
    uint64_t old_size = header->size;
    if (!has_room(heap, old_size, size)) return out_of_memory();

    if (flags & IN_PLACE_ONLY) {
        /* realloc may move the block, so the only safe change is to use less of it. */
        if (size > old_size) return out_of_memory();
    } else {
        header = realloc(header, sizeof *header + size);
        if (!header) return out_of_memory();
    }
    if (flags & ZERO_MEMORY && size > old_size)
        memset((char *)(header + 1) + old_size, 0, size - old_size);
    header->size = size;
    heap->used += size - old_size;
    return header + 1;
}

WINAPI int32_t my_HeapFree(void *handle, uint32_t flags, void *block)
{
    TRACE("HeapFree(%p, %p)\n", handle, block);
    Heap *heap = check_heap(handle, "HeapFree");
    check_flags(flags, NO_SERIALIZE, "HeapFree");
    if (!block) return 1;
    Header *header = check_block(heap, block, "HeapFree");
    heap->used -= header->size;
    header->heap = NULL;            /* so that freeing it twice is usually noticed */
    free(header);
    return 1;
}

WINAPI uint64_t my_HeapSize(void *handle, uint32_t flags, const void *block)
{
    TRACE("HeapSize(%p, %p)\n", handle, block);
    Heap *heap = check_heap(handle, "HeapSize");
    check_flags(flags, NO_SERIALIZE, "HeapSize");
    if (!block) return UINT64_MAX;
    return check_block(heap, (void *)block, "HeapSize")->size;
}
