#include "text.h"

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
