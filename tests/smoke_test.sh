#!/usr/bin/env bash
# Smoke test for PictureRetriever.
# Usage: tests/smoke_test.sh [path/to/retriever]   (builds ./retriever if no binary is given)
set -u
cd "$(dirname "$0")/.."
BIN=${1:-}
if [ -z "$BIN" ]; then
  BIN=$(mktemp -d)/retriever
  g++ -std=c++17 -O2 -Wall -Wextra retriever.cpp -o "$BIN" || exit 1
fi
BIN=$(cd "$(dirname "$BIN")" && pwd)/$(basename "$BIN")
WORK=$(mktemp -d); trap 'rm -rf "$WORK"' EXIT
FAIL=0
check() { if eval "$2"; then echo "ok   - $1"; else echo "FAIL - $1"; FAIL=1; fi; }
run() { printf '%s\n%s\n' "$1" "$2" | "$BIN" >"$WORK/log" 2>&1; }
hashes() { local dir=$1; shift; find "$dir" -type f \( "${@:--true}" \) -exec sha256sum {} + | cut -d' ' -f1 | sort -u; }

# Fixture: same-name files with equal and different sizes, mixed-case
# extensions, a folder named like an image, a non-media file and a file whose
# name looks like a generated one.
S="$WORK/src"; mkdir -p "$S"/{a,b,c,d,e/deep,dir.jpg}
head -c 100 /dev/urandom > "$S/a/IMG1.jpg"; cp "$S/a/IMG1.jpg" "$S/b/IMG1.jpg"
head -c 200 /dev/urandom > "$S/c/IMG1.jpg"; head -c 300 /dev/urandom > "$S/d/IMG1.jpg"
head -c 80  /dev/urandom > "$S/e/IMG1_repeated_name_1.jpg"
head -c 50  /dev/urandom > "$S/e/deep/clip.MP4"; head -c 60 /dev/urandom > "$S/e/y.Png"
head -c 70  /dev/urandom > "$S/e/img1.JPG"; echo text > "$S/e/doc.txt"
EXPECTED=$(hashes "$S" -iname '*.jpg' -o -iname '*.png' -o -iname '*.mp4')

D="$WORK/dst"; mkdir -p "$D"; OUT="$D/todas_las_imagenes"
run "$S" "\"$D\""
check "exit code 0" '[ $? -eq 0 ]'
check "every distinct media file copied" '[ "$(hashes "$OUT")" = "$EXPECTED" ]'
check "same name and size copied once" '[ $(ls "$OUT" | wc -l) -eq 7 ]'
check "non-media files ignored" '[ ! -e "$OUT/doc.txt" ]'
check "names unique ignoring case" '[ $(ls "$OUT" | tr A-Z a-z | sort -u | wc -l) -eq 7 ]'

# Output folder inside the searched tree: a second run must not copy its own output.
run "$S" "$S"; run "$S" "$S"
check "output folder not re-scanned" '[ $(ls "$S/todas_las_imagenes" | wc -l) -eq 7 ]'

run "$WORK/missing" "$D"
check "missing source dir reported, no crash" '[ $? -eq 1 ] && grep -q "no existe" "$WORK/log"'
run "$S" "$WORK/missing"
check "missing destination reported, no crash" '[ $? -eq 1 ] && grep -q "no existe" "$WORK/log"'

if [ $FAIL -eq 0 ]; then echo "All tests passed"; else echo "Some tests failed"; fi
exit $FAIL
