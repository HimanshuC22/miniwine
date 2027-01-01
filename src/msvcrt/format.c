/* Our own printf. Linux's cannot be used: it reads its arguments by Linux rules, and
 * some formats mean different things, such as %ld, which is 32-bit on Windows. */
#include "msvcrt/msvcrt.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    void (*put)(void *to, char c);
    void *to;
    int count;
} Output;

/* One item such as %-8.3lld, without the value. */
typedef struct {
    bool left, plus, space, alternate, zero;
    int width, precision;               /* precision is -1 if it was not given */
    int bits;                           /* size of an integer: 16, 32 or 64 */
} Spec;

static void put(Output *out, char c)
{
    out->put(out->to, c);
    out->count++;
}

static void repeat(Output *out, char c, int times)
{
    while (times-- > 0) put(out, c);
}

_Noreturn static void unsupported(const char *start, const char *end)
{
    fprintf(stderr, "miniwine: printf: '%.*s' is not supported\n", (int)(end - start), start);
    exit(1);
}

/* Writes prefix (a sign or 0x), zeros and text, padded to the width. */
static void put_field(Output *out, const Spec *s, const char *prefix, int zeros, const char *text, int length)
{
    int padding = s->width - (int)strlen(prefix) - zeros - length;
    if (!s->left && !s->zero) repeat(out, ' ', padding);
    while (*prefix) put(out, *prefix++);
    if (!s->left && s->zero) repeat(out, '0', padding);     /* goes after the sign */
    repeat(out, '0', zeros);
    for (int i = 0; i < length; i++) put(out, text[i]);
    if (s->left) repeat(out, ' ', padding);
}

static const char *sign(const Spec *s, bool negative)
{
    return negative ? "-" : s->plus ? "+" : s->space ? " " : "";
}

static void put_integer(Output *out, Spec s, char type, uint64_t value)
{
    const char *prefix = "";
    bool is_signed = type == 'd' || type == 'i';
    if (is_signed) {
        /* Cut to the real size first, so that the sign is taken from the right bit. */
        int64_t n = s.bits == 16 ? (int16_t)value : s.bits == 32 ? (int32_t)value : (int64_t)value;
        prefix = sign(&s, n < 0);
        value = n < 0 ? 0 - (uint64_t)n : (uint64_t)n;
    } else if (s.bits < 64) {
        value &= (1ull << s.bits) - 1;
    }

    unsigned base = type == 'o' ? 8 : type == 'x' || type == 'X' ? 16 : 10;
    const char *symbols = type == 'X' ? "0123456789ABCDEF" : "0123456789abcdef";
    char digits[24], *p = digits + sizeof digits;
    bool is_zero = !value;
    for (; value; value /= base) *--p = symbols[value % base];
    int length = (int)(digits + sizeof digits - p);

    int least = s.precision < 0 ? 1 : s.precision;
    int zeros = length < least ? least - length : 0;
    if (s.alternate && base == 16 && !is_zero) prefix = type == 'X' ? "0X" : "0x";
    if (s.alternate && base == 8 && !zeros) zeros = 1;
    if (s.precision >= 0) s.zero = false;
    put_field(out, &s, prefix, zeros, p, length);
}

/* msvcrt works from the 17 most significant digits and rounds halves up, so 0.125 to
 * two places is 0.13, where Linux gives 0.12. We get the 17 digits from Linux, and do
 * the rest by hand. */
static void put_float(Output *out, Spec s, double value)
{
    char text[32], digits[18] = "0";
    int precision = s.precision < 0 ? 6 : s.precision;
    snprintf(text, sizeof text, "%.16e", fabs(value));      /* d.dddddddddddddddde+xx */
    digits[1] = text[0];
    memcpy(digits + 2, text + 2, 16);
    int whole = atoi(text + 19) + 2;    /* digits before the point, with our extra 0 */

    /* Round where the output ends. The extra 0 in front takes a carry, as in 9.96. */
    int keep = whole + precision;
    if (keep < 18) {
        bool up = keep >= 0 && digits[keep] >= '5';
        if (keep < 0) keep = 0;
        memset(digits + keep, '0', (size_t)(18 - keep));
        for (int i = keep - 1; up && i >= 0; i--) {
            up = digits[i] == '9';
            digits[i] = up ? '0' : (char)(digits[i] + 1);
        }
    }

    /* The digit at position i counts from the left of the number. Outside the 18 that
     * we have, every digit is 0. */
    int first = digits[0] != '0' ? 0 : 1;
    if (whole - first < 1) first = whole - 1;
    int length = whole - first + precision + (precision || s.alternate);
    char *result = malloc((size_t)length + 1), *p = result;
    if (!result) die("out of memory");
    for (int i = first; i < whole + precision; i++) {
        if (i == whole) *p++ = '.';
        *p++ = i >= 0 && i < 18 ? digits[i] : '0';
    }
    if (!precision && s.alternate) *p++ = '.';
    put_field(out, &s, sign(&s, signbit(value)), 0, result, length);
    free(result);
}

static int read_number(const char **p)
{
    int n = 0;
    while (**p >= '0' && **p <= '9') {
        if (n > 1000000) die("printf: a width or precision is too large");
        n = n * 10 + *(*p)++ - '0';
    }
    return n;
}

int format(void (*put_char)(void *to, char c), void *to, const char *p, __builtin_ms_va_list args)
{
    Output out = { put_char, to, 0 };
    for (; *p; p++) {
        if (*p != '%') {
            put(&out, *p);
            continue;
        }
        const char *start = p++;
        Spec s = { .precision = -1, .bits = 32 };

        for (;; p++) {
            if (*p == '-') s.left = true;
            else if (*p == '+') s.plus = true;
            else if (*p == ' ') s.space = true;
            else if (*p == '#') s.alternate = true;
            else if (*p == '0') s.zero = true;
            else break;
        }
        if (*p == '*') {
            s.width = __builtin_va_arg(args, int);
            if (s.width < 0) {          /* a minus sign here means the same as the flag */
                s.left = true;
                s.width = -s.width;
            }
            p++;
        } else {
            s.width = read_number(&p);
        }
        if (*p == '.') {
            p++;
            if (*p == '*') {
                s.precision = __builtin_va_arg(args, int);
                if (s.precision < 0) s.precision = -1;
                p++;
            } else {
                s.precision = read_number(&p);
            }
        }

        bool has_size = true;
        if (!strncmp(p, "I64", 3)) { s.bits = 64; p += 3; }
        else if (!strncmp(p, "I32", 3)) p += 3;
        else if (!strncmp(p, "ll", 2)) { s.bits = 64; p += 2; }
        else if (*p == 'l') p++;        /* long is 32-bit on Windows */
        else if (*p == 'h' && p[1] != 'h') { s.bits = 16; p++; }
        else has_size = false;

        switch (*p) {
        case 'd': case 'i': case 'u': case 'x': case 'X': case 'o':
            put_integer(&out, s, *p, s.bits == 64 ? __builtin_va_arg(args, uint64_t)
                                                  : __builtin_va_arg(args, uint32_t));
            continue;
        case 'f': {
            if (has_size) break;
            double value = __builtin_va_arg(args, double);
            if (!isfinite(value)) die("printf: %f of infinity or NaN is not supported");
            put_float(&out, s, value);
            continue;
        }
        case 'c': {
            if (has_size) break;        /* %lc takes a wide character */
            char c = (char)__builtin_va_arg(args, int);
            put_field(&out, &s, "", 0, &c, 1);
            continue;
        }
        case 's': {
            if (has_size) break;
            const char *text = __builtin_va_arg(args, const char *);
            if (!text) text = "(null)";
            size_t most = s.precision < 0 ? 0x7FFFFFFF : (size_t)s.precision;
            put_field(&out, &s, "", 0, text, (int)strnlen(text, most));
            continue;
        }
        case 'p':                       /* always all 16 digits */
            if (has_size) break;
            s.bits = 64;
            s.precision = 16;
            put_integer(&out, s, 'X', __builtin_va_arg(args, uint64_t));
            continue;
        case '%':
            put(&out, '%');
            continue;
        }
        unsupported(start, *p ? p + 1 : p);
    }
    return out.count;
}
