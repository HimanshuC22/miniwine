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

/* These read one character and move past it, stopping at end. They return false if it
 * is not valid, having moved past the bad part. */
bool read_utf8(const char **in, const char *end, uint32_t *c);
bool read_utf16(const uint16_t **in, const uint16_t *end, uint32_t *c);

/* These write one character and return its length. */
int write_utf8(uint32_t c, char out[4]);
int write_utf16(uint32_t c, uint16_t out[2]);

#endif
