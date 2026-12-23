#!/bin/sh
set -eu
here=$(dirname "$0")
out=$(mktemp)
trap 'rm -f "$out"' EXIT
cc -std=gnu11 -Wall -Wextra -Werror -O1 -fsanitize=address,undefined -g -I"$here/stub" "$here/test_sync.c" -o "$out"
"$out"
