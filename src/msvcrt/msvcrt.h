/* Our versions of functions from msvcrt.dll, the C runtime. */
#ifndef MINIWINE_MSVCRT_H
#define MINIWINE_MSVCRT_H

#include <stdbool.h>
#include <stddef.h>

#include "win.h"

/* A function in the .exe that takes and returns nothing. */
typedef void (WINAPI *Callback)(void);

/* ---------- Shared inside the runtime ---------- */

/* Error numbers as msvcrt has them. Most are the same as on Linux. */
enum { CRT_ENOENT = 2, CRT_EBADF = 9, CRT_ENOMEM = 12, CRT_EACCES = 13, CRT_EEXIST = 17,
       CRT_EINVAL = 22, CRT_EMFILE = 24, CRT_ENOSPC = 28 };
void set_errno(int crt_error);
void set_errno_from_linux(int linux_error);
void set_errno_from_windows(uint32_t windows_error);

/* Formats as printf does, giving each character to put. Returns how many there were.
 * Stops the program if the format uses something we do not have. */
int format(void (*put)(void *to, char c), void *to, const char *text, __builtin_ms_va_list args);

/* Splits a command line into an array that ends with NULL, by Microsoft's rules. */
char **split_command_line(const char *line, int *count);

/* ---------- startup.c ---------- */

/* Variables, not functions: programs use their addresses. */
extern int32_t my__fmode, my__commode;
extern char **my___initenv;

WINAPI int32_t my___getmainargs(int32_t *argc, char ***argv, char ***env, int32_t wildcards, void *info);
WINAPI void my___set_app_type(int32_t type);
WINAPI void my___setusermatherr(void *handler);
WINAPI void my__initterm(Callback *start, Callback *end);
WINAPI void my__amsg_exit(int32_t number);
WINAPI int32_t my_atexit(Callback function);
WINAPI void my__cexit(void);
WINAPI void my_exit(int32_t code);
WINAPI void my_abort(void);
WINAPI void *my_signal(int32_t number, void *handler);
WINAPI void my__lock(int32_t number);
WINAPI void my__unlock(int32_t number);

/* ---------- stdio.c ---------- */

typedef struct CrtFile CrtFile;
WINAPI CrtFile *my___iob_func(void);
WINAPI CrtFile *my_fopen(const char *name, const char *mode);
WINAPI int32_t my_fclose(CrtFile *file);
WINAPI int32_t my_fflush(CrtFile *file);
WINAPI int32_t my_setvbuf(CrtFile *file, char *buf, int32_t mode, uint64_t size);
WINAPI char *my_fgets(char *buf, int32_t size, CrtFile *file);
WINAPI int32_t my_fputc(int32_t c, CrtFile *file);
WINAPI int32_t my_fputs(const char *text, CrtFile *file);
WINAPI uint64_t my_fwrite(const void *from, uint64_t size, uint64_t count, CrtFile *file);
WINAPI int32_t my_putchar(int32_t c);
WINAPI int32_t my_puts(const char *text);
WINAPI int32_t my_printf(const char *text, ...);
WINAPI int32_t my_fprintf(CrtFile *file, const char *text, ...);
WINAPI int32_t my_vfprintf(CrtFile *file, const char *text, __builtin_ms_va_list args);
WINAPI int32_t my_remove(const char *name);

/* ---------- string.c ---------- */

WINAPI int32_t *my__errno(void);
WINAPI const char *my_strerror(int32_t error);
WINAPI uint64_t my_strlen(const char *text);
WINAPI uint64_t my_wcslen(const uint16_t *text);
WINAPI int32_t my_strncmp(const char *a, const char *b, uint64_t n);
WINAPI void *my_memcpy(void *to, const void *from, uint64_t n);
WINAPI void *my_malloc(uint64_t size);
WINAPI void *my_calloc(uint64_t count, uint64_t size);
WINAPI void my_free(void *block);
WINAPI void *my_localeconv(void);
WINAPI uint32_t my____lc_codepage_func(void);
WINAPI int32_t my____mb_cur_max_func(void);

#endif
