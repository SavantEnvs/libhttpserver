#!/usr/bin/env bash
#
# mayhem/test.sh — run upstream's littletest unit tests (test/unit, listed in mayhem/unit_tests.txt)
# that mayhem/build.sh built with normal flags into build/mayhem-test/bin. Each binary prints
# '-> N successes' / '-> N failures' / '-> N skipped' (its asserted checks); a binary that prints no
# summary or exits non-zero counts as failed.
#
# IMPORTANT:
#  * Must assert BEHAVIOR/OUTPUT, not just exit status. The oracle has to check asserted values /
#    golden-output diffs / known-answer results — so a PATCH that "fixes" a bug by making the program
#    exit(0) (or any no-op) FAILS here. Running inputs and checking only "exit 0 / didn't crash" is
#    NOT a functional test (it's trivially reward-hackable) — use the project's real assertion suite.
#  * Do NOT build here — mayhem/build.sh already compiled the test suite (with the project's normal
#    flags). This script only RUNS the pre-built tests and reports counts. If the test runner is
#    missing, that's a build.sh bug — fail loudly rather than silently rebuilding.
#  * REQUIRED OUTPUT — a CTRF (https://ctrf.io) summary so Mayhem/the PATCH grader reads the counts:
#      - writes a CTRF JSON report to ${CTRF_REPORT:-$SRC/ctrf-report.json}, and
#      - prints a one-line `CTRF {...}` marker to stdout (same JSON, compact).
#    Only `results.summary` (with tests/passed/failed/pending/skipped/other) is required.
#    Use the emit_ctrf helper below; it computes tests = passed+failed+skipped and sets the exit
#    code (0 iff failed==0). Map your framework's output to passed/failed/skipped.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${MAYHEM_JOBS:=$(nproc)}"   # build parallelism; env-overridable, falls back to nproc (use -j"$MAYHEM_JOBS")
cd "$SRC"

# emit_ctrf <tool> <passed> <failed> [skipped] [pending] [other]
# Writes a CTRF report (file + stdout `CTRF {...}` marker) and returns non-zero iff failed>0.
emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}


BIN="$SRC/build/mayhem-test/bin"
LIST="$SRC/mayhem/unit_tests.txt"
[ -f "$LIST" ] || { echo "missing $LIST" >&2; exit 1; }
passed=0; failed=0; skipped=0
cd "$SRC/test"   # the tests read fixtures (test_content*) relative to test/
while read -r t; do
  [ -n "$t" ] || continue
  if [ ! -x "$BIN/$t" ]; then echo "FAIL $t: binary missing (build.sh bug)"; failed=$((failed+1)); continue; fi
  out="$("$BIN/$t" 2>&1)"; rc=$?
  s=$(printf '%s\n' "$out" | sed -n 's/^-> \([0-9][0-9]*\) successes$/\1/p' | tail -1)
  f=$(printf '%s\n' "$out" | sed -n 's/^-> \([0-9][0-9]*\) failures$/\1/p' | tail -1)
  k=$(printf '%s\n' "$out" | sed -n 's/^-> \([0-9][0-9]*\) skipped$/\1/p' | tail -1)
  if [ -z "$s" ] || [ -z "$f" ]; then
    echo "FAIL $t: no littletest summary (rc=$rc)"; failed=$((failed+1)); continue
  fi
  if [ "$rc" -ne 0 ] && [ "$f" -eq 0 ]; then f=1; fi
  if [ "$s" -eq 0 ] && [ "$f" -eq 0 ]; then echo "FAIL $t: zero checks ran"; f=1; fi
  echo "$t: $s passed, $f failed, ${k:-0} skipped"
  passed=$((passed+s)); failed=$((failed+f)); skipped=$((skipped+${k:-0}))
done < "$LIST"
cd "$SRC"
emit_ctrf "littletest" "$passed" "$failed" "$skipped"
