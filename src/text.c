#include "text.h"

#include <stdlib.h>
#include <string.h>

#include "win.h"

/* ---------- One character at a time ---------- */

bool read_utf8(const char **in, const char *end, uint32_t *c)
{
    const uint8_t *p = (const uint8_t *)*in;
    uint8_t first = *p++, low = 0x80, high = 0xBF;
    int more = first < 0x80 ? 0 : first < 0xC2 ? -1 : first < 0xE0 ? 1 : first < 0xF0 ? 2 : first < 0xF5 ? 3 : -1;
    bool ok = more >= 0;

    /* Each character has only one valid form, surrogates are not characters, and the
     * last is 0x10FFFF. All of that shows in the range of the second byte. */
    if (first == 0xE0) low = 0xA0;
    if (first == 0xED) high = 0x9F;
    if (first == 0xF0) low = 0x90;
    if (first == 0xF4) high = 0x8F;

    /* The first byte says how many follow; each of those carries 6 bits. */
    *c = more > 0 ? first & (0x3Fu >> more) : first;
    for (; ok && more > 0; more--) {
        if (p == (const uint8_t *)end || *p < low || *p > high) {
            ok = false;                     /* that byte may start the next character */
            break;
        }
        *c = *c << 6 | (*p++ & 0x3F);
        low = 0x80, high = 0xBF;
    }
    *in = (const char *)p;
    return ok;
}

int write_utf8(uint32_t c, char out[4])
{
    static const uint8_t first[] = { 0, 0, 0xC0, 0xE0, 0xF0 };
    int length = c < 0x80 ? 1 : c < 0x800 ? 2 : c < 0x10000 ? 3 : 4;
    for (int i = length - 1; i > 0; i--) {
        out[i] = (char)(0x80 | (c & 0x3F));
        c >>= 6;
    }
    out[0] = (char)(first[length] | c);
    return length;
}

bool read_utf16(const uint16_t **in, const uint16_t *end, uint32_t *c)
{
    *c = *(*in)++;
    if (*c < 0xD800 || *c > 0xDFFF) return true;
    /* Characters above 0xFFFF are stored as a pair: first a high surrogate, then a low
     * one, with 10 bits of the character in each. */
    if (*c >= 0xDC00 || *in == end || **in < 0xDC00 || **in > 0xDFFF) return false;
    *c = 0x10000 + ((*c - 0xD800) << 10) + (*(*in)++ - 0xDC00u);
    return true;
}

int write_utf16(uint32_t c, uint16_t out[2])
{
    if (c < 0x10000) {
        out[0] = (uint16_t)c;
        return 1;
    }
    out[0] = (uint16_t)(0xD800 + ((c - 0x10000) >> 10));
    out[1] = (uint16_t)(0xDC00 + ((c - 0x10000) & 0x3FF));
    return 2;
}

/* ---------- Whole strings ---------- */

size_t utf16_length(const uint16_t *text)
{
    size_t n = 0;
    while (text[n]) n++;
    return n;
}

bool utf16_to_utf8(const uint16_t *in, char *out, size_t size)
{
    const uint16_t *end = in + utf16_length(in);
    size_t used = 0;
    while (in < end) {
        uint32_t c;
        char bytes[4];
        if (!read_utf16(&in, end, &c)) return false;
        size_t length = (size_t)write_utf8(c, bytes);
        if (used + length >= size) return false;    /* keeps room for the zero */
        memcpy(out + used, bytes, length);
        used += length;
    }
    if (used >= size) return false;
    out[used] = 0;
    return true;
}

uint16_t *utf8_to_utf16(const char *in)
{
    /* UTF-16 never needs more units than UTF-8 needs bytes. */
    const char *end = in + strlen(in);
    uint16_t *out = malloc((size_t)(end - in + 1) * sizeof *out);
    if (!out) die("out of memory");
    size_t used = 0;
    while (in < end) {
        uint32_t c;
        uint16_t units[2];
        if (!read_utf8(&in, end, &c)) {
            free(out);
            return NULL;
        }
        int count = write_utf16(c, units);
        memcpy(out + used, units, (size_t)count * sizeof *units);
        used += (size_t)count;
    }
    out[used] = 0;
    return out;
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
