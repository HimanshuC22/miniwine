/* Converting between Windows text (UTF-16) and Linux text (UTF-8). */
#ifndef MINIWINE_TEXT_H
#define MINIWINE_TEXT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Converts zero-terminated UTF-16. Returns false if the text is not valid or does
 * not fit in size bytes, including the final zero. */
bool utf16_to_utf8(const uint16_t *in, char *out, size_t size);

/* Converts the other way. The caller frees the result. Returns NULL if the text is not
 * valid UTF-8. */
uint16_t *utf8_to_utf16(const char *in);

/* Makes a copy for functions ending in A, which the caller frees. We treat their text
 * as ASCII. Anything else becomes a question mark, with a warning. */
char *ascii_copy(const uint16_t *in);

size_t utf16_length(const uint16_t *text);

#endif
