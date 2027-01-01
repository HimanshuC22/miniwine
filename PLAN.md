# miniwine plan

## Status

| Milestone | What it adds | Status |
|---|---|---|
| Step 1 | Loader and three functions | Done, tested on Ubuntu |
| M0 | Confirm on Fedora, git, tests | Done, tested on Fedora 45 (GCC and mingw-w64 GCC 16.2.1) |
| M1 | Tidy structure, late failure for missing functions | Done, tested on Fedora 45, including `make asan` |
| M2 | Thread and process blocks, last error | Done, tested on Fedora 45 |
| M3 | Handles and files | Done, tested on Fedora 45. `files` and `create_modes` match real Windows |
| M4 | Memory | Done, tested on Fedora 45. Its tests match real Windows |
| M5 | Arguments, modules | Done, tested on Fedora 45. Its tests match real Windows |
| M6 | Ordinary C programs | Done, tested on Fedora 45. Its tests match real Windows, except that `codepages` (from check 16) and `codepage_details` are still to be checked there |
| M7 | A simple window | Next |

## Known limits of the current code
- Accepts a preferred address that is not a multiple of 64 KB, which Windows refuses.
- Needs a section alignment of 4096 and all 16 data directories in the header.
- Ignores delay-loaded imports, exceptions and imports by number.
- Only missing functions are caught when used. If a missing import is a variable, such as `_fmode` in `msvcrt.dll`, the program reads the thunk's bytes as data or crashes writing to it. The import table does not say which imports are variables, so the load warning is the only clue. The variables that M6 needed (`_fmode`, `_commode`, `__initenv`) have real storage.
- File sharing is ignored. Windows can refuse to open or delete a file that is already open (error 32); here it always works.
- Relative paths start at `C:\`, because there is no current directory yet.
- The `A` functions accept only ASCII names, and names match without regard to case only for ASCII letters.
- Read-only is the only file attribute stored. Asking for others, such as hidden, is refused.
- `VirtualAlloc` handles only reserving and committing. Guard pages, large pages and other special types are refused.
- `VirtualProtect` works on allocated memory and on the `.exe`, but not on the stack. `VirtualQuery` works on all of them.
- Writable pages of the `.exe` are reported as read-write. Windows reports them as write-copy until they are first written.
- A wrong heap handle, or freeing a block twice, usually stops the program with a message. Windows may carry on with a damaged heap.
- There is no `HeapDestroy`.
- If the `.exe` is not inside `drive_c`, it has no real Windows path. It is told `C:\name.exe`, with a warning.
- `LoadLibrary` finds only the DLLs built into miniwine, and `GetProcAddress` cannot look functions up by number or in the `.exe` itself.
- Environment variables are passed on as Linux has them, so `PATH` uses `:` and Linux folders.
- Text for the `A` functions is ASCII. Other characters become `?`, with a warning.
- C programs use `msvcrt.dll`, which is what Fedora's mingw compiler (GCC 16.2.1) produces. The newer `ucrt` is not supported.
- mingw puts its own `printf` in most programs. Ours is used when a program is built with `__USE_MINGW_ANSI_STDIO` set to 0. It has no `%e`, `%g`, `%a`, `%n`, wide text, infinity or NaN, and stops the program if they are used.
- The C runtime has only the functions that the programs in `tests/crt` use. Programs often need more, such as `strcmp`, `snprintf` or `fread`.
- The PC's own code page is treated as ASCII. UTF-8 is converted fully.
- Signal handlers are remembered but never called, except for `SIGABRT` in `abort`.
- `CreateFile` accepts only generic read and write access, and cannot open folders.
- The thread and process blocks hold only the fields listed in M2. Other fields read as zero.

---

## M0: Confirm and protect what works
**Tasks**
1. Run `make run` on Fedora. Expect the message and exit code 42.
2. Make the first commit before changing anything.
3. Move `hello.c` to `tests/hello.c`, and add `tests/reloc.c`: a program that prints through a global pointer, linked with `--image-base,0x1000,--dynamicbase` so it has to be relocated.
4. Write `tests/run.sh`. For each test it compares output and exit code, uses `timeout 10`, prints PASS or FAIL, and exits non-zero if anything failed.
5. Add rejection tests: an empty file, a text file, a Linux binary, and `hello.exe` cut at several lengths inside its headers or section data. Each must exit with an error and never crash from a signal. A cut that only loses the debug symbols at the end leaves a complete program, which should still run.

**Done when:** `make clean && make test` passes, and deliberately breaking `my_WriteFile` makes it fail.

**Understand:** what an RVA is, and why the import table is a table of pointers.

**Exercise:** add `GetCurrentProcessId`, returning `getpid()`.

## M1: Tidy structure
**Target layout**
```
src/main.c        arguments and start-up
src/pe.c, pe.h    headers, mapping, relocations, imports
src/exports.c     the table of implemented functions
src/kernel32/     one file per topic: console.c, process.c, file.c, memory.c
src/win.h         types, WINAPI, TRACE
tests/            test programs, run.sh, expected/
```

**Tasks**
1. Split the code without changing behaviour. Commit this alone.
2. Add `--list-exports`, in the format given in `docs/HANDOFF.md` section 8.
3. Missing functions: warn at load, and stop only if one is **called**. Give each its own small generated thunk that loads a pointer to its name and jumps to a common `ms_abi` handler. Write thunks into a page mapped read-write, then switch it to read-execute.
4. Add `--strict`, which keeps the old behaviour of failing at load.
5. Add `make asan` using AddressSanitizer and UBSan, and run the rejection tests with it. If the sanitizer conflicts with the `.exe`'s preferred address, use it only for parsing tests.

**Done when:** all M0 tests pass, a program importing an unused missing function runs, and one that calls it prints the DLL and function name and exits with an error.

**Understand:** how a call through the import table reaches our code.

## M2: Thread block, process block, last error
Windows code finds per-thread data through the `gs` register. This has to exist before ordinary programs can run.

**Fields to fill first (64-bit offsets)**

| Block | Offset | Field |
|---|---|---|
| TEB | 0x08 | Stack base (high address) |
| TEB | 0x10 | Stack limit (low address) |
| TEB | 0x30 | Pointer to the TEB itself |
| TEB | 0x40 | Process ID |
| TEB | 0x48 | Thread ID |
| TEB | 0x58 | TLS array |
| TEB | 0x60 | Pointer to the PEB |
| TEB | 0x68 | Last error |
| PEB | 0x10 | Image base |

**Tasks**
1. Allocate zeroed TEB and PEB pages. Check each offset with `_Static_assert`.
2. Set `gs` with `syscall(SYS_arch_prctl, ARCH_SET_GS, teb)`.
3. Get stack limits from `pthread_getattr_np`.
4. Implement `GetLastError`, `SetLastError`, `GetCurrentThreadId`.
5. Add one function that converts `errno` to a Windows error. Start with:

| Linux | Windows |
|---|---|
| ENOENT | 2 file not found, or 3 path not found if a parent folder is missing |
| EMFILE | 4 |
| EACCES, EPERM | 5 |
| EBADF | 6 |
| ENOMEM | 8 |
| EEXIST | 80, or 183, depending on the function |

6. Make existing functions set the last error on failure.

**Done when:** a test reads `gs:[0x30]` and gets the same address back, and a `WriteFile` to an invalid handle returns 0 with error 6.

**Understand:** why Windows and glibc can share one thread without clashing.

## M3: Handles and files
**Functions:** `CreateFileA/W`, `ReadFile`, `WriteFile`, `CloseHandle`, `GetFileSizeEx`, `SetFilePointerEx`, `DeleteFileA/W`, `GetFileAttributesA/W`, `GetFileType`.

**Tasks**
1. Replace the "fd plus one" trick with a handle table: type, fd, in-use flag. Hand out multiples of 4 and never return 0 or -1 as a valid handle.
2. Put a Windows-style folder at `~/.miniwine/drive_c`, overridable with `MINIWINE_PREFIX`.
3. Path conversion: `C:\dir\a.txt` becomes `<prefix>/drive_c/dir/a.txt`. Accept `/` and `\`. Resolve `.` and `..` without leaving `drive_c`. Refuse other drives, network paths and device paths with a clear error.
4. This stops accidental writes elsewhere. It is **not** security: symlinks and direct Linux system calls get around it. Say so in the README.
5. Write UTF-16 to UTF-8 conversion, with surrogate pairs and invalid input tested.
6. Match names exactly first. If that fails, search the folder ignoring ASCII case.
7. Support all five creation modes. On success, `CREATE_ALWAYS` and `OPEN_ALWAYS` set last error 183 if the file already existed.
8. Reject overlapped (asynchronous) I/O clearly.

**Done when:** one test creates, writes, seeks, reads, closes and deletes a file; another checks each creation mode with and without an existing file; another shows `..` cannot leave `drive_c`. Results match a run on real Windows.

**Exercise:** implement `CopyFileW` using the pieces above.

## M4: Memory
**Functions:** `VirtualAlloc`, `VirtualFree`, `VirtualProtect`, `VirtualQuery`, `GetProcessHeap`, `HeapCreate`, `HeapAlloc`, `HeapReAlloc`, `HeapFree`, `HeapSize`, `GetSystemInfo`.

**Tasks**
1. Track each region: base, size, and per-page state and protection.
2. Reserve with `PROT_NONE`; commit with `mprotect`.
3. For 64 KB alignment, map extra and unmap the ends.
4. `MEM_RELEASE` needs size 0 and the original base address.
5. Build the heap on `malloc`, storing the size in a header. Keep 16-byte alignment. Support `HEAP_ZERO_MEMORY`.

**Done when:** tests cover reserve then commit, alignment, old protection returned by `VirtualProtect`, bad `MEM_RELEASE` arguments, and heap growth keeping its contents.

## M5: Arguments and modules
**Functions:** `GetCommandLineA/W`, `GetModuleFileNameA/W`, `GetModuleHandleA/W`, `GetProcAddress`, `LoadLibraryA`, `FreeLibrary`, `GetEnvironmentVariableA/W`, `GetStartupInfoA/W`.

**Tasks**
1. Let the loader pass extra arguments: `./loader app.exe one "two words"`.
2. Join them into one command line using Microsoft's documented quoting rules. Backslashes before a quote are the hard part.
3. Give each built-in DLL a unique fake module handle. `GetModuleHandle(NULL)` returns the real image base.
4. `GetProcAddress` uses the export table. `LoadLibrary` accepts built-in names only; anything else fails with error 126.

**Done when:** a test program prints the raw command line for empty arguments, spaces, quotes and trailing backslashes, and it matches Windows.

## M6: Ordinary C programs
The target is a normal `hello.c` using `main` and `printf`, built without `-nostdlib`.

**First**, look at what is actually needed, because it depends on the compiler version:
```bash
x86_64-w64-mingw32-objdump -p normal.exe
```
Expect either `msvcrt.dll` or `ucrt`/`api-ms-win-crt-*` names. Support only what the installed compiler produces, and write down which one it is.

**Do it in this order**
1. `int main(void) { return 7; }`
2. `puts("hi")`
3. `printf("%d %s\n", 5, "x")`
4. `malloc`, `free`, `fopen`, `fgets`, `fclose`
5. `argc` and `argv`

**Likely work**
- Start-up functions such as `__getmainargs`, `_initterm`, `__set_app_type`, `_onexit`, `exit`.
- `InitializeCriticalSection` and related calls. A recursive mutex is enough.
- `SetUnhandledExceptionFilter`: store and return the pointer. Document that exceptions do not work.
- TLS: allocate the block, copy the template, write the index, point TEB offset 0x58 at the array, and call the TLS callbacks before the entry point.
- `FILE` structures are visible to some programs. Hand out our own opaque objects and never glibc's.
- Your own `printf` formatter: `%d %u %x %c %s %p %%`, width, precision, `%ld` (32-bit), `%lld` and `%I64d` (64-bit). Fail loudly on anything else. Start with integers and add `%f` last.

**Done when:** all five programs give the same output and exit code as on Windows.

**Stop and check with the owner** if this needs more than about 60 new functions. That suggests a wrong turn.

## M7: A simple window
Uses X11, which on Fedora's desktop normally runs through XWayland. Check that `$DISPLAY` is set.

**Functions:** `RegisterClassExW`, `CreateWindowExW`, `ShowWindow`, `UpdateWindow`, `DefWindowProcW`, `GetMessageW`, `TranslateMessage`, `DispatchMessageW`, `PostQuitMessage`, `DestroyWindow`, `BeginPaint`, `EndPaint`, `FillRect`, `TextOutW`.

**Tasks**
1. Draw this path before writing code: X11 event, message queue, `GetMessage`, `DispatchMessage`, the program's window procedure.
2. Window procedures live in the `.exe`, so call them through `WINAPI` pointers.
3. Map only these events: Expose to `WM_PAINT`, close button (`WM_DELETE_WINDOW`) to `WM_CLOSE`, resize to `WM_SIZE`, keys to `WM_KEYDOWN`, mouse button to `WM_LBUTTONDOWN`.
4. Send `WM_NCCREATE`, then `WM_CREATE`, during creation. `WM_DESTROY` comes from `DestroyWindow`.
5. `GetMessage` returns 0 on `WM_QUIT`, which ends the loop.
6. `WM_PAINT` is generated while an area needs painting. Without `BeginPaint` it repeats, as on Windows.

**Done when:** a small Win32 program opens a titled window, draws text, redraws after resizing, and closes with exit code 0. The owner confirms it by eye.

---

## Out of scope
32-bit programs, multiple threads, exceptions, networking, sound, DirectX, installers, drivers, anti-cheat, and running untrusted programs. To run real apps, use Wine.
