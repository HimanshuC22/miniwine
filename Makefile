CFLAGS = -Wall -Wextra -O1 -g
MINGW  = x86_64-w64-mingw32-gcc

all: loader hello.exe

loader: loader.c
	$(CC) $(CFLAGS) -o $@ $<

hello.exe: hello.c
	$(MINGW) -Wall -O1 -nostdlib -Wl,-e,start -o $@ $< -lkernel32

run: all
	./loader hello.exe; echo "exit code: $$?"

clean:
	rm -f loader hello.exe

.PHONY: all run clean
