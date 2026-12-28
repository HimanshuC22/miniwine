# miniwine

A small learning project: load simple 64-bit Windows `.exe` files on Linux without Wine. Clear code matters more than speed or coverage.

Read `PLAN.md` for milestones and status. Background is in `docs/HANDOFF.md`.

## Commands
```bash
make                              # build the loader and test programs
make run                          # run hello.exe, expect exit code 42
MINIWINE_TRACE=1 ./loader x.exe   # log each step and call
make test                         # all tests (added in M0)
make asan                         # build with sanitizers (added in M1)
x86_64-w64-mingw32-objdump -p x.exe   # inspect a PE file
```
Fedora packages: `gcc make gdb mingw64-gcc`. Also `libX11-devel` from M7, and `libasan libubsan` for `make asan`.

## Working rules
- Do one milestone, then stop. Do not start the next one unasked.
- For each new Windows function: read Microsoft's documentation, write the test first, implement it, then add it to the export table.
- Do not copy or adapt Wine or ReactOS source. Do not disassemble Microsoft DLLs.
- Do not write a stub that pretends to succeed. Unimplemented behaviour must fail loudly and name the function.
- Run `make test` before saying anything works, and show its output.
- Leave the owner a small exercise at the end of each milestone.
- Update the status table in `PLAN.md` when a milestone is done.

## Traps
- **Calling convention:** every function called by the `.exe`, and every pointer into it, needs `WINAPI` (`ms_abi`). Forgetting it gives garbage arguments, not a compiler error.
- **Type sizes:** Windows `long`/`DWORD`/`BOOL` are 32-bit; Linux `long` is 64-bit. Use `uint32_t` and `int32_t`.
- **Text:** Windows `WCHAR` is 16-bit; Linux `wchar_t` is 32-bit. Use `uint16_t`, and never pass it to glibc `wcs*` functions.
- **Variadic functions** such as `printf` need `__builtin_ms_va_list`. Do not forward it to glibc `vprintf`.
- **Registers:** Windows uses `gs` for thread data and glibc uses `fs`. Set only `gs`.
- **Allocation:** `VirtualAlloc` regions start on 64 KB boundaries, but `mmap` only promises 4 KB.
- **Exit codes:** Linux keeps the low 8 bits. Use codes 0 to 255 in tests.
- **WSL:** `./hello.exe` runs in real Windows there. Always go through `./loader`.
- **Untrusted offsets:** every address from the file goes through `at()` or an equivalent bounds check.

## Style
C11, 4 spaces, `-Wall -Wextra` with no warnings. Windows functions are named `my_<Name>`. Comments explain why, not what.
