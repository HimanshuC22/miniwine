/* Converting between Windows text (UTF-16) and Linux text (UTF-8). */
#ifndef MINIWINE_TEXT_H
#define MINIWINE_TEXT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Converts zero-terminated UTF-16. Returns false if the text is not valid or does
 * not fit in size bytes, including the final zero. */
bool utf16_to_utf8(const uint16_t *in, char *out, size_t size);

#endif
