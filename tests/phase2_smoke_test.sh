#!/bin/sh
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
PROJECT_DIR=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)
OUTPUT_FILE=$(mktemp)
trap 'rm -f "$OUTPUT_FILE"' EXIT HUP INT TERM

make -C "$PROJECT_DIR" clean all >/dev/null
BIN="$PROJECT_DIR/phase2-git-simulator"

run_case() {
    "$BIN" < "$SCRIPT_DIR/$1" > "$OUTPUT_FILE"
}

run_case phase2_branches_diff_checkout.txt
grep -Fq 'Line 1:' "$OUTPUT_FILE"
grep -Fq -- '- old first' "$OUTPUT_FILE"
grep -Fq '+ new first' "$OUTPUT_FILE"
grep -Fq "Switched to branch 'feature'" "$OUTPUT_FILE"
grep -Fq 'HEAD detached at 1' "$OUTPUT_FILE"
grep -Fq 'Cannot commit while HEAD is detached.' "$OUTPUT_FILE"
grep -Fq 'Deleted branch feature.' "$OUTPUT_FILE"
grep -Fq 'keep.txt' "$OUTPUT_FILE"

run_case phase2_branch_guards.txt
grep -Fq 'You have staged or modified changes. Commit or discard them before switching.' "$OUTPUT_FILE"
grep -Fq 'A branch name cannot contain only digits: 123' "$OUTPUT_FILE"
grep -Fq 'Cannot delete the currently checked out branch: main' "$OUTPUT_FILE"
grep -Fq 'Branch does not exist: missing-branch' "$OUTPUT_FILE"
grep -Fq 'Commit does not exist: 999' "$OUTPUT_FILE"

run_case phase2_fast_forward.txt
grep -Fq 'Fast-forward' "$OUTPUT_FILE"
grep -Fq 'feature only' "$OUTPUT_FILE"
grep -Fq 'Already up to date.' "$OUTPUT_FILE"
grep -Fq 'commit 2' "$OUTPUT_FILE"

run_case phase2_auto_merge.txt
grep -Fq "[main 4] Merge branch 'feature' into main" "$OUTPUT_FILE"
grep -Fq 'main line one' "$OUTPUT_FILE"
grep -Fq 'feature line two' "$OUTPUT_FILE"
grep -Fq 'Already up to date.' "$OUTPUT_FILE"

run_case phase2_content_conflict.txt
grep -Fq 'CONFLICT (content): Merge conflict in conflict.txt' "$OUTPUT_FILE"
grep -Fq '<<<<<<< HEAD' "$OUTPUT_FILE"
grep -Fq '>>>>>>> feature' "$OUTPUT_FILE"
grep -Fq 'Cannot checkout while a merge is in progress.' "$OUTPUT_FILE"
grep -Fq 'Cannot commit while merge conflicts remain: conflict.txt' "$OUTPUT_FILE"
grep -Fq '[main 4] resolve content conflict' "$OUTPUT_FILE"
grep -Fq 'Already up to date.' "$OUTPUT_FILE"

run_case phase2_modify_delete.txt
grep -Fq 'CONFLICT (modify/delete): data.txt' "$OUTPUT_FILE"
grep -Fq 'modified version' "$OUTPUT_FILE"
grep -Fq '[main 4] resolve modify delete' "$OUTPUT_FILE"

run_case phase2_conflict_head_version.txt
grep -Fq 'CONFLICT (content): Merge conflict in same.txt' "$OUTPUT_FILE"
grep -Fq '[main 4] resolve by keeping HEAD version' "$OUTPUT_FILE"
grep -Fq 'Already up to date.' "$OUTPUT_FILE"

run_case phase2_checkout_collision.txt
grep -Fq 'Untracked file would be overwritten by checkout: collision.txt' "$OUTPUT_FILE"
grep -Fq 'untracked must survive' "$OUTPUT_FILE"

run_case phase1_scenario.txt
grep -Fq '[main 1] feat(repository): create initial project snapshot' "$OUTPUT_FILE"
grep -Fq 'commit 2' "$OUTPUT_FILE"

printf '%s\n' 'Phase 2 smoke tests passed (including Phase 1 regression).'
