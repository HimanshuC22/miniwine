CFLAGS   = -std=gnu11 -Wall -Wextra -O1 -g -Isrc
MINGW    = x86_64-w64-mingw32-gcc
WINFLAGS = -Wall -Wextra -O1 -nostdlib -Wl,-e,start
SOURCES  = $(wildcard src/*.c src/kernel32/*.c)
HEADERS  = $(wildcard src/*.h src/kernel32/*.h)
TESTS    = $(patsubst %.c,%.exe,$(wildcard tests/*.c))

all: loader $(TESTS)

loader: $(SOURCES) $(HEADERS)
	$(CC) $(CFLAGS) -o $@ $(SOURCES)

tests/%.exe: tests/%.c
	$(MINGW) $(WINFLAGS) $(EXTRA) -o $@ $< -lkernel32

# Asks for an address Linux will not give, so the loader has to relocate it.
tests/reloc.exe: EXTRA = -Wl,--image-base,0x1000,--dynamicbase

run: all
	./loader tests/hello.exe; echo "exit code: $$?"

test: all
	./tests/run.sh

clean:
	rm -f loader $(TESTS)

.PHONY: all run test clean
