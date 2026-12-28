/* Prints through a global pointer after being loaded at a different address.
 *
 * The Makefile links this to want address 0x1000. Linux does not let normal
 * programs map memory that low, so the loader has to put it somewhere else. The
 * address stored in `message` is then wrong until a relocation corrects it. */
#include <windows.h>

extern IMAGE_DOS_HEADER __ImageBase;    /* the linker puts this at the image start */

static const char text[] = "Printed through a relocated pointer\r\n";

/* volatile makes the compiler really read the pointer from memory. Otherwise it
 * could work out the address relative to the code and need no relocation. */
static const char *volatile message = text;

void start(void)
{
    DWORD written = 0;
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);

    /* If it was not moved, this test proves nothing, so report that. */
    if ((ULONG_PTR)&__ImageBase == 0x1000) ExitProcess(2);

    BOOL ok = WriteFile(out, message, sizeof(text) - 1, &written, NULL);
    ExitProcess(ok && written == sizeof(text) - 1 ? 7 : 1);
}
