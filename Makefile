CFLAGS   = -std=gnu11 -Wall -Wextra -O1 -g -Isrc
MINGW    = x86_64-w64-mingw32-gcc
WINFLAGS = -Wall -Wextra -O1 -nostdlib -Wl,-e,start
SOURCES  = $(wildcard src/*.c src/kernel32/*.c src/msvcrt/*.c)
HEADERS  = $(wildcard src/*.h src/kernel32/*.h src/msvcrt/*.h)
TESTS    = $(patsubst %.c,%.exe,$(wildcard tests/*.c tests/crt/*.c))

all: loader $(TESTS)

loader: $(SOURCES) $(HEADERS)
	$(CC) $(CFLAGS) -o $@ $(SOURCES)

tests/%.exe: tests/%.c tests/print.h
	$(MINGW) $(WINFLAGS) $(EXTRA) -o $@ $< -lkernel32

# Ordinary programs, with the C runtime and main.
tests/crt/%.exe: tests/crt/%.c
	$(MINGW) -Wall -Wextra -O1 -o $@ $<

# Asks for an address Linux will not give, so the loader has to relocate it.
tests/reloc.exe: EXTRA = -Wl,--image-base,0x1000,--dynamicbase

run: all
	./loader tests/hello.exe; echo "exit code: $$?"

# The parts that can be tested without a .exe.
UNIT     = tests/native/unit.c src/text.c src/path.c src/startup.c src/kernel32/error.c src/kernel32/heap.c src/msvcrt/args.c src/msvcrt/format.c

build/unit: $(UNIT) $(HEADERS)
	mkdir -p $(@D)
	$(CC) $(CFLAGS) -o $@ $(UNIT)

test: all build/unit
	./tests/run.sh

# Only the tests with bad files or bad paths: AddressSanitizer keeps its own data where a .exe
# normally loads (0x140000000), so real programs may not fit.
asan: all build/asan/loader build/asan/unit
	LOADER=build/asan/loader UNIT=build/asan/unit ./tests/run.sh --reject-only

SANITIZE = -fsanitize=address,undefined -fno-sanitize-recover=all

build/asan/loader: $(SOURCES) $(HEADERS)
	mkdir -p $(@D)
	$(CC) $(CFLAGS) $(SANITIZE) -o $@ $(SOURCES)

build/asan/unit: $(UNIT) $(HEADERS)
	mkdir -p $(@D)
	$(CC) $(CFLAGS) $(SANITIZE) -o $@ $(UNIT)

# Programs to copy to real Windows, for checks that miniwine cannot run itself.
windows: all
	mkdir -p build/windows/crt
	$(MINGW) -Wall -Wextra -O1 -o build/windows/startup.exe tests/windows/startup.c
	$(MINGW) -Wall -Wextra -O1 -o build/windows/show_startup_info.exe tests/windows/show_startup_info.c
	cp tests/*.exe build/windows/
	cp tests/crt/*.exe build/windows/crt/

clean:
	rm -f loader $(TESTS)
	rm -rf build

.PHONY: all run test asan windows clean
