/* Thread-local storage, set up by hand as the PE format describes: a template to copy,
 * somewhere to put this module's index, and functions to call before the start. */
#include <windows.h>
#include <intrin.h>

static const char template[] = "template";
static DWORD tls_index = 1234;
static int calls;
static BOOL arguments_ok;
extern IMAGE_DOS_HEADER __ImageBase;

static void NTAPI callback(void *module, DWORD reason, void *reserved)
{
    if (reason == DLL_PROCESS_ATTACH) {
        calls++;
        arguments_ok = module == &__ImageBase && !reserved;
    } else if (reason == DLL_PROCESS_DETACH) {
        DWORD n;
        WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), "detach\r\n", 8, &n, NULL);
    }
}

static PIMAGE_TLS_CALLBACK callbacks[] = { callback, callback, NULL };

/* The linker looks for this name and points the PE header at it. */
const IMAGE_TLS_DIRECTORY64 _tls_used = {
    (ULONGLONG)template, (ULONGLONG)(template + sizeof template),
    (ULONGLONG)&tls_index, (ULONGLONG)callbacks, 8, .Characteristics = 0,
};

void start(void)
{
    if (tls_index == 1234) ExitProcess(1);
    if (calls != 2 || !arguments_ok) ExitProcess(2);

    char *block = ((char **)__readgsqword(0x58))[tls_index];
    for (DWORD i = 0; i < sizeof template; i++)
        if (block[i] != template[i]) ExitProcess(3);
    for (DWORD i = 0; i < 8; i++)
        if (block[sizeof template + i]) ExitProcess(4);
    block[0] = 'X';                     /* a copy, so the template must not change */
    if (template[0] != 't') ExitProcess(5);
    ExitProcess(0);
}
