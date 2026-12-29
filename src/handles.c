#include "handles.h"

#define MAX_HANDLES 1024

/* Standard input, output and error are open from the start, in slots 0 to 2. */
static Handle table[MAX_HANDLES] = {
    { HANDLE_STANDARD, 0, true, false },
    { HANDLE_STANDARD, 1, false, true },
    { HANDLE_STANDARD, 2, false, true },
};

/* Real handles are multiples of 4, and 0 is never valid, so slot 0 is handle 4. */
static void *handle_for(size_t slot) { return (void *)((slot + 1) * 4); }

void *new_handle(Handle entry)
{
    for (size_t slot = 0; slot < MAX_HANDLES; slot++) {
        if (table[slot].type != HANDLE_FREE) continue;
        table[slot] = entry;
        return handle_for(slot);
    }
    return NULL;
}

Handle *find_handle(void *handle)
{
    uint64_t value = (uint64_t)handle;
    if (!value || value % 4 || value / 4 > MAX_HANDLES) return NULL;
    Handle *entry = &table[value / 4 - 1];
    return entry->type == HANDLE_FREE ? NULL : entry;
}

void *standard_handle(int fd) { return handle_for((size_t)fd); }
