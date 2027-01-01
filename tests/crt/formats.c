/* Prints many printf formats, to compare with real Windows. mingw normally puts its
 * own printf in the .exe. This asks for the one in msvcrt.dll, which is ours here. */
#define __USE_MINGW_ANSI_STDIO 0
#include <limits.h>
#include <stdio.h>

#pragma GCC diagnostic ignored "-Wformat"
#pragma GCC diagnostic ignored "-Wformat-extra-args"
#pragma GCC diagnostic ignored "-Wformat-overflow"

int main(void)
{
    printf("1 [%d] [%5d] [%-5d] [%05d] [%+d] [% d] [%i]\n", 42, 42, 42, 42, 42, 42, -42);
    printf("2 [%.3d] [%6.3d] [%-6.3d] [%06.3d] [%+.3d] [%.0d] [%05d]\n", 7, 7, 7, 7, 7, 0, -42);
    printf("3 [%d] [%d] [%u] [%u]\n", INT_MIN, INT_MAX, UINT_MAX, 0);
    printf("4 [%x] [%X] [%#x] [%#X] [%#x] [%08x] [%#08x] [%o] [%#o]\n", 255, 255, 255, 255, 0, 255, 255, 8, 8);
    printf("5 [%ld] [%lu] [%lx] [%lld] [%llx] [%I64d] [%I64u]\n", -1L, 1UL, -1L, LLONG_MIN, 1LL << 40, -5LL, ~0ULL);
    printf("6 [%hd] [%hu] [%hx]\n", 70000, 70000, -1);
    printf("7 [%c] [%3c] [%-3c] [%%]\n", 'a', 'b', 'c');
    printf("8 [%s] [%6s] [%-6s] [%.2s] [%6.2s] [%s] [%.3s]\n", "abc", "abc", "abc", "abc", "abc", (char *)NULL, (char *)NULL);
    printf("9 [%*d] [%*d] [%-*d] [%.*s] [%.*d]\n", 5, 1, -5, 2, 5, 3, 2, "abcd", 3, 4);
    printf("10 [%p] [%p] [%20p]\n", (void *)0x1234abcd, NULL, (void *)0x10);
    printf("11 [%f] [%f] [%f] [%f]\n", 1.5, -2.25, 0.0, -0.0);
    printf("12 [%.2f] [%.2f] [%.2f] [%.1f] [%.1f]\n", 0.125, 2.675, 1.005, 0.25, 0.35);
    printf("13 [%.0f] [%.0f] [%.0f] [%.0f] [%#.0f]\n", 0.5, 1.5, 2.5, 99.5, 3.0);
    printf("14 [%10.3f] [%-10.3f] [%010.3f] [%+.1f] [% .1f]\n", 3.14159, 3.14159, -3.14159, 9.96, 9.94);
    printf("15 [%f] [%.3f] [%f] [%.10f]\n", 1e20, 1e-10, 123456789.125, 1.0 / 3);
    printf("16 [%.20f] [%.1f] [%.25f]\n", 0.1, 1e25, 1.0 / 3);
    int n = printf("17 count\n");
    printf("18 [%d]\n", n);
    return 0;
}
