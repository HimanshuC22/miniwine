#define _GNU_SOURCE
#include "pe.h"

#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

#include "exports.h"
#include "memory.h"
#include "thunks.h"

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

/* Copies a value out of the image. A corrupt file can put a table at an odd
 * address, and C does not allow reading that through an ordinary pointer. */
static void read_at(uint64_t rva, void *value, size_t size)
{
    memcpy(value, at(rva, size), size);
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
        uint32_t block[2];                                  /* page rva, block size */
        read_at((uint64_t)dir.rva + pos, block, sizeof block);
        if (block[1] < 8 || block[1] > dir.size - pos) die("corrupt .exe: bad relocations");
        for (uint32_t i = 0; i < (block[1] - 8) / 2; i++) {
            uint16_t entry;                                 /* 4-bit type, 12-bit offset */
            read_at((uint64_t)dir.rva + pos + 8 + i * 2, &entry, sizeof entry);
            int type = entry >> 12;
            if (type == 0) continue;                        /* padding */
            if (type != 10) die("unsupported relocation type");
            uint8_t *p = at((uint64_t)block[0] + (entry & 0xfff), 8);
            uint64_t v;
            memcpy(&v, p, 8);
            v += delta;
            memcpy(p, &v, 8);
        }
        pos += block[1];
    }
}

/* The import table does not say whether a name is a function or a variable. For a
 * missing variable, such as msvcrt's _fmode, the program uses the address as data:
 * it reads our thunk's bytes, or crashes writing to them. The warning printed here
 * is then the only clue. */
static void *missing_import(const char *dll, const char *name, bool strict)
{
    if (strict) {
        fprintf(stderr, "miniwine: missing %s!%s\n", dll, name);
        return NULL;
    }
    fprintf(stderr, "miniwine: warning: missing %s!%s\n", dll, name);
    return make_missing_thunk(dll, name);
}

static void connect_imports(DataDir dir, bool strict)
{
    int missing = 0;
    if (!dir.size) return;
    for (uint64_t rva = dir.rva; ; rva += sizeof(ImportDesc)) {
        ImportDesc d;
        read_at(rva, &d, sizeof d);
        if (!d.dll_rva) break;
        const char *dll = string_at(d.dll_rva);
        uint64_t names = d.names_rva ? d.names_rva : d.iat_rva;
        for (uint64_t i = 0; ; i += 8) {
            uint64_t name_ref;
            read_at(names + i, &name_ref, sizeof name_ref);
            if (!name_ref) break;
            char ordinal[24];
            const char *name;
            void *func = NULL;
            if (name_ref >> 63) {       /* imported by number, which we never have */
                snprintf(ordinal, sizeof ordinal, "ordinal %u", (unsigned)(name_ref & 0xffff));
                name = ordinal;
            } else {
                name = string_at(name_ref + 2);             /* skip 2-byte hint */
                func = find_export(dll, name);
            }
            bool found = func != NULL;
            if (!found) func = missing_import(dll, name, strict);
            if (!func) {
                missing++;
                continue;
            }
            /* The .exe calls through this table, so it now reaches our function. */
            memcpy(at((uint64_t)d.iat_rva + i, sizeof func), &func, sizeof func);
            if (found) TRACE("connected %s!%s\n", dll, name);
        }
    }
    if (missing) die("this program needs functions we have not written yet");
    seal_thunks();
}

/* Step 1. Read the file and check its headers. */
static uint8_t *read_exe(const char *path, size_t *file_size, FileHeader *fh,
                         OptHeader64 *opt, uint64_t *sections_offset)
{
    size_t size;
    uint8_t *file = read_file(path, &size);
    if (size < 64 || memcmp(file, "MZ", 2)) die("not a Windows .exe");
    uint32_t pe;
    memcpy(&pe, file + 0x3c, 4);
    if ((uint64_t)pe + 4 + sizeof(FileHeader) + sizeof(OptHeader64) > size ||
        memcmp(file + pe, "PE\0\0", 4)) die("not a 64-bit Windows .exe");

    memcpy(fh, file + pe + 4, sizeof *fh);
    memcpy(opt, file + pe + 4 + sizeof *fh, sizeof *opt);
    if (fh->machine != 0x8664 || opt->magic != 0x20b) die("only 64-bit x86 .exe files are supported");
    if (fh->opt_size < sizeof *opt || opt->num_dirs < 6) die("unusual .exe headers");
    if (opt->section_align != 4096) die("unsupported section alignment");
    *sections_offset = (uint64_t)pe + 4 + sizeof *fh + fh->opt_size;
    if (*sections_offset + fh->num_sections * sizeof(Section) > size) die("corrupt .exe: section table");
    *file_size = size;
    return file;
}

/* Step 2. Reserve space, then copy each section to its place. */
static void map_sections(const uint8_t *file, size_t size, const OptHeader64 *opt,
                         Section *sec, int num_sections)
{
    image_size = ((size_t)opt->image_size + 4095) & ~(size_t)4095;
    if (!image_size) die("corrupt .exe: empty image");
    image = mmap((void *)opt->image_base, image_size, PROT_READ | PROT_WRITE,
                 MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (image == MAP_FAILED) die("cannot reserve memory");
    TRACE("loaded at %p (wanted 0x%llx)\n", (void *)image, (unsigned long long)opt->image_base);

    if (opt->headers_size > size) die("corrupt .exe: headers");
    memcpy(at(0, opt->headers_size), file, opt->headers_size);
    for (int i = 0; i < num_sections; i++) {
        if (!sec[i].mem_size) sec[i].mem_size = sec[i].file_size;
        uint32_t n = sec[i].file_size < sec[i].mem_size ? sec[i].file_size : sec[i].mem_size;
        if (n && (uint64_t)sec[i].file_offset + n > size) die("corrupt .exe: section data");
        void *dst = at(sec[i].rva, sec[i].mem_size);
        if (n) memcpy(dst, file + sec[i].file_offset, n);
        TRACE("section %-8.8s at +0x%x\n", sec[i].name, sec[i].rva);
    }
}

/* ---------- Thread-local storage ---------- */

/* A .exe can have variables that are separate for each thread. The file holds their
 * starting values as a template. Each thread gets a copy, and finds it through its TEB.
 * All of these are full addresses, which relocate has already corrected. */
typedef struct {
    uint64_t start, end, index, callbacks;
    uint32_t zero_fill, flags;
} TlsDirectory;
_Static_assert(sizeof(TlsDirectory) == 40, "TLS directory");

typedef void (WINAPI *TlsCallback)(void *module, uint32_t reason, void *reserved);

static void *tls_block;                 /* the array has one entry: we load one module */
static uint64_t tls_callbacks;

/* Like at, but for a full address. An address before the image wraps round to a very
 * large offset, which at refuses. */
static void *at_address(uint64_t address, size_t size)
{
    return at(address - (uint64_t)image, size);
}

static void prepare_tls(DataDir dir)
{
    TlsDirectory tls;
    if (!dir.size) return;
    read_at(dir.rva, &tls, sizeof tls);
    if (tls.end < tls.start) die("corrupt .exe: thread-local storage");
    if (tls.zero_fill > 64 << 20) die("the thread-local storage is too large");

    size_t size = tls.end - tls.start;
    const void *template = size ? at_address(tls.start, size) : image;
    unsigned alignment = tls.flags >> 20 & 15;          /* 1 means 1 byte, 2 means 2, 3 means 4 */
    if (alignment > 14) die("corrupt .exe: thread-local storage");
    size_t unit = alignment > 5 ? (size_t)1 << (alignment - 1) : 16;
    if (posix_memalign(&tls_block, unit, size + tls.zero_fill + 1)) die("out of memory");
    memcpy(tls_block, template, size);
    memset((char *)tls_block + size, 0, tls.zero_fill + 1);

    /* The program reads its place in the array from here. Ours is always the first. */
    memset(at_address(tls.index, 4), 0, 4);
    tls_callbacks = tls.callbacks;
    TRACE("thread-local storage: %zu bytes, and %u of zeros\n", size, tls.zero_fill);
}

void **tls_blocks(void) { return tls_block ? &tls_block : NULL; }

void run_tls_callbacks(uint32_t reason)
{
    if (!tls_callbacks) return;
    for (uint64_t p = tls_callbacks; ; p += 8) {        /* the list ends with a 0 */
        uint64_t address;
        memcpy(&address, at_address(p, 8), 8);
        if (!address) return;
        TRACE("TLS callback %p, reason %u\n", (void *)address, reason);
        ((TlsCallback)at_address(address, 1))(image, reason, NULL);
    }
}

/* Step 5. Set permissions: code can run, data cannot. */
static void protect_sections(const Section *sec, int num_sections)
{
    track_image(image, image_size);         /* the headers stay read-only */
    for (int i = 0; i < num_sections; i++) {
        uint32_t f = sec[i].flags;
        bool execute = f & 0x20000000;
        uint32_t protection = f & 0x80000000 ? (execute ? PAGE_EXECUTE_READWRITE : PAGE_READWRITE) :
                              f & 0x40000000 ? (execute ? PAGE_EXECUTE_READ : PAGE_READONLY) :
                              execute ? PAGE_EXECUTE : PAGE_NOACCESS;
        protect_image(at(sec[i].rva, sec[i].mem_size), sec[i].mem_size, protection);
    }
}

EntryPoint load_exe(const char *path, bool strict)
{
    size_t size;
    FileHeader fh;
    OptHeader64 opt;
    uint64_t sections_offset;
    uint8_t *file = read_exe(path, &size, &fh, &opt, &sections_offset);

    Section *sec = calloc(fh.num_sections + 1u, sizeof *sec);
    if (!sec) die("out of memory");
    memcpy(sec, file + sections_offset, fh.num_sections * sizeof *sec);

    map_sections(file, size, &opt, sec, fh.num_sections);
    free(file);
    relocate(opt.dirs[5], (uint64_t)image - opt.image_base);    /* step 3 */
    connect_imports(opt.dirs[1], strict);                       /* step 4 */
    if (opt.num_dirs > 9) prepare_tls(opt.dirs[9]);
    protect_sections(sec, fh.num_sections);
    free(sec);

    if (!opt.entry_rva) die("no entry point");
    return (EntryPoint)at(opt.entry_rva, 1);
}

void *loaded_image(void)
{
    return image;
}
