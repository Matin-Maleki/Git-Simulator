#!/bin/sh
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
PROJECT_DIR=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)
OUTPUT_FILE=$(mktemp)
trap 'rm -f "$OUTPUT_FILE"' EXIT HUP INT TERM

make -C "$PROJECT_DIR" clean all >/dev/null

"$PROJECT_DIR/phase1-git-simulator" >"$OUTPUT_FILE" <<'COMMANDS'
git config user.name "Smoke Tester"
git config user.email "smoke@example.com"
mkdir project
cd project
git init
touch a.txt
echo "alpha" > a.txt
mkdir nested
cd nested
touch b.txt
echo "beta" > b.txt
git add .
cd ..
git add a.txt
git commit -m "feat(repository): add initial files"
echo "changed" >> a.txt
git status
git add a.txt
git commit -m "feat(repository): update a file"
rm a.txt
git add a.txt
git status
git commit -m "feat(repository): delete a file"
git log
exit
COMMANDS

grep -Fq '[main 1] feat(repository): add initial files' "$OUTPUT_FILE"
grep -Fq 'Modified (not staged):' "$OUTPUT_FILE"
grep -Fq '[main 2] feat(repository): update a file' "$OUTPUT_FILE"
grep -Fq 'deleted: a.txt' "$OUTPUT_FILE"
grep -Fq '[main 3] feat(repository): delete a file' "$OUTPUT_FILE"
grep -Fq 'Author: Smoke Tester <smoke@example.com>' "$OUTPUT_FILE"
grep -Fq 'commit 1' "$OUTPUT_FILE"

printf '%s\n' 'Phase 1 smoke test passed.'
