#!/bin/sh
# record-cases.sh [directory]: records the Kotlin suite's compilations as test
# cases (CPP_PORT_PLAN.md §10). Runs the whole suite once with the recorder's
# probes on, then performs each distinct request again and writes it as a case
# directory under tests/cases, replacing what an earlier recording left there
# (the cases with a tests.txt) and keeping the cases written by hand. The format
# is in tests/cases/README.md. Takes about seven minutes.
set -e
here=$(cd "$(dirname "$0")/.." && pwd)
lang=$(cd "$here/.." && pwd)
out=${1:-"$here/tests/cases"}
work="$here/build/recorded-cases"
mkdir -p "$here/build"
rm -rf "$work"
mkdir -p "$work"
cd "$lang"
AZORA_RECORD_CASES="$work" ./gradlew :compiler:desktopTest --offline --console=plain --rerun \
    --tests 'org.azora.lang.oracle.CaseRecorder' > "$here/build/record-cases.log" 2>&1 \
    || { tail -40 "$here/build/record-cases.log"; exit 1; }
grep 'recorder:' "$here/build/record-cases.log" | sed 's/^ *//'
mkdir -p "$out"
find "$out" -name tests.txt -print | while IFS= read -r file; do rm -rf "$(dirname "$file")"; done
find "$out" -mindepth 1 -type d -empty -delete
mv "$work"/tests-without-cases.txt "$here/build/tests-without-cases.txt"
cp -R "$work"/. "$out"/
rm -rf "$work"
echo "$(find "$out" -name tests.txt | wc -l | tr -d ' ') cases in $out"
