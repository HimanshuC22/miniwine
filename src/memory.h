/* Telling the memory functions about the loaded .exe, so that programs can ask
 * about and change its pages too. */
#ifndef MINIWINE_MEMORY_H
#define MINIWINE_MEMORY_H

#include <stddef.h>
#include <stdint.h>

enum {
    PAGE_NOACCESS          = 0x01,
    PAGE_READONLY          = 0x02,
    PAGE_READWRITE         = 0x04,
    PAGE_WRITECOPY         = 0x08,
    PAGE_EXECUTE           = 0x10,
    PAGE_EXECUTE_READ      = 0x20,
    PAGE_EXECUTE_READWRITE = 0x40,
    PAGE_EXECUTE_WRITECOPY = 0x80,
};

/* Records the image and makes all of it read-only. base and size must be whole pages. */
void track_image(void *base, size_t size);

/* Sets the protection of one section. It must start on a page, inside the image. */
void protect_image(void *address, size_t size, uint32_t protection);

#endif
