#!/bin/bash
# Runs every test and exits non-zero if any failed. Use it through `make test`.
# With --reject-only it runs just the tests with bad files, for `make asan`.
cd "$(dirname "$0")/.." || exit 1

tmp=$(mktemp -d) || exit 1
trap 'rm -rf "$tmp"' EXIT
failed=0
loader=${LOADER:-./loader}

# A sanitizer error normally exits with 1, which would look like a proper
# rejection. Leak checks are off because the loader exits without freeing.
export ASAN_OPTIONS=exitcode=99:detect_leaks=0 UBSAN_OPTIONS=exitcode=99

pass() { echo "PASS  $1"; }
fail() { echo "FAIL  $1: $2"; failed=$((failed + 1)); }

# check_run NAME CODE: the program must print exactly tests/expected/NAME.txt
# (after its first line, which says where the result came from) and exit with CODE.
check_run() {
    local name=$1 want=$2 code
    timeout 10 "$loader" "tests/$name.exe" > "$tmp/out" 2> "$tmp/err"
    code=$?
    tail -n +2 "tests/expected/$name.txt" > "$tmp/want"
    if [ "$code" -ne "$want" ]; then
        fail "$name" "exit code $code, expected $want. $(head -n 1 "$tmp/err")"
    elif ! cmp -s "$tmp/out" "$tmp/want"; then
        fail "$name" "output differs from tests/expected/$name.txt"
    else
        pass "$name"
    fi
}

# check_reject NAME ARGS...: given ARGS, the loader must refuse to run anything,
# with its own message and exit code 1. A crash gives 128 or more, and a timeout
# gives 124.
check_reject() {
    local name=$1 code
    shift
    timeout 10 "$loader" "$@" > "$tmp/out" 2> "$tmp/err"
    code=$?
    if [ "$code" -ne 1 ]; then
        fail "$name" "exit code $code, expected 1"
    elif [ -s "$tmp/out" ] || ! grep -q '^miniwine: ' "$tmp/err"; then
        fail "$name" "no error message, or the program started running"
    else
        pass "$name"
    fi
}

if [ "${1:-}" != --reject-only ]; then

check_run hello 42
check_run reloc 7
check_run thread_block 0
check_run last_error 0

# Missing functions only matter when they are called, unless --strict is given.
check_run unused_missing 5
check_run call_missing 1
if [ "$(tail -n 1 "$tmp/err")" = "miniwine: the program called KERNEL32.dll!Beep, which is not implemented" ]; then
    pass "call_missing names the function"
else
    fail "call_missing names the function" "$(tail -n 1 "$tmp/err")"
fi
check_reject "--strict refuses a missing function" --strict tests/unused_missing.exe

# wintrace reads this list, so its format matters: see docs/HANDOFF.md section 8.
"$loader" --list-exports > "$tmp/exports" 2> "$tmp/err"
if [ -s "$tmp/exports" ] && LC_ALL=C sort -c "$tmp/exports" 2> /dev/null &&
   ! grep -qvE '^[^A-Z!]+![^!]+$' "$tmp/exports" &&
   grep -qx 'kernel32.dll!WriteFile' "$tmp/exports"; then
    pass "--list-exports"
else
    fail "--list-exports" "missing, unsorted or badly formatted"
fi

fi  # not --reject-only

: > "$tmp/empty"
echo "just some text" > "$tmp/text"
check_reject "reject empty file" "$tmp/empty"
check_reject "reject text file" "$tmp/text"
check_reject "reject Linux binary" ./loader

# Only data the loader needs counts: a file cut inside the trailing debug symbols
# is still a complete program. objdump lists each section's size and file offset.
needed=0
while read -r size offset; do
    end=$((0x$size + 0x$offset))
    [ "$end" -gt "$needed" ] && needed=$end
done < <(x86_64-w64-mingw32-objdump -h tests/hello.exe | awk '$1 ~ /^[0-9]+$/ { print $3, $6 }')
[ "$needed" -gt 1024 ] || fail "truncation" "could not read the section list"

for length in 1 63 64 200 512 1024 2048 $((needed - 1)); do
    head -c "$length" tests/hello.exe > "$tmp/cut.exe"
    check_reject "reject hello.exe cut to $length bytes" "$tmp/cut.exe"
done

echo
if [ "$failed" -ne 0 ]; then
    echo "$failed test(s) failed"
    exit 1
fi
echo "All tests passed"
