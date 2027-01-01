#define _GNU_SOURCE
#include "kernel32/kernel32.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/mman.h>

#include "exports.h"
#include "pe.h"
#include "startup.h"
#include "text.h"

#define SYSTEM_FOLDER "C:\\Windows\\System32\\"

/* A DLL that we provide. There is no file, so the handle is just an address nobody
 * else can have: memory that is reserved and never usable. A program that tries to
 * look inside the DLL crashes there, instead of reading something meaningless. */
typedef struct Module Module;
struct Module {
    Module *next;
    void   *handle;
    char   *name;                       /* such as kernel32.dll, in lowercase */
};
static Module *modules;

static Module *built_in_module(const char *name)
{
    for (Module *m = modules; m; m = m->next)
        if (!strcasecmp(m->name, name)) return m;
    if (!have_dll(name)) return NULL;

    Module *m = malloc(sizeof *m);
    if (!m || !(m->name = strdup(name))) die("out of memory");
    for (char *p = m->name; *p; p++)
        if (*p >= 'A' && *p <= 'Z') *p |= 32;
    m->handle = mmap(NULL, 4096, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (m->handle == MAP_FAILED) die("cannot reserve memory");
    m->next = modules;
    return modules = m;
}

static Module *module_from_handle(const void *handle)
{
    for (Module *m = modules; m; m = m->next)
        if (m->handle == handle) return m;
    return NULL;
}

/* Returns the handle of the program or of a DLL we provide. Otherwise returns NULL,
 * with the last error set. */
static void *find_module(const char *name)
{
    char self[PATH_MAX], wanted[PATH_MAX];
    if (strlen(name) + sizeof ".dll" <= sizeof wanted && utf16_to_utf8(program_path(), self, sizeof self)) {
        const char *last = strrchr(name, '\\');
        strcpy(wanted, name);
        /* No extension means .dll. A dot at the end means really no extension. */
        size_t length = strlen(name);
        if (length && name[length - 1] == '.') wanted[length - 1] = 0;
        else if (!strchr(last ? last : name, '.')) strcat(wanted, ".dll");

        if (!strcasecmp(wanted, self) || !strcasecmp(wanted, strrchr(self, '\\') + 1)) return loaded_image();
        const size_t prefix = sizeof SYSTEM_FOLDER - 1;
        Module *m = built_in_module(strncasecmp(wanted, SYSTEM_FOLDER, prefix) ? wanted : wanted + prefix);
        if (m) return m->handle;
    }
    fail(ERROR_MOD_NOT_FOUND);
    return NULL;
}

WINAPI void *my_GetModuleHandleA(const char *name)
{
    TRACE("GetModuleHandleA(%s)\n", name ? name : "NULL");
    return name ? find_module(name) : loaded_image();
}

WINAPI void *my_GetModuleHandleW(const uint16_t *name)
{
    char utf8[PATH_MAX];
    if (name && !utf16_to_utf8(name, utf8, sizeof utf8)) {
        fail(ERROR_MOD_NOT_FOUND);
        return NULL;
    }
    TRACE("GetModuleHandleW(%s)\n", name ? utf8 : "NULL");
    return name ? find_module(utf8) : loaded_image();
}

/* Only finds DLLs that we provide. Loading a DLL from a file is not supported. */
WINAPI void *my_LoadLibraryA(const char *name)
{
    TRACE("LoadLibraryA(%s)\n", name ? name : "NULL");
    if (!name || !*name) {
        fail(ERROR_INVALID_PARAMETER);
        return NULL;
    }
    void *handle = find_module(name);
    if (!handle) fprintf(stderr, "miniwine: warning: the program tried to load %s, which miniwine does not have\n", name);
    return handle;
}

/* Our DLLs are part of the loader and never go away, so there is nothing to count. */
WINAPI int32_t my_FreeLibrary(void *handle)
{
    TRACE("FreeLibrary(%p)\n", handle);
    if (module_from_handle(handle) || handle == loaded_image()) return 1;
    return fail(ERROR_MOD_NOT_FOUND);
}

WINAPI void *my_GetProcAddress(void *handle, const char *name)
{
    Module *m = module_from_handle(handle);
    bool is_number = (uint64_t)name < 0x10000;      /* not a pointer at all */
    if (is_number) TRACE("GetProcAddress(%p, number %u)\n", handle, (unsigned)(uint64_t)name);
    else TRACE("GetProcAddress(%p, %s)\n", handle, name);

    if (!m) {
        /* NULL means the program itself. We do not read its own exports. */
        bool is_program = !handle || handle == loaded_image();
        fail(is_program ? ERROR_PROC_NOT_FOUND : ERROR_MOD_NOT_FOUND);
        return NULL;
    }
    void *function = is_number ? NULL : find_export(m->name, name);
    if (function) return function;

    /* Programs may ask just to see if a function exists, so this is not fatal. */
    if (is_number) fprintf(stderr, "miniwine: warning: the program asked for %s ordinal %u, which is not implemented\n",
                           m->name, (unsigned)(uint64_t)name);
    else fprintf(stderr, "miniwine: warning: the program asked for %s!%s, which is not implemented\n", m->name, name);
    fail(is_number ? ERROR_INVALID_ORDINAL : ERROR_PROC_NOT_FOUND);
    return NULL;
}

/* Returns the path of a module, which the caller frees, or NULL. */
static uint16_t *module_path(const void *handle)
{
    char utf8[PATH_MAX];
    if (!handle || handle == loaded_image()) {
        static bool warned;
        if (program_path_is_invented() && !warned)
            fprintf(stderr, "miniwine: warning: the .exe is not on drive C, so the path given to the program does not exist\n");
        warned = true;
        if (!utf16_to_utf8(program_path(), utf8, sizeof utf8)) return NULL;
        return utf8_to_utf16(utf8);
    }
    Module *m = module_from_handle(handle);
    if (!m) return NULL;
    snprintf(utf8, sizeof utf8, "%s%s", SYSTEM_FOLDER, m->name);
    return utf8_to_utf16(utf8);
}

/* Both return the length. If the buffer is too small they fill it, return its size,
 * and set the last error. */
WINAPI uint32_t my_GetModuleFileNameW(void *handle, uint16_t *buf, uint32_t size)
{
    TRACE("GetModuleFileNameW(%p, size=%u)\n", handle, size);
    uint16_t *path = module_path(handle);
    if (!path) return (uint32_t)fail(ERROR_MOD_NOT_FOUND);
    uint32_t length = (uint32_t)utf16_length(path), kept = length;
    if (length >= size) {
        fail(ERROR_INSUFFICIENT_BUFFER);
        kept = size ? size - 1 : 0;
        length = size;
    }
    if (size) {
        memcpy(buf, path, kept * sizeof *buf);
        buf[kept] = 0;
    }
    free(path);
    return length;
}

WINAPI uint32_t my_GetModuleFileNameA(void *handle, char *buf, uint32_t size)
{
    /* ASCII has as many characters as UTF-16 here, so the rules above still hold. */
    uint16_t *wide = malloc((size + 1ull) * sizeof *wide);
    if (!wide) return (uint32_t)fail(ERROR_NOT_ENOUGH_MEMORY);
    wide[0] = 0;
    uint32_t length = my_GetModuleFileNameW(handle, wide, size);
    if (size && length) {
        char *ascii = ascii_copy(wide);
        strcpy(buf, ascii);
        free(ascii);
    }
    free(wide);
    return length;
}
