# miniwine

A small learning project that runs simple 64-bit Windows `.exe` files on Linux, without Wine. That includes ordinary C programs, as long as they use only functions it has.

```bash
make                                # build the loader and the test programs
./loader tests/hello.exe            # run a program
./loader x.exe one "two words"      # pass it arguments
MINIWINE_TRACE=1 ./loader x.exe     # log each step and call
./loader --strict x.exe             # refuse to start if any function is missing
./loader --list-exports             # list the Windows functions it has
make test                           # run the tests
make windows                        # put the test programs in build/windows, to try on Windows
```

## Where files go
Programs see a drive `C:`, which is the folder `~/.miniwine/drive_c`. Set `MINIWINE_PREFIX` to use another folder in place of `~/.miniwine`. Other drives, network paths and device names such as `NUL` are refused.

## This is not a sandbox
Only run programs you trust. Keeping files inside `drive_c` prevents accidents, but it is **not** security. A program runs with all your permissions, and can get around it by following a symbolic link or by calling Linux directly.

See `PLAN.md` for what works and what is next.
