#!/usr/bin/env bash
# Run after build.sh so the Mach-O checks can read the built library.
set -euo pipefail
cd "$(dirname "$0")/.."
bin=$(mktemp)
trap 'rm -f "$bin"' EXIT
clang -g -O1 -DFO_HOST_LIBC=1 -Wall -Wextra -Werror -fsanitize=address,undefined \
  -fno-sanitize-recover=all -Isrc tests/test_open_cores.c src/open/core_*.c -ldl -o "$bin"
timeout 60 "$bin"
