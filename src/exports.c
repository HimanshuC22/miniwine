#include "exports.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "kernel32/kernel32.h"
#include "msvcrt/msvcrt.h"

/* Adding a Windows function ends with adding its row here. */
typedef struct { const char *dll, *name; void *func; } Export;

/* DLL names are lowercase here, because --list-exports prints them as they are. */
static const Export exports[] = {
    { "kernel32.dll", "GetStdHandle", my_GetStdHandle },
    { "kernel32.dll", "WriteFile",    my_WriteFile },
    { "kernel32.dll", "CreateFileA", my_CreateFileA },
    { "kernel32.dll", "CreateFileW", my_CreateFileW },
    { "kernel32.dll", "CloseHandle", my_CloseHandle },
    { "kernel32.dll", "ReadFile", my_ReadFile },
    { "kernel32.dll", "GetFileSizeEx", my_GetFileSizeEx },
    { "kernel32.dll", "SetFilePointerEx", my_SetFilePointerEx },
    { "kernel32.dll", "GetFileType", my_GetFileType },
    { "kernel32.dll", "DeleteFileA", my_DeleteFileA },
    { "kernel32.dll", "DeleteFileW", my_DeleteFileW },
    { "kernel32.dll", "GetFileAttributesA", my_GetFileAttributesA },
    { "kernel32.dll", "GetFileAttributesW", my_GetFileAttributesW },
    { "kernel32.dll", "VirtualAlloc", my_VirtualAlloc },
    { "kernel32.dll", "VirtualFree", my_VirtualFree },
    { "kernel32.dll", "VirtualProtect", my_VirtualProtect },
    { "kernel32.dll", "VirtualQuery", my_VirtualQuery },
    { "kernel32.dll", "GetSystemInfo", my_GetSystemInfo },
    { "kernel32.dll", "GetProcessHeap", my_GetProcessHeap },
    { "kernel32.dll", "HeapCreate", my_HeapCreate },
    { "kernel32.dll", "HeapAlloc", my_HeapAlloc },
    { "kernel32.dll", "HeapReAlloc", my_HeapReAlloc },
    { "kernel32.dll", "HeapFree", my_HeapFree },
    { "kernel32.dll", "HeapSize", my_HeapSize },
    { "kernel32.dll", "GetCommandLineA", my_GetCommandLineA },
    { "kernel32.dll", "GetCommandLineW", my_GetCommandLineW },
    { "kernel32.dll", "GetEnvironmentVariableA", my_GetEnvironmentVariableA },
    { "kernel32.dll", "GetEnvironmentVariableW", my_GetEnvironmentVariableW },
    { "kernel32.dll", "GetStartupInfoA", my_GetStartupInfoA },
    { "kernel32.dll", "GetStartupInfoW", my_GetStartupInfoW },
    { "kernel32.dll", "GetModuleHandleA", my_GetModuleHandleA },
    { "kernel32.dll", "GetModuleHandleW", my_GetModuleHandleW },
    { "kernel32.dll", "GetModuleFileNameA", my_GetModuleFileNameA },
    { "kernel32.dll", "GetModuleFileNameW", my_GetModuleFileNameW },
    { "kernel32.dll", "GetProcAddress", my_GetProcAddress },
    { "kernel32.dll", "LoadLibraryA", my_LoadLibraryA },
    { "kernel32.dll", "FreeLibrary", my_FreeLibrary },
    { "kernel32.dll", "InitializeCriticalSection", my_InitializeCriticalSection },
    { "kernel32.dll", "DeleteCriticalSection", my_DeleteCriticalSection },
    { "kernel32.dll", "EnterCriticalSection", my_EnterCriticalSection },
    { "kernel32.dll", "LeaveCriticalSection", my_LeaveCriticalSection },
    { "kernel32.dll", "Sleep", my_Sleep },
    { "kernel32.dll", "TlsGetValue", my_TlsGetValue },
    { "kernel32.dll", "MultiByteToWideChar", my_MultiByteToWideChar },
    { "kernel32.dll", "WideCharToMultiByte", my_WideCharToMultiByte },
    { "kernel32.dll", "GetCPInfo", my_GetCPInfo },
    { "kernel32.dll", "SetUnhandledExceptionFilter", my_SetUnhandledExceptionFilter },
    { "kernel32.dll", "ExitProcess",  my_ExitProcess },
    { "kernel32.dll", "GetLastError", my_GetLastError },
    { "kernel32.dll", "SetLastError", my_SetLastError },
    { "kernel32.dll", "GetCurrentThreadId", my_GetCurrentThreadId },

    { "msvcrt.dll", "__getmainargs", my___getmainargs },
    { "msvcrt.dll", "__set_app_type", my___set_app_type },
    { "msvcrt.dll", "__setusermatherr", my___setusermatherr },
    { "msvcrt.dll", "_initterm", my__initterm },
    { "msvcrt.dll", "_amsg_exit", my__amsg_exit },
    { "msvcrt.dll", "atexit", my_atexit },
    { "msvcrt.dll", "_cexit", my__cexit },
    { "msvcrt.dll", "exit", my_exit },
    { "msvcrt.dll", "abort", my_abort },
    { "msvcrt.dll", "signal", my_signal },
    { "msvcrt.dll", "_lock", my__lock },
    { "msvcrt.dll", "_unlock", my__unlock },
    { "msvcrt.dll", "__iob_func", my___iob_func },
    { "msvcrt.dll", "fopen", my_fopen },
    { "msvcrt.dll", "fclose", my_fclose },
    { "msvcrt.dll", "fflush", my_fflush },
    { "msvcrt.dll", "setvbuf", my_setvbuf },
    { "msvcrt.dll", "fgets", my_fgets },
    { "msvcrt.dll", "fputc", my_fputc },
    { "msvcrt.dll", "fputs", my_fputs },
    { "msvcrt.dll", "fwrite", my_fwrite },
    { "msvcrt.dll", "putchar", my_putchar },
    { "msvcrt.dll", "puts", my_puts },
    { "msvcrt.dll", "printf", my_printf },
    { "msvcrt.dll", "fprintf", my_fprintf },
    { "msvcrt.dll", "vfprintf", my_vfprintf },
    { "msvcrt.dll", "remove", my_remove },
    { "msvcrt.dll", "_errno", my__errno },
    { "msvcrt.dll", "strerror", my_strerror },
    { "msvcrt.dll", "strlen", my_strlen },
    { "msvcrt.dll", "wcslen", my_wcslen },
    { "msvcrt.dll", "strncmp", my_strncmp },
    { "msvcrt.dll", "memcpy", my_memcpy },
    { "msvcrt.dll", "malloc", my_malloc },
    { "msvcrt.dll", "calloc", my_calloc },
    { "msvcrt.dll", "free", my_free },
    { "msvcrt.dll", "localeconv", my_localeconv },
    { "msvcrt.dll", "___lc_codepage_func", my____lc_codepage_func },
    { "msvcrt.dll", "___mb_cur_max_func", my____mb_cur_max_func },
    { "msvcrt.dll", "__C_specific_handler", my___C_specific_handler },

    /* Variables. The program gets the address, just as for a function. */
    { "msvcrt.dll", "_fmode", &my__fmode },
    { "msvcrt.dll", "_commode", &my__commode },
    { "msvcrt.dll", "__initenv", &my___initenv },
};

void *find_export(const char *dll, const char *name)
{
    for (size_t i = 0; i < sizeof exports / sizeof *exports; i++)
        if (!strcasecmp(exports[i].dll, dll) && !strcmp(exports[i].name, name))
            return exports[i].func;
    return NULL;
}

bool have_dll(const char *dll)
{
    for (size_t i = 0; i < sizeof exports / sizeof *exports; i++)
        if (!strcasecmp(exports[i].dll, dll)) return true;
    return false;
}

static int compare_exports(const void *a, const void *b)
{
    const Export *x = a, *y = b;
    int order = strcmp(x->dll, y->dll);
    return order ? order : strcmp(x->name, y->name);
}

void list_exports(void)
{
    Export sorted[sizeof exports / sizeof *exports];
    memcpy(sorted, exports, sizeof exports);
    qsort(sorted, sizeof sorted / sizeof *sorted, sizeof *sorted, compare_exports);
    for (size_t i = 0; i < sizeof sorted / sizeof *sorted; i++)
        printf("%s!%s\n", sorted[i].dll, sorted[i].name);
}
