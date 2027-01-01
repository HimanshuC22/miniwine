/* Prints the message for each errno value, to compare with real Windows. */
#include <stdio.h>
#include <string.h>

int main(void)
{
    for (int i = 0; i <= 44; i++) printf("%d %s\n", i, strerror(i));
    return 0;
}
