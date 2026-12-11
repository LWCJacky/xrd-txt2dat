#!/bin/sh
set -e
cd "$(dirname "$0")/.."
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

python3 xrd_txt2dat.py examples/synthetic_raw4.txt -o "$TMP/py" >/dev/null
cmp "$TMP/py/synthetic_raw4.dat" examples/synthetic_raw4.dat
echo "ok  python output matches examples/synthetic_raw4.dat"

"${CC:-cc}" -O2 -Wall -Wextra -o "$TMP/test_core" gui/test_core.c
"$TMP/test_core" examples/synthetic_raw4.txt "$TMP/c.dat" >/dev/null
cmp "$TMP/c.dat" examples/synthetic_raw4.dat
echo "ok  C core output matches examples/synthetic_raw4.dat"

printf 'not a pattern\nhello\n' > "$TMP/bad.txt"
if python3 xrd_txt2dat.py "$TMP/bad.txt" >/dev/null 2>&1; then
    echo "FAIL  a non-pattern file should be rejected"; exit 1
fi
[ ! -e "$TMP/bad.dat" ]
echo "ok  non-pattern file is rejected without output"
