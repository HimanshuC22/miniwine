/* Converting text for programs. We know UTF-8, and treat the PC's own code page as
 * ASCII, because the rest of it depends on the Windows language settings. */
#include "kernel32/kernel32.h"

#include <stdbool.h>
#include <string.h>

#include "text.h"

enum { CP_ACP = 0, CP_OEM = 1, CP_THREAD = 3, CP_ASCII = 20127, CP_UTF8 = 65001 };
/* Microsoft's pages say UTF-8 allows only the two ERR_INVALID flags and no replacement
 * arguments. Real Windows accepts more, so we do too. That they change nothing in the
 * converted text is a guess, which tests/codepage_details.c is there to check. */
enum { MB_PRECOMPOSED = 1, MB_COMPOSITE = 2, MB_GLYPHS = 4, MB_ERR_INVALID = 8,
       WC_ERR_INVALID = 0x80, WC_NO_BEST_FIT = 0x400 };

/* Returns false, with the last error set, if we do not have the code page. */
static bool known_code_page(uint32_t page)
{
    if (page == CP_ACP || page == CP_OEM || page == CP_THREAD || page == CP_ASCII || page == CP_UTF8) return true;
    fprintf(stderr, "miniwine: warning: code page %u is not supported\n", page);
    return fail(ERROR_INVALID_PARAMETER);
}

WINAPI int32_t my_MultiByteToWideChar(uint32_t page, uint32_t flags, const char *in, int32_t length,
                                      uint16_t *out, int32_t size)
{
    TRACE("MultiByteToWideChar(%u, flags=0x%x, length=%d, size=%d)\n", page, flags, length, size);
    bool utf8 = page == CP_UTF8;
    if (!known_code_page(page)) return 0;
    if (!in || !length || length < -1 || size < 0 || (size && !out)) return fail(ERROR_INVALID_PARAMETER);
    if (flags & ~(uint32_t)(utf8 ? MB_ERR_INVALID | MB_PRECOMPOSED | MB_COMPOSITE | MB_GLYPHS
                                 : MB_ERR_INVALID | MB_PRECOMPOSED)) return fail(ERROR_INVALID_FLAGS);

    const char *end = in + (length < 0 ? strlen(in) + 1 : (size_t)length);
    int32_t used = 0;
    while (in < end) {
        uint32_t c;
        if (utf8) {
            if (!read_utf8(&in, end, &c)) {
                if (flags & MB_ERR_INVALID) return fail(ERROR_NO_UNICODE_TRANSLATION);
                c = 0xFFFD;
            }
        } else {
            c = (uint8_t)*in++;
            if (c > 127) {
                fprintf(stderr, "miniwine: MultiByteToWideChar: refused non-ASCII text in code page %u\n", page);
                return fail(ERROR_NO_UNICODE_TRANSLATION);
            }
        }
        uint16_t units[2];
        int count = write_utf16(c, units);
        if (size) {                         /* otherwise only the length is wanted */
            if (used + count > size) return fail(ERROR_INSUFFICIENT_BUFFER);
            memcpy(out + used, units, (size_t)count * sizeof *units);
        }
        used += count;
    }
    return used;
}

WINAPI int32_t my_WideCharToMultiByte(uint32_t page, uint32_t flags, const uint16_t *in, int32_t length,
                                      char *out, int32_t size, const char *replacement, int32_t *replaced)
{
    TRACE("WideCharToMultiByte(%u, flags=0x%x, length=%d, size=%d)\n", page, flags, length, size);
    bool utf8 = page == CP_UTF8;
    if (!known_code_page(page)) return 0;
    if (!in || !length || length < -1 || size < 0 || (size && !out)) return fail(ERROR_INVALID_PARAMETER);
    if (flags & ~(uint32_t)(utf8 ? WC_ERR_INVALID | WC_NO_BEST_FIT : WC_NO_BEST_FIT)) return fail(ERROR_INVALID_FLAGS);

    const uint16_t *end = in + (length < 0 ? utf16_length(in) + 1 : (size_t)length);
    int32_t used = 0;
    if (replaced) *replaced = 0;
    while (in < end) {
        uint32_t c;
        if (!read_utf16(&in, end, &c)) {
            if (flags & WC_ERR_INVALID) return fail(ERROR_NO_UNICODE_TRANSLATION);
            c = 0xFFFD;
            if (replaced) *replaced = 1;
        }
        if (!utf8 && c > 127) {
            fprintf(stderr, "miniwine: warning: WideCharToMultiByte: lost a non-ASCII character in code page %u\n", page);
            c = replacement ? (uint8_t)*replacement : '?';
            if (replaced) *replaced = 1;
        }
        char bytes[4] = { (char)c };
        int count = utf8 ? write_utf8(c, bytes) : 1;
        if (size) {
            if (used + count > size) return fail(ERROR_INSUFFICIENT_BUFFER);
            memcpy(out + used, bytes, (size_t)count);
        }
        used += count;
    }
    return used;
}

typedef struct { uint32_t longest; uint8_t replacement[2], lead_bytes[12]; } CodePageInfo;
_Static_assert(sizeof(CodePageInfo) == 20, "CPINFO");

WINAPI int32_t my_GetCPInfo(uint32_t page, void *info)
{
    TRACE("GetCPInfo(%u)\n", page);
    if (!known_code_page(page)) return 0;
    if (!info) return fail(ERROR_INVALID_PARAMETER);
    *(CodePageInfo *)info = (CodePageInfo){ page == CP_UTF8 ? 4 : 1, { '?', 0 }, { 0 } };
    return 1;
}
