#!/bin/sh
# gpu-diff.sh: proves the GPU compiler (CPP_PORT_PLAN.md stage 10).
#
# Builds the C++ release binary and runs it and the Kotlin native compiler on
# every GPU source of tests/corpus-gpu.txt, four ways each: `compile metallib`,
# `compile spv` and `compile dxil` with --emit-source, and `check`. Standard
# output, standard error and the exit status must match byte for byte. Prints
# the mismatches and exits non-zero on any.
#
#   tools/gpu-diff.sh              the corpus as it is
#   MUTANTS=1 tools/gpu-diff.sh    also every source with one line deleted (each
#                                  compiled with --import-path at its own folder),
#                                  which drives the checks and their messages
#   KOTLIN=<azora.kexe>            the Kotlin binary (default: the Gradle release build)
#   JOBS=<n>                       parallel comparisons (default 8)
set -e
here=$(cd "$(dirname "$0")/.." && pwd)
lang=$(cd "$here/.." && pwd)
kotlin=${KOTLIN:-$lang/compiler/build/bin/macosArm64/releaseExecutable/azora.kexe}
cpp="$here/build/release/azora"
work="$here/build/diff/gpu"
jobs=${JOBS:-8}
[ -x "$kotlin" ] || { echo "no Kotlin compiler at $kotlin (build it with :compiler:linkReleaseExecutableMacosArm64)" >&2; exit 2; }

"$here/build.sh" release >/dev/null

rm -rf "$work"
mkdir -p "$work/mutants" "$work/mismatches"

# The corpus: one `<source>\t<import folder>` line per input, sources absolute and
# in byte order.
cd "$lang"
grep -v '^#' "$here/tests/corpus-gpu.txt" | while IFS= read -r dir; do
    [ -n "$dir" ] && [ -d "$dir" ] || continue
    find "$(cd "$dir" && pwd)" \( -name '*.az' -o -name '*.azgpu' \) -type f \
        -not -path '*/build/*' -not -path '*/.azora-build/*'
done | LC_ALL=C sort -u | while IFS= read -r file; do
    case "$file" in
        *.azgpu) ;;
        *) grep -q '^[[:space:]]*@Execution("GPU")' "$file" || continue ;;
    esac
    printf '%s\t%s\n' "$file" "$(dirname "$file")"
done > "$work/inputs.tsv"

if [ -n "$MUTANTS" ]; then
    count=0
    while IFS="$(printf '\t')" read -r file folder; do
        lines=$(wc -l < "$file" | tr -d ' ')
        case "$file" in *.azgpu) ext=azgpu ;; *) ext=az ;; esac
        line=1
        while [ "$line" -le "$lines" ]; do
            if sed -n "${line}p" "$file" | grep -q '[^[:space:]]'; then
                count=$((count + 1))
                mutant="$work/mutants/m$count.$ext"
                awk -v skip="$line" 'NR != skip' "$file" > "$mutant"
                printf '%s\t%s\n' "$mutant" "$folder"
            fi
            line=$((line + 1))
        done
    done < "$work/inputs.tsv" > "$work/mutants.tsv"
    cat "$work/mutants.tsv" >> "$work/inputs.tsv"
fi

# One input, four ways: prints SAME or DIFF per way and keeps both sides of a DIFF.
cat > "$work/compare.sh" <<'EOF'
#!/bin/sh
kotlin=$1; cpp=$2; out=$3; file=$4; folder=$5
temp=$(mktemp -d)
name=$(printf '%s' "$file" | tr '/' '_')
for way in metallib spv dxil check; do
    if [ "$way" = check ]; then set -- check "$file" --import-path "$folder"
    else set -- compile "$way" "$file" --import-path "$folder" --emit-source; fi
    "$kotlin" "$@" > "$temp/kotlin.out" 2> "$temp/kotlin.err"; ks=$?
    "$cpp" "$@" > "$temp/cpp.out" 2> "$temp/cpp.err"; cs=$?
    if [ "$ks" = "$cs" ] && cmp -s "$temp/kotlin.out" "$temp/cpp.out" && cmp -s "$temp/kotlin.err" "$temp/cpp.err"; then
        echo "SAME $way $file"
    else
        for side in kotlin.out cpp.out kotlin.err cpp.err; do cp "$temp/$side" "$out/$name.$way.$side"; done
        echo "DIFF $way $file (exit $ks / $cs)"
    fi
done
rm -rf "$temp"
EOF
chmod +x "$work/compare.sh"

tr '\t' '\n' < "$work/inputs.tsv" | tr '\n' '\0' |
    xargs -0 -n 2 -P "$jobs" "$work/compare.sh" "$kotlin" "$cpp" "$work/mismatches" > "$work/results.txt"

same=$(grep -c '^SAME' "$work/results.txt" || true)
different=$(grep -c '^DIFF' "$work/results.txt" || true)
grep '^DIFF' "$work/results.txt" | LC_ALL=C sort || true
echo "gpu: $(wc -l < "$work/inputs.tsv" | tr -d ' ') inputs, $same same, $different different (both sides of each in $work/mismatches)"
[ "$different" -eq 0 ]
