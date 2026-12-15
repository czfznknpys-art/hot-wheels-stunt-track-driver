#!/bin/sh
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm "$tmp/fixture"; rmdir "$tmp"' EXIT
cc -std=c11 -Wall -Wextra -Werror -pedantic -O2 streams.c -x c test.inc -lm -o "$tmp/fixture"
"$tmp/fixture" "$tmp/page"
unlink "$tmp/page"
python3 -B check.py "$1"
