/* miniwine, step 1: run a tiny 64-bit Windows .exe on Linux.
 *
 * It does what the Windows loader does:
 *   1. read the file and check its headers
 *   2. map its sections into memory
 *   3. fix addresses if it could not load where it wanted (relocations)
 *   4. connect the functions it imports to our own versions
 *   5. set memory permissions and jump to the entry point
 *
 * This is NOT a sandbox: the .exe runs with all your permissions.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/mman.h>
#include <unistd.h>

/* Windows passes arguments in rcx, rdx, r8, r9. Linux uses rdi, rsi, rdx, rcx.
 * This tells GCC/Clang to use the Windows rules for a function. */
#define WINAPI __attribute__((ms_abi))

static int trace;               /* set MINIWINE_TRACE=1 to log every call */
#define TRACE(...) do { if (trace) fprintf(stderr, "[trace] " __VA_ARGS__); } while (0)

static void die(const char *msg)
{
    fprintf(stderr, "miniwine: %s\n", msg);
    exit(1);
}

/* ---------- Our versions of the Windows functions ---------- */

static WINAPI void *my_GetStdHandle(uint32_t which)
{
    TRACE("GetStdHandle(%d)\n", (int32_t)which);
    /* Fake handles: Linux fd + 1, so that stdin (0) is not a NULL handle. */
    switch ((int32_t)which) {
    case -10: return (void *)1;     /* STD_INPUT_HANDLE  */
    case -11: return (void *)2;     /* STD_OUTPUT_HANDLE */
    case -12: return (void *)3;     /* STD_ERROR_HANDLE  */
    }
    return (void *)-1;              /* INVALID_HANDLE_VALUE */
}

static WINAPI int32_t my_WriteFile(void *handle, const void *buf, uint32_t len,
                                   uint32_t *written, void *overlapped)
{
    (void)overlapped;
    TRACE("WriteFile(handle=%p, len=%u)\n", handle, len);
    ssize_t n;
    do n = write((int)(intptr_t)handle - 1, buf, len);
    while (n < 0 && errno == EINTR);
    if (written) *written = n < 0 ? 0 : (uint32_t)n;
    return n >= 0;
}

static WINAPI void my_ExitProcess(uint32_t code)
{
    TRACE("ExitProcess(%u)\n", code);
    exit((int)code);                /* Linux keeps only the low 8 bits */
}

/* Step 2 of the project is mostly adding rows here. */
static const struct { const char *dll, *name; void *func; } exports[] = {
    { "kernel32.dll", "GetStdHandle", my_GetStdHandle },
    { "kernel32.dll", "WriteFile",    my_WriteFile },
    { "kernel32.dll", "ExitProcess",  my_ExitProcess },
};

static void *find_export(const char *dll, const char *name)
{
    for (size_t i = 0; i < sizeof exports / sizeof *exports; i++)
        if (!strcasecmp(exports[i].dll, dll) && !strcmp(exports[i].name, name))
            return exports[i].func;
    return NULL;
}

/* ---------- The PE file format (only the parts we need) ---------- */

typedef struct {
    uint16_t machine, num_sections;
    uint32_t timestamp, symtab, num_symbols;
    uint16_t opt_size, flags;
} FileHeader;

typedef struct { uint32_t rva, size; } DataDir;

typedef struct {
    uint16_t magic;
    uint8_t  linker_major, linker_minor;
    uint32_t code_size, data_size, bss_size, entry_rva, code_rva;
    uint64_t image_base;
    uint32_t section_align, file_align;
    uint16_t versions[6];
    uint32_t reserved, image_size, headers_size, checksum;
    uint16_t subsystem, dll_flags;
    uint64_t stack_reserve, stack_commit, heap_reserve, heap_commit;
    uint32_t loader_flags, num_dirs;
    DataDir  dirs[16];              /* 1 = imports, 5 = relocations */
} OptHeader64;

typedef struct {
    char     name[8];
    uint32_t mem_size, rva, file_size, file_offset;
    uint32_t unused[3], flags;
} Section;

typedef struct { uint32_t names_rva, timestamp, forwarder, dll_rva, iat_rva; } ImportDesc;

_Static_assert(sizeof(FileHeader) == 20 && sizeof(OptHeader64) == 240 &&
               sizeof(Section) == 40 && sizeof(ImportDesc) == 20, "bad PE layout");

static uint8_t *image;              /* where the .exe lives in memory */
static size_t image_size;

/* An RVA is an offset from the start of the loaded image. */
static void *at(uint64_t rva, size_t size)
{
    if (rva > image_size || size > image_size - rva)
        die("corrupt .exe: address outside the image");
    return image + rva;
}

static const char *string_at(uint64_t rva)
{
    const char *s = at(rva, 1);
    if (!memchr(s, 0, image_size - rva)) die("corrupt .exe: unterminated string");
    return s;
}

static uint8_t *read_file(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(1); }
    if (fseek(f, 0, SEEK_END)) die("cannot read file");
    long n = ftell(f);
    rewind(f);
    if (n <= 0) die("file is empty or unreadable");
    uint8_t *data = malloc((size_t)n);
    if (!data || fread(data, 1, (size_t)n, f) != (size_t)n) die("cannot read file");
    fclose(f);
    *size = (size_t)n;
    return data;
}

static void relocate(DataDir dir, uint64_t delta)
{
    if (!delta) return;             /* loaded at the address it asked for */
    if (!dir.size) die("could not load at the preferred address, and no relocations");
    for (uint32_t pos = 0; pos + 8 <= dir.size; ) {
        uint32_t *block = at((uint64_t)dir.rva + pos, 8);   /* page rva, block size */
        if (block[1] < 8 || block[1] > dir.size - pos) die("corrupt .exe: bad relocations");
        uint16_t *entry = at((uint64_t)dir.rva + pos + 8, block[1] - 8);
        for (uint32_t i = 0; i < (block[1] - 8) / 2; i++) {
            int type = entry[i] >> 12;
            if (type == 0) continue;                        /* padding */
            if (type != 10) die("unsupported relocation type");
            uint8_t *p = at((uint64_t)block[0] + (entry[i] & 0xfff), 8);
            uint64_t v;
            memcpy(&v, p, 8);
            v += delta;
            memcpy(p, &v, 8);
        }
        pos += block[1];
    }
}

static void connect_imports(DataDir dir)
{
    int missing = 0;
    if (!dir.size) return;
    for (uint64_t rva = dir.rva; ; rva += sizeof(ImportDesc)) {
        ImportDesc *d = at(rva, sizeof *d);
        if (!d->dll_rva) break;
        const char *dll = string_at(d->dll_rva);
        uint64_t names = d->names_rva ? d->names_rva : d->iat_rva;
        for (uint64_t i = 0; ; i += 8) {
            uint64_t name_ref = *(uint64_t *)at(names + i, 8);
            if (!name_ref) break;
            if (name_ref >> 63) {
                fprintf(stderr, "miniwine: missing %s ordinal %u\n", dll, (unsigned)(name_ref & 0xffff));
                missing++;
                continue;
            }
            const char *name = string_at(name_ref + 2);     /* skip 2-byte hint */
            void *func = find_export(dll, name);
            if (!func) {
                fprintf(stderr, "miniwine: missing %s!%s\n", dll, name);
                missing++;
                continue;
            }
            /* The .exe calls through this table, so it now reaches our function. */
            *(void **)at(d->iat_rva + i, 8) = func;
            TRACE("connected %s!%s\n", dll, name);
        }
    }
    if (missing) die("this program needs functions we have not written yet");
}

int main(int argc, char **argv)
{
    if (argc != 2) die("usage: ./loader program.exe");
    trace = getenv("MINIWINE_TRACE") != NULL;

    /* 1. Read the file and check its headers. */
    size_t size;
    uint8_t *file = read_file(argv[1], &size);
    if (size < 64 || memcmp(file, "MZ", 2)) die("not a Windows .exe");
    uint32_t pe;
    memcpy(&pe, file + 0x3c, 4);
    if ((uint64_t)pe + 4 + sizeof(FileHeader) + sizeof(OptHeader64) > size ||
        memcmp(file + pe, "PE\0\0", 4)) die("not a 64-bit Windows .exe");

    FileHeader fh;
    OptHeader64 opt;
    memcpy(&fh, file + pe + 4, sizeof fh);
    memcpy(&opt, file + pe + 4 + sizeof fh, sizeof opt);
    if (fh.machine != 0x8664 || opt.magic != 0x20b) die("only 64-bit x86 .exe files are supported");
    if (fh.opt_size < sizeof opt || opt.num_dirs < 6) die("unusual .exe headers");
    if (opt.section_align != 4096) die("unsupported section alignment");
    uint64_t sec_off = (uint64_t)pe + 4 + sizeof fh + fh.opt_size;
    if (sec_off + fh.num_sections * sizeof(Section) > size) die("corrupt .exe: section table");

    /* 2. Map it: reserve space, then copy each section to its place. */
    image_size = ((size_t)opt.image_size + 4095) & ~(size_t)4095;
    if (!image_size) die("corrupt .exe: empty image");
    image = mmap((void *)opt.image_base, image_size, PROT_READ | PROT_WRITE,
                 MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (image == MAP_FAILED) die("cannot reserve memory");
    TRACE("loaded at %p (wanted 0x%llx)\n", (void *)image, (unsigned long long)opt.image_base);

    if (opt.headers_size > size) die("corrupt .exe: headers");
    memcpy(at(0, opt.headers_size), file, opt.headers_size);
    Section *sec = calloc(fh.num_sections + 1u, sizeof *sec);
    if (!sec) die("out of memory");
    memcpy(sec, file + sec_off, fh.num_sections * sizeof *sec);
    for (int i = 0; i < fh.num_sections; i++) {
        if (!sec[i].mem_size) sec[i].mem_size = sec[i].file_size;
        uint32_t n = sec[i].file_size < sec[i].mem_size ? sec[i].file_size : sec[i].mem_size;
        if (n && (uint64_t)sec[i].file_offset + n > size) die("corrupt .exe: section data");
        void *dst = at(sec[i].rva, sec[i].mem_size);
        if (n) memcpy(dst, file + sec[i].file_offset, n);
        TRACE("section %-8.8s at +0x%x\n", sec[i].name, sec[i].rva);
    }
    free(file);

    /* 3 and 4. Fix addresses, then connect the imported functions. */
    relocate(opt.dirs[5], (uint64_t)image - opt.image_base);
    connect_imports(opt.dirs[1]);

    /* 5. Set permissions: code can run, data cannot. */
    for (int i = 0; i < fh.num_sections; i++) {
        uint32_t f = sec[i].flags;
        int prot = (f & 0x40000000 ? PROT_READ : 0) | (f & 0x80000000 ? PROT_WRITE : 0) |
                   (f & 0x20000000 ? PROT_EXEC : 0);
        if (mprotect(at(sec[i].rva, sec[i].mem_size), sec[i].mem_size, prot))
            die("cannot set memory permissions");
    }
    free(sec);

    if (!opt.entry_rva) die("no entry point");
    void (WINAPI *entry)(void) = (void (WINAPI *)(void))at(opt.entry_rva, 1);
    TRACE("jumping to entry point %p\n", (void *)entry);
    entry();
    return 0;
}
