/* Prints what each way of opening a file does when it exists and when it does
 * not. The output is meant to be compared with real Windows. */
#include "print.h"

static const char name[] = "miniwine_modes.txt";

static void try_mode(const char *label, DWORD mode, DWORD access, BOOL exists)
{
    DWORD n;
    LARGE_INTEGER size;

    DeleteFileA(name);
    if (exists) {
        HANDLE f = CreateFileA(name, GENERIC_WRITE, 0, NULL, CREATE_NEW, 0, NULL);
        WriteFile(f, "12345", 5, &n, NULL);
        CloseHandle(f);
    }

    SetLastError(0);
    HANDLE f = CreateFileA(name, access, 0, NULL, mode, 0, NULL);
    DWORD error = GetLastError();

    print(label);
    print(exists ? ", exists: " : ", missing: ");
    print(f == INVALID_HANDLE_VALUE ? "failed" : "opened");
    print(", error ");
    print_number(error);
    if (f != INVALID_HANDLE_VALUE) {
        print(", size ");
        if (GetFileSizeEx(f, &size)) print_number(size.LowPart);
        CloseHandle(f);
    }
    print("\r\n");
}

void start(void)
{
    for (int exists = 1; exists >= 0; exists--) {
        try_mode("CREATE_NEW", CREATE_NEW, GENERIC_WRITE, exists);
        try_mode("CREATE_ALWAYS", CREATE_ALWAYS, GENERIC_WRITE, exists);
        try_mode("CREATE_ALWAYS read-only access", CREATE_ALWAYS, GENERIC_READ, exists);
        try_mode("OPEN_EXISTING", OPEN_EXISTING, GENERIC_READ, exists);
        try_mode("OPEN_ALWAYS", OPEN_ALWAYS, GENERIC_WRITE, exists);
        try_mode("TRUNCATE_EXISTING", TRUNCATE_EXISTING, GENERIC_WRITE, exists);
        try_mode("TRUNCATE_EXISTING read-only access", TRUNCATE_EXISTING, GENERIC_READ, exists);
        try_mode("mode 6", 6, GENERIC_READ, exists);
    }
    DeleteFileA(name);
    ExitProcess(0);
}
