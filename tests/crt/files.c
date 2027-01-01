/* malloc and files. In text mode, which is the default, \n is stored as \r\n and
 * Ctrl+Z ends the file when reading. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char name[] = "miniwine_crt.txt";

static void show(const char *mode)
{
    char *line = malloc(100);
    FILE *f = fopen(name, mode);
    printf("%s:", mode);
    while (fgets(line, 100, f)) {
        for (char *p = line; *p; p++) {
            if (*p < ' ') printf(" %d", *p);
            else printf(" %c", *p);
        }
        printf(" |");
    }
    printf("\n");
    fclose(f);
    free(line);
}

int main(void)
{
    FILE *f = fopen(name, "w");
    if (!f) return 1;
    fprintf(f, "line %d\n", 1);
    fputs("two\n", f);
    if (fclose(f)) return 2;
    show("r");
    show("rb");

    f = fopen(name, "ab");
    fputs("x\ny\032z", f);
    fclose(f);
    show("r");
    show("rb");

    /* A short buffer takes a line in pieces. */
    char piece[4];
    f = fopen(name, "r");
    while (fgets(piece, sizeof piece, f)) printf("[%d]", (int)strlen(piece));
    printf("\n");
    fclose(f);

    if (remove(name)) return 3;
    errno = 0;
    f = fopen(name, "r");
    printf("open missing: %s, errno %d, %s\n", f ? "opened" : "failed", errno, strerror(errno));
    errno = 0;
    int result = remove(name);
    printf("remove missing: %d, errno %d\n", result, errno);
    errno = 0;
    f = fopen(".", "r");
    printf("open a folder: %s, errno %d\n", f ? "opened" : "failed", errno);

    int *numbers = calloc(1000, sizeof *numbers);
    int sum = 0;
    for (int i = 0; i < 1000; i++) sum += numbers[i];
    printf("calloc sum %d\n", sum);
    free(numbers);
    return 0;
}
