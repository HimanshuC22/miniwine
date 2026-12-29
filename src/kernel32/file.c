#define _GNU_SOURCE
#include "kernel32/kernel32.h"

#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include "handles.h"
#include "path.h"
#include "text.h"
#include "thread.h"

#define GENERIC_READ  0x80000000u
#define GENERIC_WRITE 0x40000000u
enum { CREATE_NEW = 1, CREATE_ALWAYS, OPEN_EXISTING, OPEN_ALWAYS, TRUNCATE_EXISTING };
enum {
    ATTRIBUTE_READONLY  = 0x01,
    ATTRIBUTE_DIRECTORY = 0x10,
    ATTRIBUTE_ARCHIVE   = 0x20,         /* what Windows gives an ordinary new file */
    ATTRIBUTE_NORMAL    = 0x80,
    FLAG_SEQUENTIAL     = 0x08000000,   /* these two are only hints about speed */
    FLAG_RANDOM         = 0x10000000,
    FLAG_OVERLAPPED     = 0x40000000,
};
enum { TYPE_UNKNOWN, TYPE_DISK, TYPE_CHAR, TYPE_PIPE };

#define INVALID_ATTRIBUTES 0xFFFFFFFFu

/* Functions returning BOOL end with `return fail(...)` when something goes wrong. */
static int32_t fail(uint32_t error)
{
    current_teb()->last_error = error;
    return 0;
}

static int32_t not_supported(const char *what)
{
    fprintf(stderr, "miniwine: not supported: %s\n", what);
    return fail(ERROR_NOT_SUPPORTED);
}

/* ---------- File names ---------- */

/* Both return false, with the last error set, if there is no usable path. */
static bool path_from_a(const char *name, bool folder_ok, char out[PATH_MAX])
{
    if (!name) return fail(ERROR_PATH_NOT_FOUND);
    /* What bytes above 127 mean depends on the Windows language settings. Guessing
     * would create files with the wrong names. */
    for (const char *p = name; *p; p++)
        if ((unsigned char)*p > 127) {
            fprintf(stderr, "miniwine: refused a non-ASCII name given to an A function\n");
            return fail(ERROR_INVALID_NAME);
        }
    uint32_t error = linux_path(name, folder_ok, out);
    return error ? fail(error) : true;
}

static bool path_from_w(const uint16_t *name, bool folder_ok, char out[PATH_MAX])
{
    char utf8[PATH_MAX];
    if (!name) return fail(ERROR_PATH_NOT_FOUND);
    if (!utf16_to_utf8(name, utf8, sizeof utf8)) {
        fprintf(stderr, "miniwine: refused a name that is too long or not valid UTF-16\n");
        return fail(ERROR_INVALID_NAME);
    }
    uint32_t error = linux_path(utf8, folder_ok, out);
    return error ? fail(error) : true;
}

/* ---------- Opening and closing ---------- */

/* Opens the file and says whether it was there before. Returns -1 with errno set. */
static int open_file(const char *path, uint32_t mode, int flags, mode_t permissions, bool *existed)
{
    int fd;
    *existed = false;
    if (mode != CREATE_NEW) {
        if (mode == CREATE_ALWAYS || mode == TRUNCATE_EXISTING) flags |= O_TRUNC;
        fd = open(path, flags);
        *existed = fd >= 0;
        if (fd >= 0 || errno != ENOENT) return fd;
        if (mode == OPEN_EXISTING || mode == TRUNCATE_EXISTING) return -1;
    }
    /* O_EXCL makes this fail if the file has just appeared, so existed is right. */
    return open(path, flags | O_CREAT | O_EXCL, permissions);
}

/* Names what a CreateFile call asks for that we do not have, or returns NULL. */
static const char *unsupported_request(uint32_t access, uint32_t flags, void *template)
{
    const uint32_t known = ATTRIBUTE_READONLY | ATTRIBUTE_ARCHIVE | ATTRIBUTE_NORMAL |
                           FLAG_SEQUENTIAL | FLAG_RANDOM;
    if (flags & FLAG_OVERLAPPED) return "overlapped (asynchronous) files";
    if (flags & ~known) return "this CreateFile flag or attribute";
    if (access & ~(GENERIC_READ | GENERIC_WRITE)) return "CreateFile access other than generic read and write";
    if (template) return "CreateFile template files";
    return NULL;
}

static void *create_file(const char *path, uint32_t access, uint32_t mode, uint32_t flags,
                         void *template)
{
    bool can_read = access & GENERIC_READ, can_write = access & GENERIC_WRITE;
    if (mode < CREATE_NEW || mode > TRUNCATE_EXISTING || (mode == TRUNCATE_EXISTING && !can_write)) {
        fail(ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE;
    }
    const char *problem = unsupported_request(access, flags, template);
    if (problem) {
        not_supported(problem);
        return INVALID_HANDLE;
    }

    /* CREATE_ALWAYS empties the file even for a program that only asked to read, and
     * Linux needs write access for that. The handle still remembers what was asked. */
    int linux_flags = !can_write && mode != CREATE_ALWAYS ? O_RDONLY :
                      !can_write || can_read ? O_RDWR : O_WRONLY;
    bool existed;
    int fd = open_file(path, mode, linux_flags | O_CLOEXEC,
                       flags & ATTRIBUTE_READONLY ? 0444 : 0666, &existed);
    if (fd < 0) {
        fail(windows_error(errno));
        return INVALID_HANDLE;
    }

    struct stat st;
    if (fstat(fd, &st) || S_ISDIR(st.st_mode)) {
        close(fd);
        fail(ERROR_ACCESS_DENIED);      /* opening a folder needs a flag we refuse */
        return INVALID_HANDLE;
    }

    void *handle = new_handle((Handle){ HANDLE_FILE, fd, can_read, can_write });
    if (!handle) {
        close(fd);
        fail(ERROR_TOO_MANY_OPEN_FILES);
        return INVALID_HANDLE;
    }
    /* These two succeed either way, so the last error says which way it was. */
    if (mode == CREATE_ALWAYS || mode == OPEN_ALWAYS)
        current_teb()->last_error = existed ? ERROR_ALREADY_EXISTS : 0;
    return handle;
}

/* The share argument is ignored: see the known limits in PLAN.md. */
WINAPI void *my_CreateFileA(const char *name, uint32_t access, uint32_t share, void *security,
                            uint32_t mode, uint32_t flags, void *template)
{
    (void)share, (void)security;
    char path[PATH_MAX];
    if (!path_from_a(name, false, path)) return INVALID_HANDLE;
    TRACE("CreateFileA(%s, access=0x%x, mode=%u)\n", path, access, mode);
    return create_file(path, access, mode, flags, template);
}

WINAPI void *my_CreateFileW(const uint16_t *name, uint32_t access, uint32_t share, void *security,
                            uint32_t mode, uint32_t flags, void *template)
{
    (void)share, (void)security;
    char path[PATH_MAX];
    if (!path_from_w(name, false, path)) return INVALID_HANDLE;
    TRACE("CreateFileW(%s, access=0x%x, mode=%u)\n", path, access, mode);
    return create_file(path, access, mode, flags, template);
}

WINAPI int32_t my_CloseHandle(void *handle)
{
    TRACE("CloseHandle(%p)\n", handle);
    Handle *h = find_handle(handle);
    if (!h) return fail(ERROR_INVALID_HANDLE);
    /* Descriptors 0 to 2 stay open. Linux would give the number to the next file
     * opened, and our own error messages would then be written into that file. */
    if (h->type == HANDLE_FILE) close(h->fd);
    h->type = HANDLE_FREE;
    return 1;
}

/* ---------- Reading and writing ---------- */

WINAPI int32_t my_ReadFile(void *handle, void *buf, uint32_t len, uint32_t *read_count,
                           void *overlapped)
{
    TRACE("ReadFile(handle=%p, len=%u)\n", handle, len);
    if (read_count) *read_count = 0;
    Handle *h = find_handle(handle);
    if (!h) return fail(ERROR_INVALID_HANDLE);
    if (!h->can_read) return fail(ERROR_ACCESS_DENIED);
    if (overlapped) return not_supported("ReadFile with an OVERLAPPED structure");

    ssize_t n;
    do n = read(h->fd, buf, len);
    while (n < 0 && errno == EINTR);
    if (n < 0) return fail(windows_error(errno));

    /* The end of a file is a success with nothing read, but a pipe that the other
     * side has closed is an error. */
    struct stat st;
    if (n == 0 && len && !fstat(h->fd, &st) && S_ISFIFO(st.st_mode)) return fail(ERROR_BROKEN_PIPE);
    if (read_count) *read_count = (uint32_t)n;
    return 1;
}

WINAPI int32_t my_WriteFile(void *handle, const void *buf, uint32_t len,
                            uint32_t *written, void *overlapped)
{
    TRACE("WriteFile(handle=%p, len=%u)\n", handle, len);
    if (written) *written = 0;
    Handle *h = find_handle(handle);
    if (!h) return fail(ERROR_INVALID_HANDLE);
    if (!h->can_write) return fail(ERROR_ACCESS_DENIED);
    if (overlapped) return not_supported("WriteFile with an OVERLAPPED structure");

    /* Linux may write only part of the data; Windows programs expect all of it. */
    uint32_t done = 0;
    while (done < len) {
        ssize_t n = write(h->fd, (const char *)buf + done, len - done);
        if (n < 0 && errno == EINTR) continue;
        if (n < 0) return fail(windows_error(errno));
        done += (uint32_t)n;
        if (written) *written = done;
    }
    return 1;
}

/* ---------- Size, position and type ---------- */

WINAPI int32_t my_GetFileSizeEx(void *handle, int64_t *size)
{
    TRACE("GetFileSizeEx(%p)\n", handle);
    Handle *h = find_handle(handle);
    struct stat st;
    if (!h) return fail(ERROR_INVALID_HANDLE);
    if (!size) return fail(ERROR_INVALID_PARAMETER);
    if (fstat(h->fd, &st)) return fail(windows_error(errno));
    if (!S_ISREG(st.st_mode)) return fail(ERROR_INVALID_FUNCTION);
    *size = st.st_size;
    return 1;
}

WINAPI int32_t my_SetFilePointerEx(void *handle, int64_t distance, int64_t *new_position,
                                   uint32_t method)
{
    TRACE("SetFilePointerEx(%p, %lld, method=%u)\n", handle, (long long)distance, method);
    static const int whence[] = { SEEK_SET, SEEK_CUR, SEEK_END };
    Handle *h = find_handle(handle);
    if (!h) return fail(ERROR_INVALID_HANDLE);
    if (method > 2) return fail(ERROR_INVALID_PARAMETER);
    off_t position = lseek(h->fd, distance, whence[method]);
    /* With a valid method, EINVAL means the result would be before the start. */
    if (position < 0) return fail(errno == EINVAL ? ERROR_NEGATIVE_SEEK : windows_error(errno));
    if (new_position) *new_position = position;
    return 1;
}

WINAPI uint32_t my_GetFileType(void *handle)
{
    TRACE("GetFileType(%p)\n", handle);
    Handle *h = find_handle(handle);
    struct stat st;
    if (!h) { fail(ERROR_INVALID_HANDLE); return TYPE_UNKNOWN; }
    if (fstat(h->fd, &st)) { fail(windows_error(errno)); return TYPE_UNKNOWN; }
    if (S_ISREG(st.st_mode)) return TYPE_DISK;
    if (S_ISCHR(st.st_mode)) return TYPE_CHAR;
    if (S_ISFIFO(st.st_mode) || S_ISSOCK(st.st_mode)) return TYPE_PIPE;
    /* Unknown is also the answer on failure, so a real one must clear the error. */
    current_teb()->last_error = 0;
    return TYPE_UNKNOWN;
}

/* ---------- Files by name ---------- */

/* Linux permissions are not Windows attributes. The nearest match for read-only is
 * a file that nobody has permission to write. */
static bool is_readonly(const struct stat *st) { return !(st->st_mode & 0222); }

static int32_t delete_file(const char *path)
{
    struct stat st;
    TRACE("DeleteFile(%s)\n", path);
    if (lstat(path, &st)) return fail(windows_error(errno));
    /* Linux would delete a read-only file. Windows does not. */
    if (S_ISDIR(st.st_mode) || (S_ISREG(st.st_mode) && is_readonly(&st))) return fail(ERROR_ACCESS_DENIED);
    if (unlink(path)) return fail(windows_error(errno));
    return 1;
}

WINAPI int32_t my_DeleteFileA(const char *name)
{
    char path[PATH_MAX];
    return path_from_a(name, false, path) && delete_file(path);
}

WINAPI int32_t my_DeleteFileW(const uint16_t *name)
{
    char path[PATH_MAX];
    return path_from_w(name, false, path) && delete_file(path);
}

static uint32_t file_attributes(const char *path)
{
    struct stat st;
    TRACE("GetFileAttributes(%s)\n", path);
    if (stat(path, &st)) {
        fail(windows_error(errno));
        return INVALID_ATTRIBUTES;
    }
    if (S_ISDIR(st.st_mode)) return ATTRIBUTE_DIRECTORY;
    return ATTRIBUTE_ARCHIVE | (is_readonly(&st) ? ATTRIBUTE_READONLY : 0);
}

WINAPI uint32_t my_GetFileAttributesA(const char *name)
{
    char path[PATH_MAX];
    return path_from_a(name, true, path) ? file_attributes(path) : INVALID_ATTRIBUTES;
}

WINAPI uint32_t my_GetFileAttributesW(const uint16_t *name)
{
    char path[PATH_MAX];
    return path_from_w(name, true, path) ? file_attributes(path) : INVALID_ATTRIBUTES;
}
