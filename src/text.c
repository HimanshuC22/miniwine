#include "text.h"

#include <stdlib.h>
#include <string.h>

#include "win.h"

bool utf16_to_utf8(const uint16_t *in, char *out, size_t size)
{
    size_t used = 0;
    while (*in) {
        uint32_t c = *in++;
        /* Characters above 0xFFFF are stored as a pair: first a high surrogate,
         * then a low one, with 10 bits of the character in each. */
        if (c >= 0xD800 && c <= 0xDFFF) {
            if (c >= 0xDC00 || *in < 0xDC00 || *in > 0xDFFF) return false;
            c = 0x10000 + ((c - 0xD800) << 10) + (*in++ - 0xDC00u);
        }

        size_t length = c < 0x80 ? 1 : c < 0x800 ? 2 : c < 0x10000 ? 3 : 4;
        if (used + length >= size) return false;    /* keeps room for the zero */
        if (length == 1) {
            out[used++] = (char)c;
            continue;
        }
        /* The first byte says how many follow; each of those carries 6 bits. */
        static const uint8_t first[] = { 0, 0, 0xC0, 0xE0, 0xF0 };
        for (size_t i = length - 1; i > 0; i--) {
            out[used + i] = (char)(0x80 | (c & 0x3F));
            c >>= 6;
        }
        out[used] = (char)(first[length] | c);
        used += length;
    }
    if (used >= size) return false;
    out[used] = 0;
    return true;
}

/* Reads one character and moves past it. Returns false if it is not valid. */
static bool next_character(const char **in, uint32_t *c)
{
    static const uint32_t smallest[] = { 0, 0x80, 0x800, 0x10000 };
    const uint8_t *p = (const uint8_t *)*in;
    int more = *p < 0x80 ? 0 : (*p & 0xE0) == 0xC0 ? 1 : (*p & 0xF0) == 0xE0 ? 2 :
               (*p & 0xF8) == 0xF0 ? 3 : -1;
    if (more < 0) return false;
    *c = more ? *p & (0x3Fu >> more) : *p;
    p++;
    for (int i = 0; i < more; i++, p++) {
        if ((*p & 0xC0) != 0x80) return false;      /* also stops at the final zero */
        *c = *c << 6 | (*p & 0x3F);
    }
    *in = (const char *)p;
    /* Each character has only one valid form, and surrogates are not characters. */
    return *c >= smallest[more] && *c <= 0x10FFFF && (*c < 0xD800 || *c > 0xDFFF);
}

uint16_t *utf8_to_utf16(const char *in)
{
    /* UTF-16 never needs more units than UTF-8 needs bytes. */
    uint16_t *out = malloc((strlen(in) + 1) * sizeof *out);
    if (!out) die("out of memory");
    size_t used = 0;
    while (*in) {
        uint32_t c;
        if (!next_character(&in, &c)) {
            free(out);
            return NULL;
        }
        if (c < 0x10000) {
            out[used++] = (uint16_t)c;
        } else {
            out[used++] = (uint16_t)(0xD800 + ((c - 0x10000) >> 10));
            out[used++] = (uint16_t)(0xDC00 + ((c - 0x10000) & 0x3FF));
        }
    }
    out[used] = 0;
    return out;
}

size_t utf16_length(const uint16_t *text)
{
    size_t n = 0;
    while (text[n]) n++;
    return n;
}

char *ascii_copy(const uint16_t *in)
{
    size_t length = utf16_length(in);
    char *out = malloc(length + 1);
    if (!out) die("out of memory");
    bool lost = false;
    for (size_t i = 0; i <= length; i++) {
        out[i] = in[i] < 128 ? (char)in[i] : '?';
        lost = lost || in[i] >= 128;
    }
    if (lost) fprintf(stderr, "miniwine: warning: non-ASCII text given to the program as '%s'\n", out);
    return out;
}
