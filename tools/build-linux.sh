#!/bin/sh
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
out=${1:-"$root/build/cprime-linux"}
mkdir -p "$(dirname -- "$out")"
cc=${CC:-cc}

"$cc" -std=c99 -O2 -fno-builtin -fno-stack-protector \
  -DCPRIME_LINUX_HOST=1 \
  "$root/src/cprime.c" -ldl -o "$out"
printf 'wrote %s\n' "$out"
