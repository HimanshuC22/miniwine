/* Prints the error each wrong use of the module functions gives. Microsoft's pages do
 * not name them, so this is meant to be compared with real Windows. */
#include "print.h"

static void show(const char *label, BOOL worked)
{
    DWORD error = GetLastError();
    print(label);
    print(worked ? ": worked" : ": failed, error ");
    if (!worked) print_number(error);
    print("\r\n");
    SetLastError(0);
}

void start(void)
{
    char buf[10];
    HMODULE k = GetModuleHandleA("kernel32.dll"), bad = (HMODULE)0x10000;
    SetLastError(0);

    show("handle of a missing DLL", GetModuleHandleA("no_such_file.dll") != NULL);
    show("handle of an empty name", GetModuleHandleA("") != NULL);
    show("handle of kernel32 with a final dot", GetModuleHandleA("kernel32.") != NULL);
    show("load a missing DLL", LoadLibraryA("no_such_file.dll") != NULL);
    show("load an empty name", LoadLibraryA("") != NULL);
    show("load NULL", LoadLibraryA(NULL) != NULL);
    show("missing function", GetProcAddress(k, "NoSuchFunction") != NULL);
    show("missing number", GetProcAddress(k, (const char *)0xFFFF) != NULL);
    show("function of the program", GetProcAddress(NULL, "WriteFile") != NULL);
    show("function of a bad handle", GetProcAddress(bad, "WriteFile") != NULL);
    show("free NULL", FreeLibrary(NULL));
    show("free a bad handle", FreeLibrary(bad));
    show("name of a bad handle", GetModuleFileNameA(bad, buf, sizeof buf) != 0);
    show("name with size 0", GetModuleFileNameA(NULL, buf, 0) != 0);
    ExitProcess(0);
}
