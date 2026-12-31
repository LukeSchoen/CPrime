#!/bin/sh
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
build="$root/build"
compiler="$build/cprime-linux"

sh "$root/tools/build-linux.sh" "$compiler"
mkdir -p "$build/elf-smoke"

"$compiler" -target linux -o "$build/elf-smoke/exit_code_cpp.elf" \
  "$root/tests/elf/exit_code.cpp" "$root/tests/elf/helper.cpp"
"$compiler" -target=linux -o "$build/elf-smoke/exit_code_c.elf" \
  "$root/tests/elf/exit_code.c"

expect_exit() {
  expected=$1
  executable=$2
  set +e
  "$executable"
  actual=$?
  set -e
  if [ "$actual" -ne "$expected" ]; then
    printf 'expected %s to exit %s, got %s\n' "$executable" "$expected" "$actual" >&2
    exit 1
  fi
}

expect_exit 37 "$build/elf-smoke/exit_code_cpp.elf"
expect_exit 37 "$build/elf-smoke/exit_code_c.elf"

if "$compiler" -target linux -o "$build/elf-smoke/unsupported.elf" \
  "$root/tests/elf/unsupported_exceptions.cpp" \
  >"$build/elf-smoke/unsupported.log" 2>&1; then
  printf 'expected Linux exception input to be rejected\n' >&2
  exit 1
fi
if ! grep -q 'C++ exception handling is not implemented for the Linux target' \
  "$build/elf-smoke/unsupported.log"; then
  cat "$build/elf-smoke/unsupported.log" >&2
  exit 1
fi
if ! grep -q 'unsupported_exceptions.cpp:[0-9][0-9]*:' \
  "$build/elf-smoke/unsupported.log"; then
  cat "$build/elf-smoke/unsupported.log" >&2
  exit 1
fi

printf 'Linux ELF smoke tests passed\n'
